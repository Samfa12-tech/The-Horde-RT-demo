#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>

#include "gameplay/DevelopmentCheckpointSimulation.h"
#include "gameplay/interactions/ChestRewardSequence.h"
#include "gameplay/interactions/FinaleSequence.h"
#include "gameplay/interactions/InteractionState.h"
#include "gameplay/simulation/GameSimulation.h"
#include "gameplay/simulation/InputMailbox.h"
#include "vulkan/raytracing/ChestGuidanceLight.h"
#include "vulkan/raytracing/PlayerFrameLight.h"

namespace
{

using namespace horde::gameplay::interactions;
using horde::gameplay::simulation::InputMailbox;
using horde::gameplay::simulation::InputSnapshot;
using horde::gameplay::simulation::GameSimulation;
using horde::gameplay::simulation::GameplayEventType;
using horde::gameplay::simulation::EntityId;

bool passed = true;

void Check(const bool condition, const std::string_view message)
{
    if (!condition)
    {
        std::cerr << "Lantern reward test failed: " << message << '\n';
        passed = false;
    }
}

bool NearlyEqual(const float left, const float right, const float tolerance = 0.0002f)
{
    return std::abs(left - right) <= tolerance;
}

InteractionQuery ValidChestQuery()
{
    return {
        kRewardChestInteractionPosition.x + 1.30f,
        kRewardChestInteractionPosition.z,
        -1.57079632679f};
}

std::size_t CountEvents(const GameSimulation& simulation,
                        const GameplayEventType type)
{
    std::size_t count = 0u;
    for (const auto& event : simulation.Events().Events())
    {
        if (event.type == type) ++count;
    }
    return count;
}

void CheckCombinedLanternContinuity(GameSimulation& simulation, InputSnapshot input,
                                    const std::string_view caseName)
{
    using horde::gameplay::traversal::RescuePrompt;
    constexpr float fixedDelta = static_cast<float>(
        horde::gameplay::simulation::FixedStepRunner::kFixedDeltaSeconds);
    const auto check = [&](const bool condition, const std::string_view message) {
        Check(condition, std::string(caseName) + ": " + std::string(message));
    };
    std::uint64_t publication = simulation.Snapshot().inputPublicationSequence;
    input.damageEnabled = false;
    input.hasAuthoritativePlayerPose = false;
    input.yawRadians = simulation.Snapshot().playerYawRadians;
    input.pitchRadians = simulation.Snapshot().playerPitchRadians;
    const bool originalRescueMode = simulation.Snapshot().developmentRescueJourney;
    const auto checkOwned = [&]() {
        const auto& state = simulation.Snapshot();
        check(state.chestReward.phase == ChestRewardPhase::LanternClaimed &&
                  state.interaction.heldLightKind == HeldLightKind::RewardLantern &&
                  state.finale.lanternClaimed,
              "claimed chest, held light, and finale ownership survive reconstruction");
        // These are the snapshot inputs to PublishSimulationUiState's native
        // contextual-control gate, not an invocation of JNI or the Android HUD.
        check(state.developmentRescueJourney == originalRescueMode &&
                  state.rescuePrompt == RescuePrompt::None,
              "reconstruction cannot introduce a rescue prompt that suppresses pose controls");
        const auto expectedBody = ComposeLanternPendulumBodyTransform(
            state.rewardLanternWorldFromHinge,
            state.lanternPendulum.forwardAngleRadians,
            state.lanternPendulum.strafeAngleRadians,
            state.lanternPendulum.torsionAngleRadians,
            state.heldItemKinematics.rewardLanternPresentationYawRadians);
        bool coherentBody = state.lanternPendulum.initialized;
        for (std::size_t i = 0u; i < expectedBody.size(); ++i)
            coherentBody = coherentBody && std::isfinite(state.rewardLanternWorldFromHinge[i]) &&
                NearlyEqual(state.lanternPendulum.worldFromBody[i], expectedBody[i]);
        check(coherentBody, "the current hand hinge and pendulum body retain one finite pose authority");
    };
    const auto rebind = [&](const float aspect) {
        const auto before = simulation.Snapshot();
        input.paused = true;
        // Include stale world/reward edges in the stop publication. An actual
        // lifecycle boundary discards them before the replacement owner runs.
        ++input.commands.routeReset;
        ++input.commands.retry;
        ++input.commands.interact;
        ++input.commands.toggleHeldLightPose;
        simulation.SynchronizePausedInput(input, ++publication);
        simulation.InvalidateWorldZoneReadiness();
        simulation.SynchronizePausedInput(input, ++publication);
        simulation.SetPresentationAspect(aspect);
        check(simulation.AdvanceFrame(input, 0.0, ++publication) == 0u,
              "paused replacement output resolves without advancing gameplay");
        const auto& rebound = simulation.Snapshot();
        check(rebound.tickIndex == before.tickIndex && rebound.chestReward == before.chestReward &&
                  rebound.interaction == before.interaction,
              "pause, resource invalidation, and rotation preserve reward and exact pose progress");
        check(rebound.lastConsumedRouteResetSequence == input.commands.routeReset &&
                  rebound.lastConsumedRetrySequence == input.commands.retry &&
                  rebound.lastConsumedInteractSequence == input.commands.interact &&
                  rebound.lastConsumedToggleHeldLightPoseSequence == input.commands.toggleHeldLightPose &&
                  simulation.Events().Empty(),
              "replacement owner consumes stale edges without reset, retry, claim, or pose replay");
        checkOwned();
        input.paused = false;
        check(simulation.AdvanceFrame(input, fixedDelta, ++publication) == 1u,
              "replacement owner resumes one ordinary fixed tick");
        checkOwned();
    };
    const auto settle = [&](const HeldLightPose pose) {
        for (int tick = 0; tick < 45; ++tick)
            simulation.AdvanceFrame(input, fixedDelta, ++publication);
        check(simulation.Snapshot().interaction.heldLightPose == pose &&
                  NearlyEqual(simulation.Snapshot().interaction.heldLightPoseProgress, 1.0f),
              "ordinary resumed ticks settle the requested carry pose");
        checkOwned();
    };

    check(simulation.Snapshot().interaction.heldLightPose == HeldLightPose::High,
          "continuity starts from a settled high lantern");
    rebind(16.0f / 9.0f);
    check(simulation.Snapshot().interaction.heldLightPose == HeldLightPose::High,
          "settled high still exposes the native lower-pose input after rotation");
    ++input.commands.toggleHeldLightPose;
    simulation.AdvanceFrame(input, fixedDelta, ++publication);
    check(simulation.Snapshot().interaction.heldLightPose == HeldLightPose::TransitioningToLow,
          "a fresh post-rebind lower command starts the shared transition");
    rebind(9.0f / 19.5f);
    settle(HeldLightPose::Low);
    rebind(16.0f / 9.0f);
    check(simulation.Snapshot().interaction.heldLightPose == HeldLightPose::Low,
          "settled low still exposes the native raise-pose input after rotation");
    ++input.commands.toggleHeldLightPose;
    simulation.AdvanceFrame(input, fixedDelta, ++publication);
    check(simulation.Snapshot().interaction.heldLightPose == HeldLightPose::TransitioningToHigh,
          "a fresh post-rebind raise command starts the shared transition");
    settle(HeldLightPose::High);
    std::cout << "Lantern continuity case=" << caseName
              << " rebinds=3 ownership=claimed pose=high-low-high rescue_mode="
              << originalRescueMode << " rescue_prompt="
              << static_cast<unsigned>(simulation.Snapshot().rescuePrompt) << '\n';
}

void CheckFixtureAndProductionLanternContinuity()
{
    constexpr float portraitAspect = 9.0f / 19.5f;
    constexpr float fixedDelta = static_cast<float>(
        horde::gameplay::simulation::FixedStepRunner::kFixedDeltaSeconds);
    GameSimulation fixture(horde::gameplay::simulation::ProductionGameSimulationConfig());
    fixture.SetPresentationAspect(portraitAspect);
    const auto* checkpoint = horde::gameplay::FindDevelopmentCheckpoint(116);
    Check(checkpoint && horde::gameplay::StageDevelopmentCheckpointSimulation(fixture, *checkpoint),
          "continuity stages the same development fixture116 as the Android request");
    CheckCombinedLanternContinuity(fixture, {}, "fixture116");

    const auto query = ValidChestQuery();
    auto config = horde::gameplay::simulation::ProductionGameSimulationConfig();
    config.playerStartX = query.playerX;
    config.playerStartZ = query.playerZ;
    config.playerStartYawRadians = query.playerYawRadians;
    GameSimulation production(config);
    production.SetPresentationAspect(portraitAspect);
    ChestRewardSnapshot unlocked;
    unlocked.phase = ChestRewardPhase::ClosedUnlocked;
    InteractionState noLight;
    ResetInteractionState(noLight, HeldLightKind::None);
    FinaleSequenceSnapshot defeated;
    defeated.phase = FinaleSequencePhase::LichFalling;
    defeated.endingPhase = FinaleEndingPhase::LichFalling;
    defeated.lichDefeated = true;
    // Import only the legal pre-reward setup used elsewhere in this fixture.
    // Opening, claiming, and the carry transition use real simulation commands.
    production.ImportRewardCheckpoint(unlocked, noLight, defeated);
    InputSnapshot input;
    input.damageEnabled = false;
    input.yawRadians = query.playerYawRadians;
    input.commands.interact = 1u;
    production.StepFixed(input, fixedDelta, 1u);
    Check(production.Snapshot().chestReward.phase == ChestRewardPhase::Opening &&
              CountEvents(production, GameplayEventType::ChestOpened) == 1u,
          "production continuity opens the chest through one accepted interaction");
    for (int tick = 0; tick < 90; ++tick) production.StepFixed(input, fixedDelta, tick + 2u);
    Check(production.Snapshot().chestReward.phase == ChestRewardPhase::LanternAvailable,
          "production continuity waits for the actual lid transition before claiming");
    ++input.commands.interact;
    production.ClearEvents();
    production.StepFixed(input, fixedDelta, 92u);
    Check(CountEvents(production, GameplayEventType::LanternClaimed) == 1u &&
              production.Snapshot().interaction.heldLightPose == HeldLightPose::TransitioningToHigh,
          "production continuity claims once through the actual reward command path");
    for (int tick = 0; tick < 45; ++tick) production.StepFixed(input, fixedDelta, tick + 93u);
    CheckCombinedLanternContinuity(production, input, "production-interaction-claim");
}

} // namespace

int main()
{
    using horde::vulkan::raytracing::ResolveChestGuidanceLight;

    CheckFixtureAndProductionLanternContinuity();

    Check(static_cast<std::uint32_t>(EntityId::RewardChest) == 5u &&
              static_cast<std::uint32_t>(EntityId::RewardLantern) == 6u &&
              static_cast<std::uint8_t>(GameplayEventType::PlayerParrySucceeded) == 12u &&
              static_cast<std::uint8_t>(GameplayEventType::ChestUnlocked) == 13u &&
              static_cast<std::uint8_t>(GameplayEventType::ChestOpened) == 14u &&
              static_cast<std::uint8_t>(GameplayEventType::LanternClaimed) == 15u &&
              static_cast<std::uint8_t>(GameplayEventType::TorchExtinguished) == 16u,
          "reward entity/event values must append without renumbering stable transport IDs");
    Check(static_cast<std::uint8_t>(ChestRewardPrompt::None) == 0u &&
              static_cast<std::uint8_t>(ChestRewardPrompt::Locked) == 1u &&
              static_cast<std::uint8_t>(ChestRewardPrompt::OpenChest) == 2u &&
              static_cast<std::uint8_t>(ChestRewardPrompt::Opening) == 3u &&
              static_cast<std::uint8_t>(ChestRewardPrompt::ClaimLantern) == 4u &&
              static_cast<std::uint8_t>(ChestRewardPrompt::Unlocking) == 5u,
          "shared chest prompt values must retain the compact Android UI ABI");

    ChestRewardSnapshot guidanceLocked;
    const auto lockedGuidance = ResolveChestGuidanceLight(guidanceLocked);
    guidanceLocked.unlockPending = true;
    guidanceLocked.phaseTime = ChestRewardSequence::kUnlockDelaySeconds - 0.01f;
    const auto pendingGuidance = ResolveChestGuidanceLight(guidanceLocked);
    ChestRewardSnapshot guidanceUnlocked;
    guidanceUnlocked.phase = ChestRewardPhase::ClosedUnlocked;
    const auto unlockedGuidance = ResolveChestGuidanceLight(guidanceUnlocked);
    ChestRewardSnapshot guidanceOpening;
    guidanceOpening.phase = ChestRewardPhase::Opening;
    const auto openingGuidance = ResolveChestGuidanceLight(guidanceOpening);
    ChestRewardSnapshot guidanceLanternAvailable;
    guidanceLanternAvailable.phase = ChestRewardPhase::LanternAvailable;
    const auto availableGuidance = ResolveChestGuidanceLight(guidanceLanternAvailable);
    ChestRewardSnapshot guidanceClaimed;
    guidanceClaimed.phase = ChestRewardPhase::LanternClaimed;
    const auto claimedGuidance = ResolveChestGuidanceLight(guidanceClaimed);
    Check(lockedGuidance.strength == 0.0f && pendingGuidance.strength == 0.0f,
          "the chest guidance light must remain dark throughout the two-second sealed pause");
    Check(unlockedGuidance.strength > 0.0f &&
              openingGuidance.strength == unlockedGuidance.strength &&
              availableGuidance.strength == unlockedGuidance.strength &&
              claimedGuidance.strength == 0.0f &&
              NearlyEqual(unlockedGuidance.position[0], kRewardChestInteractionPosition.x) &&
              NearlyEqual(unlockedGuidance.position[2], kRewardChestInteractionPosition.z) &&
              unlockedGuidance.position[1] > 0.80f &&
              unlockedGuidance.position[1] < 1.35f,
          "the chest spotlight must stay on from unlock through the exposed reward and turn off on claim");


    InputSnapshot publication;
    publication.commands.attack = 7u;
    publication.commands.interact = 11u;
    publication.commands.toggleHeldLightPose = 13u;
    publication.moveForward = 0.25f;
    InputMailbox mailbox;
    const std::uint64_t publicationSequence = mailbox.Publish(publication);
    const auto consumed = mailbox.ConsumeLatest();
    Check(consumed.publicationSequence == publicationSequence &&
              consumed.snapshot.commands.attack == 7u &&
              consumed.snapshot.commands.interact == 11u &&
              consumed.snapshot.commands.toggleHeldLightPose == 13u &&
              consumed.snapshot.moveForward == 0.25f,
          "the coherent mailbox publication must carry both appended command sequences");

    ChestRewardSequence chest;
    Check(chest.Snapshot().phase == ChestRewardPhase::Locked,
          "the route-local chest must begin locked");
    Check(chest.QueryPrompt(ValidChestQuery()) == ChestRewardPrompt::Locked,
          "a nearby locked chest must publish a defeat-the-lich prompt");
    InteractionQuery promptTooFar = ValidChestQuery();
    promptTooFar.playerX += 0.051f;
    Check(chest.QueryPrompt(promptTooFar) == ChestRewardPrompt::None,
          "the chest prompt must hide outside the shared interaction range");
    Check(chest.TryInteract(ValidChestQuery()) == ChestRewardAction::None,
          "an interact edge before unlock must be rejected without changing phase");
    Check(chest.BeginUnlockCountdown() && !chest.BeginUnlockCountdown() &&
              chest.Snapshot().phase == ChestRewardPhase::Locked &&
              chest.Snapshot().unlockPending &&
              chest.QueryPrompt(ValidChestQuery()) == ChestRewardPrompt::Unlocking,
          "lich defeat must arm one shared two-second seal-breaking countdown");
    chest.Update(ChestRewardSequence::kUnlockDelaySeconds - 0.01f);
    Check(chest.Snapshot().phase == ChestRewardPhase::Locked &&
              chest.Snapshot().unlockPending &&
              chest.Snapshot().phaseTime > 1.98f &&
              chest.QueryPrompt(ValidChestQuery()) == ChestRewardPrompt::Unlocking,
          "the chest must remain sealed before the exact two-second boundary");
    chest.Update(0.01f);
    Check(!chest.Snapshot().unlockPending &&
              chest.Snapshot().phase == ChestRewardPhase::ClosedUnlocked,
          "the chest must unlock exactly at the two-second boundary");
    Check(chest.QueryPrompt(ValidChestQuery()) == ChestRewardPrompt::OpenChest,
          "an unlocked nearby chest must publish the open prompt");

    InteractionQuery tooFar = ValidChestQuery();
    tooFar.playerX += 0.051f;
    Check(chest.TryInteract(tooFar) == ChestRewardAction::None,
          "interaction beyond 1.35 metres must be rejected");
    InteractionQuery facingAway = ValidChestQuery();
    facingAway.playerYawRadians = 1.57079632679f;
    Check(chest.QueryPrompt(facingAway) == ChestRewardPrompt::None,
          "the chest prompt must hide outside the shared facing cone");
    Check(chest.TryInteract(facingAway) == ChestRewardAction::None,
          "interaction outside the 55 degree facing cone must be rejected");

    Check(chest.TryInteract(ValidChestQuery()) == ChestRewardAction::OpeningStarted &&
              chest.Snapshot().phase == ChestRewardPhase::Opening,
          "the first valid post-unlock edge must begin the one opening transition");
    Check(chest.QueryPrompt(ValidChestQuery()) == ChestRewardPrompt::Opening,
          "the opening chest must replace the button prompt with progress feedback");
    Check(chest.TryInteract(ValidChestQuery()) == ChestRewardAction::None,
          "an interact edge during opening must be consumed without buffering a claim");
    chest.Update(1.19f);
    Check(chest.Snapshot().phase == ChestRewardPhase::Opening &&
              chest.Snapshot().lidOpenProgress > 0.98f &&
              chest.Snapshot().lidOpenProgress < 1.0f,
          "the lid must remain in its deterministic 1.20 second opening phase");
    chest.Update(0.01f);
    Check(chest.Snapshot().phase == ChestRewardPhase::LanternAvailable &&
              NearlyEqual(chest.Snapshot().lidOpenProgress, 1.0f),
          "the reward must become available exactly when the lid reaches its target");
    Check(chest.QueryPrompt(ValidChestQuery()) == ChestRewardPrompt::ClaimLantern,
          "an exposed reward must publish the claim-lantern prompt");
    Check(chest.TryInteract(ValidChestQuery()) == ChestRewardAction::LanternClaimed &&
              chest.Snapshot().phase == ChestRewardPhase::LanternClaimed &&
              chest.TryInteract(ValidChestQuery()) == ChestRewardAction::None,
          "the second post-open edge must claim the reward exactly once");
    Check(chest.QueryPrompt(ValidChestQuery()) == ChestRewardPrompt::None,
          "the chest prompt must hide after the lantern is claimed");

    InteractionState interaction;
    EquipRewardLantern(interaction);
    Check(interaction.heldLightKind == HeldLightKind::RewardLantern &&
              interaction.heldLightPose == HeldLightPose::TransitioningToHigh &&
              NearlyEqual(interaction.heldLightPoseProgress, 0.0f),
          "claim must begin the shared 0.65 second high carry transition");
    AdvanceHeldLightPose(interaction, 0.64f);
    Check(interaction.heldLightPose == HeldLightPose::TransitioningToHigh,
          "the pickup raise must not finish early");
    AdvanceHeldLightPose(interaction, 0.01f);
    Check(interaction.heldLightPose == HeldLightPose::High &&
              NearlyEqual(interaction.heldLightPoseProgress, 1.0f),
          "the pickup raise must settle high at 0.65 seconds");
    Check(RequestHeldLightPoseToggle(interaction),
          "a settled claimed lantern must accept one high-to-low edge");
    Check(!RequestHeldLightPoseToggle(interaction),
          "a transition must consume further pose edges without buffering");
    AdvanceHeldLightPose(interaction, 0.5f * kHeldLightPoseTransitionSeconds);
    Check(NearlyEqual(RewardLanternLowerBlend(interaction), 0.5f),
          "the lantern light and hand must pass through half carry together");
    AdvanceHeldLightPose(interaction, 0.5f * kHeldLightPoseTransitionSeconds);
    Check(interaction.heldLightPose == HeldLightPose::Low,
          "the shared carry transition must settle low deterministically");

    FinaleSequence finale;
    Check(finale.NotifyLichDefeated() && !finale.NotifyLichDefeated() &&
              finale.Snapshot().endingPhase == FinaleEndingPhase::LichFalling,
          "the extracted finale must accept lich defeat exactly once");
    finale.Update(20.0f);
    Check(finale.Snapshot().endingPhase == FinaleEndingPhase::LichFalling &&
              NearlyEqual(finale.Snapshot().skylightOpenProgress, 0.0f),
          "defeat and platform polling must not advance the roof before reward claim");
    Check(finale.NotifyLanternClaimed(),
          "the first claim must start the extracted raise/reveal sequence");
    finale.Update(kFinaleLanternRaiseSeconds - 0.01f);
    Check(finale.Snapshot().phase == FinaleSequencePhase::RaisingLantern,
          "the finale reveal must wait for the complete pickup raise");
    finale.Update(0.01f + kFinaleLanternRevealSeconds - 0.01f);
    Check(finale.Snapshot().phase == FinaleSequencePhase::RevealingLantern &&
              NearlyEqual(finale.Snapshot().skylightOpenProgress, 0.0f),
          "the roof must remain closed through the 1.25 second reward reveal");
    finale.Update(0.01f + kFinaleSkylightOpenSeconds);
    Check(finale.Snapshot().endingPhase == FinaleEndingPhase::DawnRevealed &&
              NearlyEqual(finale.Snapshot().skylightOpenProgress, 1.0f),
          "the extracted sequence must own the existing 4.50 second roof clock");
    finale.Update(kFinaleDawnRevealSeconds);
    Check(finale.Snapshot().endingPhase == FinaleEndingPhase::Complete &&
              NearlyEqual(finale.Snapshot().dawnRevealProgress, 1.0f),
          "the extracted sequence must own the existing 1.75 second dawn clock");
    const FinaleSequenceSnapshot complete = finale.Snapshot();
    finale.Update(10.0f);
    Check(finale.Snapshot() == complete,
          "repeated ending polls after completion must not change shared finale state");

    ChestRewardSnapshot unlockedChest;
    unlockedChest.phase = ChestRewardPhase::ClosedUnlocked;
    InteractionState noTorch;
    ResetInteractionState(noTorch, HeldLightKind::None);
    FinaleSequenceSnapshot defeatedFinale;
    defeatedFinale.phase = FinaleSequencePhase::LichFalling;
    defeatedFinale.endingPhase = FinaleEndingPhase::LichFalling;
    defeatedFinale.lichDefeated = true;

    const InteractionQuery promptQuery = ValidChestQuery();
    horde::gameplay::simulation::GameSimulationConfig promptConfig;
    promptConfig.playerStartX = promptQuery.playerX;
    promptConfig.playerStartZ = promptQuery.playerZ;
    promptConfig.playerStartYawRadians = promptQuery.playerYawRadians;
    GameSimulation promptSimulation(promptConfig);
    Check(promptSimulation.Snapshot().chestPrompt == ChestRewardPrompt::Locked,
          "the immutable simulation snapshot must publish the nearby locked prompt");
    promptSimulation.ImportRewardCheckpoint(unlockedChest, noTorch, defeatedFinale);
    Check(promptSimulation.Snapshot().chestPrompt == ChestRewardPrompt::OpenChest,
          "the immutable simulation snapshot must publish the unlocked action prompt");

    ChestRewardSnapshot availableChest;
    availableChest.phase = ChestRewardPhase::LanternAvailable;
    availableChest.lidOpenProgress = 1.0f;
    GameSimulation claimedLightSimulation(promptConfig);
    claimedLightSimulation.ImportRewardCheckpoint(availableChest, noTorch, defeatedFinale);
    InputSnapshot claimLightInput;
    claimLightInput.damageEnabled = false;
    claimLightInput.hasAuthoritativePlayerPose = true;
    claimLightInput.authoritativePlayerX = promptQuery.playerX;
    claimLightInput.authoritativePlayerZ = promptQuery.playerZ;
    claimLightInput.yawRadians = promptQuery.playerYawRadians;
    claimLightInput.commands.interact = 1u;
    claimedLightSimulation.StepFixed(claimLightInput);
    const auto claimedLightSnapshot = claimedLightSimulation.Snapshot();
    const auto independentHeldLight =
        horde::vulkan::raytracing::BuildPlayerFrameLight(
            {0.0f, 1.0f, 0.0f, 1.8f}, claimedLightSnapshot.playerSupportWorldY);
    Check(claimedLightSnapshot.chestReward.phase == ChestRewardPhase::LanternClaimed &&
              claimedLightSnapshot.interaction.heldLightKind == HeldLightKind::RewardLantern &&
              ResolveChestGuidanceLight(claimedLightSnapshot.chestReward).strength == 0.0f,
          "a successful simulation claim must extinguish the chest spotlight while equipping the reward lantern");
    Check(independentHeldLight.positionStrength[3] == 1.8f,
          "the separate binding-20 held-light payload must retain its independent positive strength");

    GameSimulation lockedEdgeSimulation(promptConfig);
    InputSnapshot lockedEdgeInput;
    lockedEdgeInput.damageEnabled = false;
    lockedEdgeInput.commands.interact = 1u;
    lockedEdgeSimulation.StepFixed(lockedEdgeInput);
    Check(lockedEdgeSimulation.Snapshot().lastConsumedInteractSequence == 1u &&
              lockedEdgeSimulation.Snapshot().chestReward.phase == ChestRewardPhase::Locked &&
              CountEvents(lockedEdgeSimulation, GameplayEventType::ChestOpened) == 0u,
          "a locked interact edge must be consumed without opening or buffering");
    lockedEdgeSimulation.ImportRewardCheckpoint(unlockedChest, noTorch, defeatedFinale);
    lockedEdgeSimulation.StepFixed(lockedEdgeInput);
    Check(lockedEdgeSimulation.Snapshot().chestReward.phase == ChestRewardPhase::ClosedUnlocked &&
              CountEvents(lockedEdgeSimulation, GameplayEventType::ChestOpened) == 0u,
          "unlocking later must not replay the interact edge consumed while locked");

    GameSimulation directSimulation;
    GameSimulation mailboxSimulation;
    directSimulation.ImportRewardCheckpoint(unlockedChest, noTorch, defeatedFinale);
    mailboxSimulation.ImportRewardCheckpoint(unlockedChest, noTorch, defeatedFinale);
    InputSnapshot interactionInput;
    interactionInput.damageEnabled = false;
    interactionInput.hasAuthoritativePlayerPose = true;
    const InteractionQuery valid = ValidChestQuery();
    interactionInput.authoritativePlayerX = valid.playerX;
    interactionInput.authoritativePlayerZ = valid.playerZ;
    interactionInput.yawRadians = valid.playerYawRadians;
    interactionInput.commands.interact = 1u;
    directSimulation.StepFixed(interactionInput);
    InputMailbox simulationMailbox;
    const std::uint64_t directParityPublication = simulationMailbox.Publish(interactionInput);
    const auto mailboxInput = simulationMailbox.ConsumeLatest();
    mailboxSimulation.StepFixed(
        mailboxInput.snapshot,
        static_cast<float>(horde::gameplay::simulation::FixedStepRunner::kFixedDeltaSeconds),
        mailboxInput.publicationSequence);
    Check(directSimulation.Snapshot().lastConsumedInteractSequence == 1u &&
              directSimulation.Snapshot().chestReward.phase == ChestRewardPhase::Opening &&
              CountEvents(directSimulation, GameplayEventType::ChestOpened) == 1u &&
              mailboxSimulation.Snapshot().lastConsumedInteractSequence == 1u &&
              mailboxSimulation.Snapshot().chestReward == directSimulation.Snapshot().chestReward &&
              mailboxSimulation.Snapshot().inputPublicationSequence == directParityPublication &&
              CountEvents(mailboxSimulation, GameplayEventType::ChestOpened) == 1u,
          "direct and coherent-mailbox delivery must consume one open edge with identical state/events");

    directSimulation.ClearEvents();
    interactionInput.commands.interact = 4u;
    interactionInput.commands.toggleHeldLightPose = 3u;
    directSimulation.StepFixed(interactionInput);
    Check(directSimulation.Snapshot().lastConsumedInteractSequence == 4u,
          "unavailable interact deltas must still advance the consumed diagnostic");
    Check(directSimulation.Snapshot().lastConsumedToggleHeldLightPoseSequence == 3u,
          "unavailable pose deltas must still advance the consumed diagnostic");
    Check(directSimulation.Snapshot().chestReward.phase == ChestRewardPhase::Opening,
          "interact deltas during opening must not buffer a later claim");
    Check(directSimulation.Snapshot().interaction.heldLightKind == HeldLightKind::None &&
              CountEvents(directSimulation, GameplayEventType::LanternClaimed) == 0u,
          "unavailable reward commands must not equip or emit claim semantics");

    GameSimulation pausedSimulation;
    pausedSimulation.ImportRewardCheckpoint(unlockedChest, noTorch, defeatedFinale);
    InputSnapshot pausedInput = interactionInput;
    pausedInput.commands.interact = 1u;
    pausedInput.commands.toggleHeldLightPose = 1u;
    pausedInput.paused = true;
    pausedSimulation.AdvanceFrame(pausedInput, 1.0 / 60.0);
    pausedInput.paused = false;
    pausedSimulation.StepFixed(pausedInput);
    Check(pausedSimulation.Snapshot().lastConsumedInteractSequence == 1u &&
              pausedSimulation.Snapshot().lastConsumedToggleHeldLightPoseSequence == 1u &&
              pausedSimulation.Snapshot().chestReward.phase == ChestRewardPhase::ClosedUnlocked &&
              CountEvents(pausedSimulation, GameplayEventType::ChestOpened) == 0u,
          "pause/Home-resume must consume reward edges without replaying them after resume");

    // Android may stop the render owner immediately after publishing pause.  Model
    // that exact interleaving: no AdvanceFrame consumes the paused publication,
    // then the new owner synchronizes the coherent mailbox snapshot before it is
    // allowed to publish/resume unpaused input.
    GameSimulation directLifecycle;
    GameSimulation mailboxLifecycle;
    directLifecycle.ImportRewardCheckpoint(unlockedChest, noTorch, defeatedFinale);
    mailboxLifecycle.ImportRewardCheckpoint(unlockedChest, noTorch, defeatedFinale);
    InputSnapshot stoppedBeforeConsume = interactionInput;
    stoppedBeforeConsume.commands.attack = 3u;
    stoppedBeforeConsume.commands.parry = 2u;
    stoppedBeforeConsume.commands.dodge = 4u;
    stoppedBeforeConsume.commands.routeReset = 1u;
    stoppedBeforeConsume.commands.retry = 2u;
    stoppedBeforeConsume.commands.interact = 5u;
    stoppedBeforeConsume.commands.toggleHeldLightPose = 6u;
    stoppedBeforeConsume.paused = true;
    directLifecycle.SynchronizePausedInput(stoppedBeforeConsume, 91u);
    InputMailbox lifecycleMailbox;
    const std::uint64_t pausePublication = lifecycleMailbox.Publish(stoppedBeforeConsume);
    const auto ownerAcknowledgement = lifecycleMailbox.ConsumeLatest();
    mailboxLifecycle.SynchronizePausedInput(ownerAcknowledgement.snapshot,
                                            ownerAcknowledgement.publicationSequence);
    InputSnapshot resumedAfterAcknowledgement = stoppedBeforeConsume;
    resumedAfterAcknowledgement.paused = false;
    resumedAfterAcknowledgement.hasAuthoritativePlayerPose = false;
    directLifecycle.StepFixed(resumedAfterAcknowledgement,
                              static_cast<float>(horde::gameplay::simulation::FixedStepRunner::kFixedDeltaSeconds),
                              92u);
    const std::uint64_t resumePublication =
        lifecycleMailbox.Publish(resumedAfterAcknowledgement);
    const auto resumedMailboxInput = lifecycleMailbox.ConsumeLatest();
    mailboxLifecycle.StepFixed(resumedMailboxInput.snapshot,
                               static_cast<float>(horde::gameplay::simulation::FixedStepRunner::kFixedDeltaSeconds),
                               resumedMailboxInput.publicationSequence);
    const auto& directLifecycleSnapshot = directLifecycle.Snapshot();
    const auto& mailboxLifecycleSnapshot = mailboxLifecycle.Snapshot();
    Check(directLifecycleSnapshot.lastConsumedAttackSequence == 3u &&
              directLifecycleSnapshot.lastConsumedParrySequence == 2u &&
              directLifecycleSnapshot.lastConsumedDodgeSequence == 4u &&
              directLifecycleSnapshot.lastConsumedRouteResetSequence == 1u &&
              directLifecycleSnapshot.lastConsumedRetrySequence == 2u &&
              directLifecycleSnapshot.lastConsumedInteractSequence == 5u &&
              directLifecycleSnapshot.lastConsumedToggleHeldLightPoseSequence == 6u &&
              directLifecycleSnapshot.chestReward.phase == ChestRewardPhase::ClosedUnlocked &&
              directLifecycle.Events().Empty(),
          "stop-before-consume synchronization must discard every paused edge without world actions or events");
    Check(mailboxLifecycleSnapshot.lastConsumedAttackSequence ==
                  directLifecycleSnapshot.lastConsumedAttackSequence &&
              mailboxLifecycleSnapshot.lastConsumedParrySequence ==
                  directLifecycleSnapshot.lastConsumedParrySequence &&
              mailboxLifecycleSnapshot.lastConsumedDodgeSequence ==
                  directLifecycleSnapshot.lastConsumedDodgeSequence &&
              mailboxLifecycleSnapshot.lastConsumedRouteResetSequence ==
                  directLifecycleSnapshot.lastConsumedRouteResetSequence &&
              mailboxLifecycleSnapshot.lastConsumedRetrySequence ==
                  directLifecycleSnapshot.lastConsumedRetrySequence &&
              mailboxLifecycleSnapshot.lastConsumedInteractSequence ==
                  directLifecycleSnapshot.lastConsumedInteractSequence &&
              mailboxLifecycleSnapshot.lastConsumedToggleHeldLightPoseSequence ==
                  directLifecycleSnapshot.lastConsumedToggleHeldLightPoseSequence &&
              mailboxLifecycleSnapshot.chestReward == directLifecycleSnapshot.chestReward &&
              mailboxLifecycle.Events().Empty() &&
              pausePublication == 1u && resumePublication == 2u &&
              mailboxLifecycleSnapshot.inputPublicationSequence == resumePublication,
          "owner acknowledgement and direct delivery must resume with identical consumed sequences and no replay");

    GameSimulation importReset;
    importReset.ImportRewardCheckpoint(unlockedChest, noTorch, defeatedFinale);
    importReset.ResetRoute();
    Check(importReset.Snapshot().chestReward.phase == ChestRewardPhase::Locked &&
              importReset.Snapshot().finale.phase == FinaleSequencePhase::Inactive &&
              importReset.Snapshot().interaction.heldLightKind == HeldLightKind::Torch &&
              ResolveChestGuidanceLight(importReset.Snapshot().chestReward).strength == 0.0f &&
              importReset.Events().Empty(),
          "route reset must clear imported reward/finale state and stale semantic events");

    GameSimulation retryReset;
    retryReset.ImportRewardCheckpoint(unlockedChest, noTorch, defeatedFinale);
    retryReset.RetryEncounter();
    Check(retryReset.Snapshot().chestReward.phase == ChestRewardPhase::Locked &&
              retryReset.Snapshot().finale.phase == FinaleSequencePhase::Inactive &&
              retryReset.Snapshot().interaction.heldLightKind == HeldLightKind::Torch &&
              ResolveChestGuidanceLight(retryReset.Snapshot().chestReward).strength == 0.0f &&
              retryReset.Events().Empty(),
          "retry must restore route-local reward authority without replaying semantic events");

    GameSimulation endingPolls;
    ChestRewardSnapshot claimedChest;
    claimedChest.phase = ChestRewardPhase::LanternClaimed;
    claimedChest.lidOpenProgress = 1.0f;
    InteractionState claimedInteraction;
    claimedInteraction.heldLightKind = HeldLightKind::RewardLantern;
    claimedInteraction.heldLightPose = HeldLightPose::High;
    FinaleSequenceSnapshot almostComplete;
    almostComplete.phase = FinaleSequencePhase::DawnRevealed;
    almostComplete.endingPhase = FinaleEndingPhase::DawnRevealed;
    almostComplete.phaseTime = kFinaleDawnRevealSeconds - 0.01f;
    almostComplete.skylightOpenProgress = 1.0f;
    almostComplete.dawnRevealProgress = 0.99f;
    almostComplete.lichDefeated = true;
    almostComplete.lanternClaimed = true;
    endingPolls.ImportRewardCheckpoint(claimedChest, claimedInteraction, almostComplete);
    InputSnapshot endingInput;
    endingInput.damageEnabled = false;
    endingPolls.StepFixed(endingInput);
    std::size_t finaleCompletedCount =
        CountEvents(endingPolls, GameplayEventType::FinaleCompleted);
    endingPolls.ClearEvents();
    for (int poll = 0; poll < 120; ++poll)
    {
        endingPolls.AdvanceFrame(endingInput, 1.0 / 60.0);
        finaleCompletedCount += CountEvents(endingPolls, GameplayEventType::FinaleCompleted);
        endingPolls.ClearEvents();
    }
    Check(endingPolls.Snapshot().finale.endingPhase == FinaleEndingPhase::Complete &&
              finaleCompletedCount == 1u,
          "repeated platform ending polls must observe one delayed FinaleCompleted event");

    chest.Reset();
    finale.Reset();
    ResetInteractionState(interaction, HeldLightKind::Torch);
    Check(chest.Snapshot().phase == ChestRewardPhase::Locked &&
              finale.Snapshot().phase == FinaleSequencePhase::Inactive &&
              interaction.heldLightKind == HeldLightKind::Torch,
          "route reset/retry/import foundations must restore reward authorities without stale state");

    if (!passed) return EXIT_FAILURE;
    std::cout << "Lantern reward interaction, command, and finale tests passed\n";
    return EXIT_SUCCESS;
}

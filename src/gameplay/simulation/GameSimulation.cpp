#include "scene/TombDressingContact.h"
#include "gameplay/simulation/GameSimulation.h"
#include "gameplay/traversal/BellwetherWaymarker.h"
#include "gameplay/traversal/ChapterTerrainMovement.h"
#include "gameplay/traversal/BellwetherTavernRoute.h"
#include "gameplay/healing/FlaskRestSites.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "gameplay/CorridorCollision.h"
#include "gameplay/ShowcaseGameplay.h"
#include "gameplay/ShowcaseCheckpoints.h"
#include "gameplay/effects/BellwetherHearth.h"
#include "gameplay/effects/BellwetherRoomLights.h"
#include "gameplay/effects/KeeperTorchLighting.h"

namespace horde::gameplay::simulation
{
namespace
{

constexpr float kMinimumPitch = -0.32f;
constexpr float kMaximumPitch = 0.28f;
constexpr float kDodgeDurationSeconds = 0.20f;
constexpr float kDodgeDistanceMetres = 0.90f;
constexpr float kDodgeCooldownSeconds = 0.55f;
constexpr float kRunSpeedMetresPerSecond = 3.2f;
constexpr float kMovementAccelerationMetresPerSecondSquared = 8.0f;
constexpr std::size_t kUndergroundFireEmitterCount=1+effects::kKeeperTorchAnchors.size();
static_assert(kUndergroundFireEmitterCount<=effects::kFireEmitterCapacity);

float FiniteOr(float value, float fallback)
{
    return std::isfinite(value) ? value : fallback;
}

std::uint64_t SequenceDelta(std::uint64_t newer, std::uint64_t older)
{
    return newer >= older ? newer - older : 0u;
}

std::uint64_t SequenceFor(const SimulationCommandSequences& commands,
                          const CombatInputEdgeKind kind)
{
    switch (kind)
    {
    case CombatInputEdgeKind::Attack: return commands.attack;
    case CombatInputEdgeKind::Parry: return commands.parry;
    case CombatInputEdgeKind::Dodge: return commands.dodge;
    }
    return 0u;
}

std::size_t CombatKindIndex(const CombatInputEdgeKind kind)
{
    switch (kind)
    {
    case CombatInputEdgeKind::Attack: return 0u;
    case CombatInputEdgeKind::Parry: return 1u;
    case CombatInputEdgeKind::Dodge: return 2u;
    }
    return 0u;
}

EntityId SkeletonEntity(std::size_t index)
{
    return index == 0u ? EntityId::SkeletonA : EntityId::SkeletonB;
}

} // namespace

GameSimulation::GameSimulation(GameSimulationConfig config)
    : config_(config),
      playerX_(config.playerStartX),
      playerZ_(config.playerStartZ),
      playerYawRadians_(config.playerStartYawRadians),
      playerPitchRadians_(std::clamp(FiniteOr(config.playerStartPitchRadians, 0.0f),
                                    kMinimumPitch, kMaximumPitch)),
      chapterCompanion_(config.companionTurnStart)
{
    if (!IsShowcasePlayerPositionWalkable(playerX_, playerZ_))
    {
        playerX_ = kPlayerSpawn.x;
        playerZ_ = kPlayerSpawn.z;
    }
    config_.movementSpeedMetresPerSecond = std::max(0.0f, config_.movementSpeedMetresPerSecond);
    for (std::size_t index = 0u; index < effects::kKeeperTorchAnchors.size(); ++index)
    {
        const auto& anchor = effects::kKeeperTorchAnchors[index];
        fireEmitters_[index + 1u] = effects::MakeWorldTorchFireEmitter(anchor.stableId, anchor.seed);
    }
    bellwetherFireEmitters_={effects::MakeBellwetherHearthFireEmitter(),
                           effects::MakeBellwetherCandleFireEmitter(),
                           effects::MakeBellwetherRiverForkLampFireEmitter(),
                           effects::MakeBellwetherRelicStallLampFireEmitter(),
                           effects::MakeBellwetherSmithLampFireEmitter(),
                           effects::MakeBellwetherGrateLampFireEmitter(),
                           effects::MakeBellwetherMillBenchLampFireEmitter(),
                           effects::MakeBellwetherPorchLampFireEmitter(),
                           effects::MakeGardenHouseWindowEmitter(),
                           effects::MakeSquareWaymarkerLampEmitter(),
                           effects::MakeHouseBLampEmitter(),
                           effects::MakeChurchRecordLampEmitter(),
                           effects::MakeWorkingSquareLampEmitter(),
                           effects::MakeWorkingSquareStoreLampEmitter(),
                           effects::MakeFootwayLampEmitter(),
                           effects::MakeGardenWashLampEmitter(),
                           effects::MakeTavernWindowLampEmitter(),
                           effects::MakeStorePackingLamp()};
    nearbyRoomFire_.reset();
    combatTeaching_.Reset(config_.combatFoundation1_7);
    skeletonRevival_.Reset(config_.skeletonRevival1_7 && config_.combatFoundation1_7 &&
                          config_.waterfallSkeletonEncounter);
    lichEncounter_.SetReadableCombat(CurrentCombatRules());
    lichEncounter_.SetChapterDeathPresentation(config_.developmentRescueJourney && CurrentCombatRules());
    enemyDirector_.Reset();
    activeEnemyKind_ = enemyDirector_.Snapshot().selectedEnemy;
    if (config_.waterfallSkeletonEncounter)
    {
        swordCombat_.Reset(kSkeletonEnemyCapacity, kWaterfallSkeletonPairCenter,
                           &kWaterfallSkeletonGuardSpawns, CurrentCombatRules() ? 2 : 1);
        combatSnapshot_ = swordCombat_.Snapshot();
    }
    else if (CurrentCombatRules())
    {
        swordCombat_.Reset(kSkeletonEnemyCapacity, {0.0f, -4.65f}, nullptr, 2);
    }
    combatSnapshot_ = swordCombat_.Snapshot();
    torchFailureSnapshot_ = torchFailure_.Snapshot();
    ResetSwordEquipment();
    ResolveHeldItems();
    lanternPendulum_.Reset(
        heldItemFixedStepState_.worldFromLeftHand,
        heldItemFixedStepState_.kinematics.rewardLanternPresentationYawRadians);
    ResolvePlayerAnimation(0.0f);
    ResolveFireEmitters(0.0f);
    RefreshSnapshot(lastInput_);
}

bool GameSimulation::IsBellwetherResidentReady(traversal::ResidentMask resident) const
{
    if(config_.bellwetherCombinedResidents)return (bellwetherResidentMask_&resident)!=0;
    switch(resident) {
    case traversal::kRecordKeeperResident:
        return config_.bellwetherSpecialist==bellwether::Specialist::RecordKeeper;
    case traversal::kArtificerResident:
        return config_.bellwetherSpecialist==bellwether::Specialist::Artificer;
    case traversal::kSalvagerResident:
        return config_.bellwetherSpecialist==bellwether::Specialist::Salvager;
    case traversal::kRelicDealerResident:
        return config_.bellwetherTavernKeeperAdmitted && config_.bellwetherSpecialist==bellwether::Specialist::RelicDealer;
    default:return false;
    }
}

bool GameSimulation::IsBellwetherTavernKeeperReady() const
{
    return config_.bellwetherCombinedResidents ?
        IsBellwetherResidentReady(traversal::kTavernKeeperResident) : config_.bellwetherTavernKeeperAdmitted;
}

bool GameSimulation::PublishBellwetherResidents(traversal::ResidentMask residents)
{
    if(!config_.bellwetherCombinedResidents || (residents&~traversal::kAllResidentMask)!=0)return false;
    unsigned count=0;
    for(auto bits=residents;bits;bits=static_cast<traversal::ResidentMask>(bits&(bits-1u)))++count;
    if(count>2)return false;
    if(bellwetherResidentMask_==residents)return true;
    bellwetherResidentMask_=residents;
    EnsureBellwetherResidentPoses(true);
    RefreshSnapshot(lastInput_);
    return true;
}

std::uint32_t GameSimulation::AdvanceFrame(const InputSnapshot& publishedInput,
                                           double frameDeltaSeconds,
                                           std::uint64_t inputPublicationSequence,
                                           std::uint64_t ownerAdvanceSteadyNs)
{
    const auto input=FilterCampaignInput(publishedInput,inputPublicationSequence);
    const bool teachingCardHold = HoldForCombatTeachingCard(input, true);
    lastInput_ = input;
    inputPublicationSequence_ = inputPublicationSequence;
    if(input.paused) { chapterDialogue_.Pause(); chapterSkipFloor_=std::max(chapterSkipFloor_,input.commands.dialogueSkip); }
    const bool presentationWasActive = combatPresentation_.Snapshot().parrySuccessActive;
    if (!teachingCardHold) combatPresentation_.AdvanceFrame(frameDeltaSeconds, input.paused);
    const std::size_t eventsBeforeFrame = events_.Size();
    snapshot_.eventsEmittedThisTick = 0u;
    snapshot_.eventsEmittedThisFrame = 0u;
    if (ownerAdvanceSteadyNs != 0u)
    {
        ScheduleTimestampedCombatEdges(input, frameDeltaSeconds,
                                       ownerAdvanceSteadyNs,
                                       inputPublicationSequence);
        previousOwnerAdvanceSteadyNs_ = std::max(previousOwnerAdvanceSteadyNs_,
                                                  ownerAdvanceSteadyNs);
        IngestCommands(input, false);
    }
    else
    {
        if (previousOwnerAdvanceSteadyNs_ != 0u)
        {
            ClearScheduledCombatEdges(true);
            pendingAttackCommands_ = 0u;
            pendingParryCommands_ = 0u;
            pendingDodgeCommands_ = 0u;
        }
        previousOwnerAdvanceSteadyNs_ = 0u;
        IngestCommands(input);
    }
    if (ConsumeWorldCommand())
    {
        RefreshSnapshot(input);
        snapshot_.simulationTicksThisFrame = 0u;
        snapshot_.fixedStepAccumulatorSeconds = fixedStepRunner_.AccumulatorSeconds();
        snapshot_.catchUpOverrunCount = fixedStepRunner_.OverrunCount();
        return 0u;
    }
    if (teachingCardHold)
    {
        DiscardCombatTeachingCardInput(input);
        lastInput_.paused = true;
        fixedStepRunner_.ResetAccumulator();
        RefreshSnapshot(lastInput_);
        snapshot_.simulationTicksThisFrame = 0u;
        snapshot_.fixedStepAccumulatorSeconds = 0.0;
        return 0u;
    }
    if (input.paused)
    {
        DiscardFlaskRequests();
        forestBird_.Reset();localAmbience_.Reset();
        ClearCrouchIntent();
        combatContactTrace_.Clear();
        gameplayTimeScale_ = 1.0f;
        ClearQueuedDrawAttack();
        ClearScheduledCombatEdges(true);
        lastConsumedAttackSequence_ = std::max(lastConsumedAttackSequence_, latestAttackSequence_);
        pendingAttackCommands_ = 0u;
        lastConsumedParrySequence_ = std::max(lastConsumedParrySequence_, latestParrySequence_);
        pendingParryCommands_ = 0u;
        lastConsumedDodgeSequence_ = std::max(lastConsumedDodgeSequence_, latestDodgeSequence_);
        pendingDodgeCommands_ = 0u;
        lastConsumedInteractSequence_ += pendingInteractCommands_;
        pendingInteractCommands_ = 0u;
        lastConsumedToggleHeldLightPoseSequence_ += pendingToggleHeldLightPoseCommands_;
        pendingToggleHeldLightPoseCommands_ = 0u;
        lastConsumedRunToggleSequence_ = std::max(
            lastConsumedRunToggleSequence_, latestRunToggleSequence_);
        lastConsumedClearRunIntentSequence_ = std::max(
            lastConsumedClearRunIntentSequence_, latestClearRunIntentSequence_);
        pendingRunToggleCommands_ = 0u;
        pendingClearRunIntentCommands_ = 0u;
        ClearRunIntent();
        dodgeRemainingSeconds_ = 0.0f;
        CancelCombatTransients();
        walkVisualAmount_ = 0.0f;
        snapshot_.playerTravelledThisTick = 0.0f;
        ResetPlayerFootsteps();
        for (PlayerFootstepCadence& cadence : enemyFootsteps_)
        {
            cadence.Reset();
        }
        lanternPendulum_.Reset(
            RescueLanternHinge(),
            heldItemFixedStepState_.kinematics.rewardLanternPresentationYawRadians);
        lanternPendulumResetPending_ = true;
    }
    const std::uint32_t ticks = fixedStepRunner_.Advance(
        frameDeltaSeconds,
        input.paused,
        [this, &input, inputPublicationSequence](float fixedDeltaSeconds)
        {
            StepFixedTick(input, fixedDeltaSeconds, inputPublicationSequence);
            if (input.tutorialCardsEnabled && HoldForCombatTeachingCard(input, false))
            {
                DiscardCombatTeachingCardInput(input);
                fixedStepRunner_.ResetAccumulator();
            }
        });
    // Ticked frames already resolved the final pose. Refresh only when a
    // zero-tick frame ages or cancels an existing presentation envelope.
    if (ticks == 0u && (presentationWasActive || presentationPoseDirty_))
    {
        // Synchronize zero-tick/paused frames to current input and viewport
        // without advancing a simulation step.
        ResolveHeldItems();
        ResolvePlayerAnimation(0.0f);
    }
    presentationPoseDirty_ = false;
    RefreshSnapshot(input);
    snapshot_.simulationTicksThisFrame = ticks;
    snapshot_.fixedStepAccumulatorSeconds = fixedStepRunner_.AccumulatorSeconds();
    snapshot_.catchUpOverrunCount = fixedStepRunner_.OverrunCount();
    snapshot_.eventsEmittedThisFrame = events_.Size() >= eventsBeforeFrame
        ? events_.Size() - eventsBeforeFrame
        : 0u;
    return ticks;
}

bool GameSimulation::HoldForCombatTeachingCard(const InputSnapshot& input, bool acceptResponse)
{
    const auto& teaching = combatTeaching_.Snapshot();
    if (teaching.generation != combatTeachingCardGeneration_)
    {
        combatTeachingCardGeneration_ = teaching.generation;
        combatTeachingCardToken_ = 0;
        acknowledgedTeachingCards_ = 0;
        combatTeachingCardAwaitingRelease_ = false;
    }
    if (combatTeachingCardAwaitingRelease_ && input.tutorialCardsEnabled)
    {
        if (acceptResponse && !input.paused && input.moveForward == 0.f && input.moveStrafe == 0.f &&
            !input.attackHeld && !input.guardHeld && !input.runHeld && !input.crouchHeld)
            combatTeachingCardAwaitingRelease_ = false;
        return true;
    }
    combatTeachingCardAwaitingRelease_ = false;
    const bool eligible = input.tutorialCardsEnabled && input.tutorialEnabled &&
        config_.sequentialPractice1_7 && config_.waterfallSkeletonEncounter &&
        CurrentCombatRules() && !teaching.exitPending && HasCombatTeachingCard(teaching.stage) &&
        activeEnemyKind_ == EnemyKind::Skeleton && combatSnapshot_.aliveCount > 0 &&
        playerVitals_.Snapshot().phase == PlayerLifePhase::Alive &&
        SwordDefenseReady() && IsWaterfallSkeletonArena(playerX_, playerZ_);
    if (!eligible)
    {
        combatTeachingCardToken_ = 0;
        return false;
    }
    const auto stage = static_cast<std::uint8_t>(teaching.stage);
    const auto stageMask = static_cast<std::uint8_t>(1u << stage);
    if (combatTeachingCardToken_ == 0 && !input.paused && !(acknowledgedTeachingCards_ & stageMask))
    {
        combatTeachingCardToken_ = (++combatTeachingCardSerial_ << 3) | stage;
        combatTeachingCardResponseFloor_ = input.tutorialCardResponseSequence;
    }
    if (combatTeachingCardToken_ == 0) return false;
    if (acceptResponse && !input.paused &&
        input.tutorialCardResponseSequence > combatTeachingCardResponseFloor_ &&
        (input.tutorialCardResponse & ~kSkipCombatTeachingCard) == combatTeachingCardToken_)
    {
        acknowledgedTeachingCards_ |= stageMask;
        combatTeachingCardToken_ = 0;
        combatTeachingCardAwaitingRelease_ = true;
        if (input.tutorialCardResponse & kSkipCombatTeachingCard) combatTeaching_.Skip();
    }
    return true;
}

void GameSimulation::DiscardCombatTeachingCardInput(const InputSnapshot& input)
{
    // Flush edge commands without altering encounter, defense or animation clocks.
    const auto parrySource = parrySourceCommandSequence_;
    ClearScheduledCombatEdges(true);
    parrySourceCommandSequence_ = parrySource;
    lastConsumedAttackSequence_ = latestAttackSequence_;
    lastConsumedParrySequence_ = latestParrySequence_;
    lastConsumedDodgeSequence_ = latestDodgeSequence_;
    lastConsumedInteractSequence_ = latestInteractSequence_;
    lastConsumedToggleHeldLightPoseSequence_ = latestToggleHeldLightPoseSequence_;
    lastConsumedRunToggleSequence_ = latestRunToggleSequence_;
    lastConsumedClearRunIntentSequence_ = latestClearRunIntentSequence_;
    lastConsumedCrouchToggleSequence_ = latestCrouchToggleSequence_;
    lastConsumedClearCrouchIntentSequence_ = latestClearCrouchIntentSequence_;
    lastConsumedDrinkFlaskSequence_ = latestDrinkFlaskSequence_;
    lastConsumedRestSequence_ = latestRestSequence_;
    pendingAttackCommands_ = pendingParryCommands_ = pendingDodgeCommands_ = 0u;
    pendingInteractCommands_ = pendingToggleHeldLightPoseCommands_ = 0u;
    pendingRunToggleCommands_ = pendingClearRunIntentCommands_ = 0u;
    pendingCrouchToggleCommands_ = pendingClearCrouchIntentCommands_ = 0u;
    pendingDrinkFlaskCommands_ = pendingRestCommands_ = 0u;
    chapterSkipFloor_ = std::max(chapterSkipFloor_, input.commands.dialogueSkip);
}

void GameSimulation::StepFixed(const InputSnapshot& publishedInput,
                               float fixedDeltaSeconds,
                               std::uint64_t inputPublicationSequence)
{
    const auto input=FilterCampaignInput(publishedInput,inputPublicationSequence);
    // Direct deterministic stepping is also a valid presentation boundary.
    combatPresentation_.AdvanceFrame(fixedDeltaSeconds, input.paused);
    StepFixedTick(input, fixedDeltaSeconds, inputPublicationSequence, false);
}

void GameSimulation::StepFixedTick(const InputSnapshot& input,
                                   float fixedDeltaSeconds,
                                   std::uint64_t inputPublicationSequence,
                                   const bool activateTimestampedEdges)
{
    fixedDeltaSeconds = std::clamp(fixedDeltaSeconds, 0.0f, 0.05f);
    const float dialogueDeltaSeconds = fixedDeltaSeconds;
    lastInput_ = input;
    inputPublicationSequence_ = inputPublicationSequence;
    ++tickIndex_;
    const std::size_t eventsBefore = events_.Size();
    snapshot_.eventsEmittedThisTick = 0u;

    IngestCommands(input);
    if (activateTimestampedEdges)
        ActivateScheduledCombatEdges();
    const bool flaskCompeting=FlaskCompetingIntent(input);
    if(config_.healingFlask1_7 && flaskCompeting) {
        if(!input.paused && healingFlask_.Snapshot().action!=healing::FlaskAction::Idle)
            flaskInterruptedUntilTick_=tickIndex_+180;
        CancelFlaskUtility();
        healingFlask_.Cancel();
    }
    const auto& beforeFlaskHealth=playerVitals_.Snapshot();
    const int healthBeforeEncounter=beforeFlaskHealth.vitality*2-(beforeFlaskHealth.halfHeart?1:0);
    if (ConsumeWorldCommand())
    {
        RefreshSnapshot(input);
        snapshot_.eventsEmittedThisTick = 0u;
        return;
    }

    if(config_.sequentialPractice1_7 && config_.developmentRescueJourney && rescueTraversal_.Snapshot().exteriorSide)
        combatTeaching_.LeaveOpeningEncounter();
    // The opening lesson must not grant immunity throughout the Keeper fight.
    // Existing explicit Keeper practice is retained by the lesson owner.
    if(config_.sequentialPractice1_7 && activeEnemyKind_==EnemyKind::Lich)
        combatTeaching_.LeaveOpeningEncounter();
    combatTeaching_.SetSequentialPractice(config_.sequentialPractice1_7);
    combatTeaching_.SetNaturalContinuation(config_.naturalPracticeRevival1_7 && UsesSkeletonRevival());
    combatTeaching_.AdvanceOpeningExit(fixedDeltaSeconds,input.paused);
    combatTeaching_.Update(input.tutorialEnabled,
        input.tutorialSlowdownEnabled, input.paused ||
            playerVitals_.Snapshot().phase != PlayerLifePhase::Alive ||
            IsKeeperRevealing(lichEncounter_.Snapshot().revealPhase),
        combatSnapshot_, lichEncounter_.Snapshot(), activeEnemyKind_, CurrentCombatRules());
    gameplayTimeScale_ = combatTeaching_.Snapshot().simulationTimeScale;
    const float gestureSeconds=fixedDeltaSeconds; // Input hold duration is not dilated combat time.
    fixedDeltaSeconds *= gameplayTimeScale_;
    const bool wasAlive = playerVitals_.Snapshot().phase == PlayerLifePhase::Alive;
    playerVitals_.Update(fixedDeltaSeconds);
    const bool playerAlive = playerVitals_.Snapshot().phase == PlayerLifePhase::Alive;
    if (config_.developmentRescueJourney && !input.paused && playerAlive)
        stockIdle_.Step(playerX_, playerZ_, dialogueDeltaSeconds);
    // The incoming headrace approaches from -Z. A positive rotation about
    // local +X carries the wheel's top toward +Z, downstream. Keep the
    // operating wheel tied to active 60 Hz simulation time so pause freezes
    // it and a restored operating mill starts from the same zero phase.
    if (!input.paused && bellwether::IsMillWaterwheelOperating(millPreparation_))
    {
        millWaterwheelAngleRadians_ += bellwether::kMillWaterwheelRadiansPerSecond * dialogueDeltaSeconds;
        if (millWaterwheelAngleRadians_ >= bellwether::kMillWaterwheelTwoPi)
            millWaterwheelAngleRadians_ -= bellwether::kMillWaterwheelTwoPi;
    }
    if (input.paused || !playerAlive)
    {
        DiscardFlaskRequests();
        ClearCrouchIntent();
        ClearQueuedDrawAttack();
        if (!playerAlive && heldItems_[1].transition.active)
        {
            horde::gameplay::items::InterruptHeldItemTransition(heldItems_[1], tickIndex_);
            automaticSwordDrawBlocksDefense_ = false;
        }
        if (!playerAlive) ResetFlaskUtility();
        ClearScheduledCombatEdges(true);
        lastConsumedAttackSequence_ = std::max(lastConsumedAttackSequence_, latestAttackSequence_);
        pendingAttackCommands_ = 0u;
        lastConsumedParrySequence_ = std::max(lastConsumedParrySequence_, latestParrySequence_);
        pendingParryCommands_ = 0u;
        lastConsumedDodgeSequence_ = std::max(lastConsumedDodgeSequence_, latestDodgeSequence_);
        pendingDodgeCommands_ = 0u;
        lastConsumedInteractSequence_ += pendingInteractCommands_;
        pendingInteractCommands_ = 0u;
        lastConsumedToggleHeldLightPoseSequence_ += pendingToggleHeldLightPoseCommands_;
        pendingToggleHeldLightPoseCommands_ = 0u;
        lastConsumedRunToggleSequence_ = std::max(
            lastConsumedRunToggleSequence_, latestRunToggleSequence_);
        lastConsumedClearRunIntentSequence_ = std::max(
            lastConsumedClearRunIntentSequence_, latestClearRunIntentSequence_);
        pendingRunToggleCommands_ = 0u;
        pendingClearRunIntentCommands_ = 0u;
        ClearRunIntent();
        dodgeRemainingSeconds_ = 0.0f;
        CancelCombatTransients();
    }
    if (!input.paused && playerAlive)
    {
        enemyHitParticles_.Step(fixedDeltaSeconds);
        walkTime_ += fixedDeltaSeconds;
        const float previousWalkCycleTime = walkCycleTime_;
        walkCycleTime_ += fixedDeltaSeconds;
        StepRescueJourney(fixedDeltaSeconds<=0);
        if (!rescueMovementSuppressedThisTick_)
            UpdateMovement(input, fixedDeltaSeconds, previousWalkCycleTime);
        PrepareFlaskUtility(input, flaskCompeting);
        if (FlaskUtilityBusy()) DiscardUtilityCombatCommands();
        AdvanceSwordEquipment(fixedDeltaSeconds);
        AdvanceFlaskUtility(fixedDeltaSeconds);
        const bool torchWasTriggered = torchFailureSnapshot_.triggered;
        torchFailureSnapshot_ = torchFailure_.Update(fixedDeltaSeconds,
                                           playerX_,
                                           playerZ_,
                                           playerYawRadians_,
                                           playerPitchRadians_);
        if (!torchWasTriggered && torchFailureSnapshot_.triggered)
        {
            Emit(GameplayEventType::TorchExtinguished,
                 EntityId::Player,
                 EntityId::Invalid,
                 torchFailureSnapshot_.droppedX,
                 torchFailureSnapshot_.droppedZ);
        }
        UpdateEncounters(input, fixedDeltaSeconds);
        UpdateSwordSheathHold(input,gestureSeconds);
        UpdateRewardSequence(fixedDeltaSeconds, true);
        AdvanceWaysideArchive(fixedDeltaSeconds);
        AdvanceTavernDoor(fixedDeltaSeconds);
        ResolveHeldItems();
        RecordSuccessfulHitParticles();
        RecordSwordContactTrace();
        if (interactionState_.heldLightKind ==
            horde::gameplay::interactions::HeldLightKind::RewardLantern)
        {
            if (lanternPendulumResetPending_)
            {
                lanternPendulum_.Reset(
                    RescueLanternHinge(),
                    heldItemFixedStepState_.kinematics.rewardLanternPresentationYawRadians);
                lanternPendulumResetPending_ = false;
            }
            else
            {
                lanternPendulum_.StepFixed(
                    RescueLanternHinge(), fixedDeltaSeconds,
                    heldItemFixedStepState_.kinematics.rewardLanternPresentationYawRadians,
                    treasurePurse_.lanternFittingPurchased ? horde::gameplay::interactions::LanternHinge::Fitted
                                                         : horde::gameplay::interactions::LanternHinge::Standard);
            }
        }
        else
        {
            lanternPendulum_.Reset(
                RescueLanternHinge(),
                heldItemFixedStepState_.kinematics.rewardLanternPresentationYawRadians);
            lanternPendulumResetPending_ = true;
        }
        ResolvePlayerAnimation(fixedDeltaSeconds);
        ResolveFireEmitters(fixedDeltaSeconds);
    }
    else
    {
        StepRescueJourney(true);
        snapshot_.playerTravelledThisTick = 0.0f;
        walkVisualAmount_ = 0.0f;
        ResetPlayerFootsteps();
        for (PlayerFootstepCadence& cadence : enemyFootsteps_)
        {
            cadence.Reset();
        }
        lanternPendulum_.Reset(
            RescueLanternHinge(),
            heldItemFixedStepState_.kinematics.rewardLanternPresentationYawRadians);
        lanternPendulumResetPending_ = true;
    }

    if (wasAlive && playerVitals_.Snapshot().phase != PlayerLifePhase::Alive)
    {
        ResetFlaskUtility();
        ClearRunIntent();
        ClearQueuedDrawAttack();
        if (heldItems_[1].transition.active)
        {
            horde::gameplay::items::InterruptHeldItemTransition(heldItems_[1], tickIndex_);
            automaticSwordDrawBlocksDefense_ = false;
        }
        ClearScheduledCombatEdges(true);
        pendingAttackCommands_ = 0u;
        pendingParryCommands_ = 0u;
        pendingDodgeCommands_ = 0u;
        pendingInteractCommands_ = 0u;
        pendingToggleHeldLightPoseCommands_ = 0u;
        dodgeRemainingSeconds_ = 0.0f;
        CancelCombatTransients();
    }

    // Speech duration follows the unscaled active fixed-step clock. Combat,
    // movement and poses still share the teaching time scale; pause freezes both.
    UpdateChapterDialogue(input,dialogueDeltaSeconds);
    if(!input.paused) {
        AdvanceMillDriveTest(fixedDeltaSeconds);
        AdvanceMillLeakTest(fixedDeltaSeconds);
        AdvanceShorePractice();
    }
    if(!config_.developmentRescueJourney || playerVitals_.Snapshot().phase!=PlayerLifePhase::Alive)
        dialogueDucking_.Reset();
    else if(!input.paused) {
        const auto& line = dialogue::Spec(chapterDialogue_.State().line);
        const bool recorded = line.audio[0] != '\0' ||
            config_.bellwetherRecordedVoiceLines[static_cast<std::size_t>(line.id)];
        dialogueDucking_.Step(recorded && input.chapterVoiceEnabled, dialogueDeltaSeconds);
    }
    RefreshSnapshot(input);
    // Revalidate after damage, death and newly-started dialogue. No further
    // health/action mutation can intervene before this owner snapshot is used.
    StepHealingFlask(input,fixedDeltaSeconds,flaskCompeting,healthBeforeEncounter);
    if(dialogueDeltaSeconds>0) {
        const bool exteriorContact = ChapterLocalAmbience::StockEligible(snapshot_) ||
            ChapterLocalAmbience::MillEligible(snapshot_);
        const auto bird=exteriorContact?forestBird_.Step(false):forestBird_.Step(snapshot_);
        // Preserve a centred ambient
        // source/listener tuple rather than invent a perched gameplay actor.
        if(bird==ForestBirdAmbience::Cue::PlayFoliage)
            Emit(GameplayEventType::ForestFoliage,EntityId::Invalid,EntityId::Invalid,
                ForestBirdAmbience::kFoliagePosition.x,ForestBirdAmbience::kFoliagePosition.z,
                ForestBirdAmbience::kFoliageGain*ForestBirdAmbience::FoliageRangeGain(snapshot_),0,
                ForestBirdAmbience::kFoliagePosition.y);
        else if(bird!=ForestBirdAmbience::Cue::None)
            Emit(bird==ForestBirdAmbience::Cue::Play?GameplayEventType::ForestBird:
                 bird==ForestBirdAmbience::Cue::PlayCrickets?GameplayEventType::ForestCrickets:
                 bird==ForestBirdAmbience::Cue::PlayPondFrogs?GameplayEventType::PondFrogs:GameplayEventType::ForestBirdStopped,
                EntityId::Invalid,EntityId::Invalid,playerX_,playerZ_,1.f,0,playerSupport_.worldY);
        const auto local=localAmbience_.Step(snapshot_);
        if(local.cue!=ChapterLocalAmbience::Cue::None)
            Emit(ChapterLocalAmbience::EventType(local.cue),
                EntityId::Invalid,EntityId::Invalid,local.position.x,local.position.z,local.gain,0,local.position.y);
    }
    if(fixedDeltaSeconds>0 && !input.paused)LatchCampaignBoundary();
    snapshot_.eventsEmittedThisTick = events_.Size() - eventsBefore;
}

void GameSimulation::SynchronizePausedInput(const InputSnapshot& input,
                                            const std::uint64_t inputPublicationSequence,
                                            const PausedInputPolicy policy)
{
    forestBird_.Reset();localAmbience_.Reset();
    lastInput_ = input;
    lastInput_.paused = true;
    combatContactTrace_.Clear();
    ClearQueuedDrawAttack();
    combatPresentation_.Reset();
    CancelFlaskUtility();
    healingFlask_.Cancel();
    chapterDialogue_.Pause();
    chapterSkipFloor_=std::max(chapterSkipFloor_,input.commands.dialogueSkip);
    ClearScheduledCombatEdges(false);
    previousOwnerAdvanceSteadyNs_ = 0u;
    inputPublicationSequence_ = std::max(inputPublicationSequence_,
                                         inputPublicationSequence);

    const auto synchronize = [](const std::uint64_t incoming,
                                std::uint64_t& latest,
                                std::uint64_t& consumed) {
        latest = std::max(latest, incoming);
        consumed = std::max(consumed, latest);
    };
    synchronize(input.commands.attack, latestAttackSequence_,
                lastConsumedAttackSequence_);
    synchronize(input.commands.parry, latestParrySequence_,
                lastConsumedParrySequence_);
    synchronize(input.commands.dodge, latestDodgeSequence_,
                lastConsumedDodgeSequence_);
    if (policy == PausedInputPolicy::PreserveWorldCommands)
    {
        pendingTutorialSkipCommands_ = SaturatingAdd(pendingTutorialSkipCommands_,
            SequenceDelta(input.commands.tutorialSkip, latestTutorialSkipSequence_));
        pendingTutorialReplayCommands_ = SaturatingAdd(pendingTutorialReplayCommands_,
            SequenceDelta(input.commands.tutorialReplay, latestTutorialReplaySequence_));
        pendingRouteResetCommands_ += SequenceDelta(input.commands.routeReset, latestRouteResetSequence_);
        pendingRetryCommands_ += SequenceDelta(input.commands.retry, latestRetrySequence_);
        latestRouteResetSequence_ = std::max(latestRouteResetSequence_, input.commands.routeReset);
        latestRetrySequence_ = std::max(latestRetrySequence_, input.commands.retry);
    }
    else
    {
        synchronize(input.commands.routeReset, latestRouteResetSequence_,
                    lastConsumedRouteResetSequence_);
        synchronize(input.commands.retry, latestRetrySequence_,
                    lastConsumedRetrySequence_);
        pendingRouteResetCommands_ = 0u;
        pendingRetryCommands_ = 0u;
        pendingTutorialSkipCommands_ = 0u;
        pendingTutorialReplayCommands_ = 0u;
    }
    latestTutorialSkipSequence_ = std::max(latestTutorialSkipSequence_, input.commands.tutorialSkip);
    latestTutorialReplaySequence_ = std::max(latestTutorialReplaySequence_, input.commands.tutorialReplay);
    synchronize(input.commands.drinkFlask,latestDrinkFlaskSequence_,lastConsumedDrinkFlaskSequence_);
    synchronize(input.commands.rest,latestRestSequence_,lastConsumedRestSequence_);
    pendingDrinkFlaskCommands_=pendingRestCommands_=0;
    synchronize(input.commands.interact, latestInteractSequence_,
                lastConsumedInteractSequence_);
    synchronize(input.commands.toggleHeldLightPose,
                latestToggleHeldLightPoseSequence_,
                lastConsumedToggleHeldLightPoseSequence_);
    synchronize(input.commands.runToggle, latestRunToggleSequence_,
                lastConsumedRunToggleSequence_);
    synchronize(input.commands.clearRunIntent, latestClearRunIntentSequence_,
                lastConsumedClearRunIntentSequence_);
    synchronize(input.commands.crouchToggle,latestCrouchToggleSequence_,lastConsumedCrouchToggleSequence_);
    synchronize(input.commands.clearCrouchIntent,latestClearCrouchIntentSequence_,lastConsumedClearCrouchIntentSequence_);
    ClearCrouchIntent();

    pendingAttackCommands_ = 0u;
    pendingParryCommands_ = 0u;
    pendingDodgeCommands_ = 0u;
    pendingInteractCommands_ = 0u;
    pendingToggleHeldLightPoseCommands_ = 0u;
    pendingRunToggleCommands_ = 0u;
    pendingClearRunIntentCommands_ = 0u;
    pendingDodgeForward_ = 0.0f;
    pendingDodgeStrafe_ = 0.0f;
    dodgeRemainingSeconds_ = 0.0f;
    CancelCombatTransients();
    ClearRunIntent();
    walkVisualAmount_ = 0.0f;
    ResetPlayerFootsteps();
    for (PlayerFootstepCadence& cadence : enemyFootsteps_)
        cadence.Reset();
    fixedStepRunner_.ResetAccumulator();
    lanternPendulumResetPending_ = true;
    events_.Clear();

    RefreshSnapshot(lastInput_);
    snapshot_.simulationTicksThisFrame = 0u;
    snapshot_.fixedStepAccumulatorSeconds = fixedStepRunner_.AccumulatorSeconds();
    snapshot_.catchUpOverrunCount = fixedStepRunner_.OverrunCount();
    snapshot_.eventsEmittedThisTick = 0u;
    snapshot_.eventsEmittedThisFrame = 0u;
    ResolveHeldItems();
    // Focus/capture synchronization can be followed by an unpaused zero-tick
    // frame. Publish the same physical hip/hand authority as the next tick.
    lanternPendulum_.Reset(RescueLanternHinge(),
        heldItemFixedStepState_.kinematics.rewardLanternPresentationYawRadians);
    ResolvePlayerAnimation(0.0f);
    ResolveFireEmitters(0.0f);
    RefreshSnapshot(lastInput_);
}

void GameSimulation::SetPresentationAspect(const float logicalViewAspect)
{
    const float aspect = std::isfinite(logicalViewAspect) && logicalViewAspect > 0.0f
        ? std::clamp(logicalViewAspect, 0.25f, 4.0f)
        : 1.0f;
    if (aspect == presentationAspect_)
    {
        return;
    }

    presentationAspect_ = aspect;
    presentationPoseDirty_ = true;
    // Viewport changes affect only presentation kinematics. Re-resolve the
    // shared hand/item/animation pose immediately so zero-tick, paused, and
    // imported-checkpoint frames publish a coherent pose without advancing
    // simulation time or any gameplay authority.
    ResolveHeldItems();
    lanternPendulum_.RebindHinge(RescueLanternHinge(),
        heldItemFixedStepState_.kinematics.rewardLanternPresentationYawRadians);
    ResolvePlayerAnimation(0.0f);
    ResolveFireEmitters(0.0f);
    RefreshSnapshot(lastInput_);
}

void GameSimulation::ResetPlayerSupport()
{
    playerSupport_ = {};
    posture_={};ClearCrouchIntent();
}
void GameSimulation::ResolvePlayerSupport()
{
    if (config_.developmentRescueJourney && rescueTraversal_.IsActive()) return;
    if (UsesRescueExterior()) {
        if(config_.authoredChapterTerrain) {
            if(chapterTerrain_ && chapterTerrainGeneration_==worldRoute_.generation) {
                playerSupport_=CurrentCombatRules() && chapterTerrain_->StepTriangleCount()?
                    horde::gameplay::traversal::ChapterExteriorStepSupport(*chapterTerrain_,playerX_,playerZ_,kPlayerCollisionRadius,posture_.Height()):
                    horde::gameplay::traversal::ChapterExteriorSupport(chapterTerrain_.get(),playerX_,playerZ_);
            }
            return; // retain the last safe support while reconstruction is pending
        }
        playerSupport_ = horde::gameplay::traversal::RescueExteriorSupport(playerX_,playerZ_); return;
    }
    if (config_.developmentWorldRoute)
    {
        const auto support=ResolveWorldRouteSupport(playerX_,playerZ_);
        const auto projection=ProjectWorldRoute(playerX_,playerZ_);
        const auto zone=projection.valid?ZoneForRouteSegment(projection.segment):WorldZoneId::TombExterior;
        playerSupport_ = worldRoute_.readiness[static_cast<std::size_t>(zone)] == ZoneReadiness::Ready ? support : worldRoute_.safeSupport;
        // Reconstruction retains only the last admitted support. Movement is
        // blocked until the renderer completes the new resource generation.
        return;
    }
    playerSupport_ = ResolveDevelopmentPlayerSupport(playerX_, playerZ_,
        config_.developmentSupportFixture, supportGeneration_, supportGeneration_);
}
void GameSimulation::ResolveMovementCollision(float previousX, float previousZ, bool detectHeadClearance)
{
    if (UsesRescueExterior()) {
        auto support=config_.authoredChapterTerrain?
            horde::gameplay::traversal::ChapterExteriorSupport(chapterTerrain_.get(),playerX_,playerZ_):
            horde::gameplay::traversal::RescueExteriorSupport(playerX_,playerZ_);
        const auto p=ProjectWorldRoute(playerX_,playerZ_);
        const auto zone=support.id==static_cast<PlayerSupportId>(130)?WorldZoneId::TombExterior:
            (p.valid&&p.distance<=kWorldRouteHalfWidth?ZoneForRouteSegment(p.segment):WorldZoneId::TombExterior);
        const bool ready=worldRoute_.readiness[static_cast<std::size_t>(zone)]==ZoneReadiness::Ready;
        const bool stepMotor=CurrentCombatRules() && config_.authoredChapterTerrain && chapterTerrain_ &&
           chapterTerrainGeneration_==worldRoute_.generation &&
           !horde::gameplay::traversal::OnRescueLanding(previousX,previousZ) &&
           !horde::gameplay::traversal::OnRescueLanding(playerX_,playerZ_);
        bool clear=!stepMotor && (config_.authoredChapterTerrain ?
            (chapterTerrain_ && chapterTerrainGeneration_==worldRoute_.generation && horde::gameplay::traversal::ChapterExteriorMovementClear(
                *chapterTerrain_,previousX,previousZ,playerX_,playerZ_,playerSupport_.worldY,kPlayerCollisionRadius)) :
            (horde::gameplay::traversal::RescueExteriorMovementClear(
            previousX,previousZ,playerX_,playerZ_,playerSupport_.worldY,kPlayerCollisionRadius) &&
            WorldRouteBlockoutMovementClear(previousX,previousZ,playerX_,playerZ_,playerSupport_.worldY,kPlayerCollisionRadius,true) &&
            (support.id==static_cast<PlayerSupportId>(130) ||
             WorldRouteTerrainMovementClear(previousX,previousZ,playerX_,playerZ_,playerSupport_.worldY,kPlayerCollisionRadius))));
        // Only explicitly admitted step geometry opts into the bounded motor.
        // Frozen historical captures and the authored rope landing retain their
        // existing contracts. No runtime root asset is implicitly promoted.
        if(stepMotor) {
            const auto movement=horde::gameplay::traversal::ResolveChapterStepMovement(
                *chapterTerrain_,previousX,previousZ,playerX_,playerZ_,playerSupport_.worldY,kPlayerCollisionRadius,posture_.Height());
            clear=movement.accepted;support=movement.support;
        }
        const auto hingedContactClear=[&](float destinationY,float height) {
            const float bottom=std::min(playerSupport_.worldY,destinationY)+.001f;
            const float top=std::max(playerSupport_.worldY,destinationY)+height;
            return ArchiveContactClear(previousX,previousZ,playerX_,playerZ_,bottom,top,kPlayerCollisionRadius) &&
                   TavernDoorContactClear(previousX,previousZ,playerX_,playerZ_,bottom,top,kPlayerCollisionRadius);
        };
        clear=clear && hingedContactClear(support.worldY,posture_.Height());
        if(CurrentCombatRules())clear=clear && AuthoredBodySweepClear(previousX,previousZ,playerX_,playerZ_,
            std::max(playerSupport_.worldY,support.worldY),posture_.Height(),kPlayerCollisionRadius);
        // Reuse ordinary collision admission. Only a failed standing sweep (or
        // an already lowered body) needs the additional height comparison. A
        // wall, unloaded zone or missing support cannot request a crouch.
        if(detectHeadClearance && stepMotor && ready && (!clear || posture_.Active())) {
            const auto admitsHeight=[&](float height) {
                const auto candidate=horde::gameplay::traversal::ResolveChapterStepMovement(
                    *chapterTerrain_,previousX,previousZ,playerX_,playerZ_,playerSupport_.worldY,kPlayerCollisionRadius,height);
                return candidate.accepted && hingedContactClear(candidate.support.worldY,height) &&
                    AuthoredBodySweepClear(previousX,previousZ,playerX_,playerZ_,
                    std::max(playerSupport_.worldY,candidate.support.worldY),height,kPlayerCollisionRadius);
            };
            const bool standingClear=!posture_.Active()?clear:admitsHeight(kStandingBodyHeight);
            if(!standingClear && admitsHeight(kCrouchingBodyHeight))automaticCrouchRequested_=true;
        }
        if(!support.grounded||!ready||!clear||std::abs(support.worldY-playerSupport_.worldY)>kWorldRouteMaximumStep) {
            playerX_=previousX;playerZ_=previousZ;worldRoute_.blocked=true;++worldRoute_.rollbackCount;
        } else {
            worldRoute_.safeX=playerX_;worldRoute_.safeZ=playerZ_;worldRoute_.safeSupport=support;worldRoute_.current=zone;worldRoute_.blocked=false;
        }
        return;
    }
    if (!config_.developmentWorldRoute)
    {
        ResolveCorridorPlayerCollision(previousX,previousZ,playerX_,playerZ_);
        if (config_.developmentRescueJourney &&
            !horde::scene::TombDressingMovementClear(previousX, previousZ, playerX_, playerZ_)) {
            playerX_ = previousX; playerZ_ = previousZ;
        }
        if(CurrentCombatRules()) {
            const auto admitsHeight=[&](float height) {return AuthoredBodySweepClear(previousX,previousZ,playerX_,playerZ_,
                playerSupport_.worldY,height,kPlayerCollisionRadius);};
            const bool clear=admitsHeight(posture_.Height());
            if(detectHeadClearance && (!clear || posture_.Active()) &&
               !admitsHeight(kStandingBodyHeight) && admitsHeight(kCrouchingBodyHeight))automaticCrouchRequested_=true;
            if(!clear){playerX_=previousX;playerZ_=previousZ;}
        }
        return;
    }
    auto projection=ProjectWorldRoute(playerX_,playerZ_);
    const auto support=ResolveWorldRouteSupport(playerX_,playerZ_);
    const auto zone=projection.valid?ZoneForRouteSegment(projection.segment):WorldZoneId::TombExterior;
    const bool valid=projection.valid && support.grounded &&
        WorldRouteTerrainMovementClear(previousX,previousZ,playerX_,playerZ_,playerSupport_.worldY,kPlayerCollisionRadius) &&
        WorldRouteBlockoutMovementClear(previousX,previousZ,playerX_,playerZ_,playerSupport_.worldY,kPlayerCollisionRadius) &&
        worldRoute_.readiness[static_cast<std::size_t>(zone)]==ZoneReadiness::Ready &&
        std::abs(support.worldY-playerSupport_.worldY)<=kWorldRouteMaximumStep;
    worldRoute_.blocked=!valid;
    if(!valid)
    {
        playerX_=worldRoute_.safeX; playerZ_=worldRoute_.safeZ;
        ++worldRoute_.rollbackCount;
    }
    else
    {
        worldRoute_.current=zone;
        worldRoute_.safeX=playerX_; worldRoute_.safeZ=playerZ_; worldRoute_.safeSupport=support;
    }
}
void GameSimulation::SetDevelopmentWorldRoute(bool enabled, bool stagedPreparation)
{
    CancelCampaignRestore();
    config_.developmentWorldRoute=enabled;
    stagedWorldPreparation_=stagedPreparation;
    worldRoute_.Invalidate();
    if(enabled) { playerX_=worldRoute_.safeX; playerZ_=worldRoute_.safeZ; playerYawRadians_=3.14159265359f; }
    else { playerX_=config_.playerStartX; playerZ_=config_.playerStartZ; playerYawRadians_=config_.playerStartYawRadians; }
    ResetPlayerSupport(); ClearEvents(); ResolveHeldItems(); ResolvePlayerAnimation(0);
    ResolveFireEmitters(0); RefreshSnapshot(lastInput_);
}
bool GameSimulation::PublishWorldZoneReadiness(WorldZoneToken token, ZoneReadiness readiness)
{
    if(config_.authoredChapterTerrain && token.zone!=WorldZoneId::Dungeon && readiness==ZoneReadiness::Ready &&
       (!chapterTerrain_ || chapterTerrainGeneration_!=worldRoute_.generation)) return false;
    if((!config_.developmentWorldRoute && !config_.developmentRescueJourney) || !worldRoute_.Publish(token,readiness)) return false;
    RefreshSnapshot(lastInput_); return true;
}
bool GameSimulation::HoldStaticDetailLease(const StaticDetailLease& lease)
{
    if(!lease.Valid() || lease.worldGeneration!=worldRoute_.generation ||
       staticDetailLease_.resourceGeneration || !lease.Contains(playerX_,playerZ_) ||
       !config_.developmentRescueJourney || UsesRescueExterior())return false;
    staticDetailLease_=lease;
    // Explicit resource retirement may regress readiness; asynchronous Ready
    // callbacks themselves still cannot regress/resurrect WorldRouteState.
    for(std::size_t i=1;i<worldRoute_.readiness.size();++i)
        worldRoute_.readiness[i]=ZoneReadiness::Preparing;
    RefreshSnapshot(lastInput_);return true;
}
bool GameSimulation::ReleaseStaticDetailLease(std::uint64_t generation)
{
    if(!generation || generation!=staticDetailLease_.resourceGeneration)return false;
    staticDetailLease_={};
    // Deferred world actions execute on the next simulation turn, never from
    // inside the renderer's successful current-frame cutover callback.
    RefreshSnapshot(lastInput_);return true;
}
bool GameSimulation::PublishChapterTerrain(WorldZoneToken token, std::shared_ptr<const TriangleSupportSurface> terrain)
{
    if(!config_.developmentRescueJourney || !config_.authoredChapterTerrain || !terrain ||
       !terrain->TriangleCount() || token.zone==WorldZoneId::Dungeon ||
       (chapterTerrain_ && chapterTerrainGeneration_==worldRoute_.generation && chapterTerrain_!=terrain) ||
       !worldRoute_.Publish(token,ZoneReadiness::Ready)) return false;
    const bool bindingChanged=chapterTerrain_!=terrain || chapterTerrainGeneration_!=token.generation;
    chapterTerrain_=std::move(terrain);
    chapterTerrainGeneration_=token.generation;
    if(bindingChanged) {
        // Recovery can solve the paused carry against the temporary no-terrain
        // fallback. Publish a coherent pose as soon as its actual geometry is
        // admitted, without a gameplay/physics tick or another input barrier.
        // Other zones and repeated renderer readiness polls reuse this binding.
        ResolveHeldItems();
        lanternPendulum_.RebindHinge(RescueLanternHinge(),
            heldItemFixedStepState_.kinematics.rewardLanternPresentationYawRadians);
        ResolvePlayerAnimation(0.0f);
        ResolveFireEmitters(0.0f);
    }
    RefreshSnapshot(lastInput_);return true;
}
void GameSimulation::InvalidateWorldZoneReadiness()
{
    CancelCampaignRestore();
    if(config_.developmentRescueJourney) { RecoverRescueJourney(); return; }
    if(!config_.developmentWorldRoute) return;
    worldRoute_.Invalidate(true); playerX_=worldRoute_.safeX; playerZ_=worldRoute_.safeZ;
    playerSupport_=worldRoute_.safeSupport; ClearRunIntent(); ClearEvents(); ResolveHeldItems(); ResolvePlayerAnimation(0);
    ResolveFireEmitters(0); RefreshSnapshot(lastInput_);
}
void GameSimulation::SetDevelopmentSupportFixture(bool enabled, std::uint64_t generation)
{
    if (generation != 0u && generation < supportGeneration_) return;
    CancelCampaignRestore();
    config_.developmentSupportFixture = enabled && generation != 0u;
    supportGeneration_ = std::max(supportGeneration_, generation);
    ResetPlayerSupport();
    ResolveHeldItems();
    lanternPendulum_.Reset(heldItemFixedStepState_.worldFromLeftHand,
        heldItemFixedStepState_.kinematics.rewardLanternPresentationYawRadians);
    lanternPendulumResetPending_ = true;
    ResolvePlayerAnimation(0.0f);
    ResolveFireEmitters(0.0f);
    RefreshSnapshot(lastInput_);
}

void GameSimulation::ResetRoute()
{
    enemyHitParticles_.Clear();
    stockIdle_ = {};
    if(config_.bellwetherCombinedResidents)bellwetherResidentMask_=traversal::kTownResidentMask;
    forestBird_.Reset();localAmbience_.Reset();
    ClearCampaignBoundary();
    CancelCampaignRestore();
    if(staticDetailLease_.resourceGeneration) {
        staticDetailLease_.restoreRequested=true;deferredStaticDetailReset_=true;RefreshSnapshot(lastInput_);return;
    }
    skeletonRevivalWorkshopBypass_ = false; revivedIdlePhaseZero_ = false;
    skeletonRevival_.Reset(config_.skeletonRevival1_7 && config_.combatFoundation1_7 && config_.waterfallSkeletonEncounter);
    if(config_.healingFlask1_7){healingFlask_.ResetNewGame();flaskCompletionTick_=0;flaskInterruptedUntilTick_=0;}
    DiscardFlaskRequests();
    campaignInputPublicationFloor_.reset();
    chapterTerrain_.reset();
    chapterDialogue_.Reset();dialogueDucking_.Reset();chapterCompanion_.Reset();tavernKeeper_={};recordKeeper_.reset();artificer_.reset();recordKeeperAttention_={};artificerAttention_={};salvagerAttention_={};relicDealerAttention_={};waysideArchive_={};tavernDoor_={};chapterFirstExterior_=false;kitCompassOwned_=false;kitCompassHandoffNoticeSeconds_=0.f;chapterVisibleRaise_=0;openLocalReading_=bellwether::LocalReading::None;
    for(auto& attention:headNeckAttention_)attention.Reset();
    privyRagState_=bellwether::PrivyRagState::Available;
    treasurePurse_={};
    millPreparation_={};
    millWaterwheelAngleRadians_=0.f;
    millLeakTestPhase_={};
    millLeakTestSeconds_=0.f;
    millDriveTurnSeconds_.reset();
    salvager_.reset();
    relicDealer_.reset();
    shorePracticeStage_={};
    shorePracticeBreathTicksRemaining_=0;
    salvagerShorePracticeCompleted_=false;
    if(config_.developmentRescueJourney) { rescueSavedSwordValid_=false;rescueTraversal_.Reset();rescueOpeningSeconds_=0;worldRoute_.Invalidate(); }
    legacyCombatCheckpoint_ = false;
    combatTeaching_.Reset(config_.combatFoundation1_7 && lastInput_.tutorialEnabled);
    if (!ApplyCheckpoint(0, false))
    {
        return;
    }

    if(config_.developmentWorldRoute) {
        playerX_=worldRoute_.safeX;playerZ_=worldRoute_.safeZ;
        playerYawRadians_=3.14159265359f;
    } else {
        playerX_ = FiniteOr(config_.playerStartX, kPlayerSpawn.x);
        playerZ_ = FiniteOr(config_.playerStartZ, kPlayerSpawn.z);
        if (!IsShowcasePlayerPositionWalkable(playerX_, playerZ_))
        {
            playerX_ = kPlayerSpawn.x;
            playerZ_ = kPlayerSpawn.z;
        }
        playerYawRadians_ = FiniteOr(config_.playerStartYawRadians, 0.0f);
    }
    playerPitchRadians_ = std::clamp(FiniteOr(config_.playerStartPitchRadians, 0.0f),
                                     kMinimumPitch,
                                     kMaximumPitch);
    swordCombat_.Reset(kSkeletonEnemyCapacity,
        config_.waterfallSkeletonEncounter
            ? kWaterfallSkeletonPairCenter
            : RoutePosition{0.0f, -4.65f},
        config_.waterfallSkeletonEncounter
            ? &kWaterfallSkeletonGuardSpawns
            : nullptr, CurrentCombatRules() ? 2 : 1);
    waterfallWarningEmitted_ = false;
    ResetSwordEquipment();
    combatPresentation_.Reset();
    skeletonIdlePhasesEnabled_ = true;
    combatSnapshot_ = swordCombat_.Update(0.0f,
                                           playerX_,
                                           playerZ_,
                                           playerYawRadians_,
                                           config_.waterfallSkeletonEncounter,
                                           config_.waterfallSkeletonEncounter &&
                                               IsWaterfallSkeletonArena(playerX_, playerZ_),
                                           config_.waterfallSkeletonEncounter);
    playerAnimationState_.Reset();
    ResolveHeldItems();
    lanternPendulum_.Reset(
        heldItemFixedStepState_.worldFromLeftHand,
        heldItemFixedStepState_.kinematics.rewardLanternPresentationYawRadians);
    lanternPendulumResetPending_ = true;
    ResolvePlayerAnimation(0.0f);
    for (std::size_t index = 0u; index < kUndergroundFireEmitterCount; ++index)
        effects::ResetFireEmitter(fireEmitters_[index]);
    for (auto& emitter : bellwetherFireEmitters_)
        effects::ResetFireEmitter(emitter);
    ResolveFireEmitters(0.0f);
    RefreshSnapshot(lastInput_);
}

void GameSimulation::RetryEncounter()
{
    CancelCampaignRestore();
    if(staticDetailLease_.resourceGeneration) {
        staticDetailLease_.restoreRequested=true;deferredStaticDetailRetry_=true;RefreshSnapshot(lastInput_);return;
    }
    if(config_.developmentRescueJourney && rescueTraversal_.Snapshot().claimCount) {
        if(config_.healingFlask1_7) {
            // A logical boundary is not proof of a committed save. The shared
            // campaign owner consumes this request and uses its confirmed record.
            DiscardFlaskRequests();
            if(campaignRetryRequestGeneration_!=UINT64_MAX)++campaignRetryRequestGeneration_;
            RefreshSnapshot(lastInput_);return;
        }
        RecoverRescueJourney();return;
    }
    if(config_.healingFlask1_7){
        auto resources=healingFlask_.Snapshot().resources;resources.charges=resources.Capacity();
        (void)healingFlask_.Restore(resources);
    }
    const bool retainFinalOpening = config_.skeletonRevival1_7 && !skeletonRevivalWorkshopBypass_ &&
        (skeletonRevival_.Snapshot().phase == SkeletonRevivalPhase::Complete ||
         (legacyCombatCheckpoint_ && retryCheckpoint_ == 9)); // Explicit authored past-opening fixture.
    const auto lesson = combatTeaching_.Snapshot();
    std::array<SkeletonSpawnPose, kSkeletonCombatantCapacity> settledGuards{};
    for (std::size_t i = 0; i < settledGuards.size(); ++i) {
        const auto& actor = combatSnapshot_.combatants[i];
        settledGuards[i] = {{actor.x, actor.z}, actor.facingRadians, 0};
    }
    legacyCombatCheckpoint_ = false;
    if (!ApplyCheckpoint(retryCheckpoint_, true)) return;
    revivedIdlePhaseZero_ = false; // Retry is an explicit whole-scene restart, not an Idle join.
    if (config_.skeletonRevival1_7 && !skeletonRevivalWorkshopBypass_) {
        if (retainFinalOpening) {
            swordCombat_.RestoreCampaignDefeated(settledGuards);
            combatSnapshot_ = swordCombat_.Snapshot();
            skeletonRevival_.RestoreCompleted();
            enemyDirector_.MarkDead(EnemyKind::Skeleton);
        } else {
            const bool skipped = lesson.stage == TutorialStage::Skipped ||
                (!lastInput_.tutorialEnabled && !lesson.exitPending && !lesson.safePractice);
            skeletonRevival_.Retry(lesson.stage == TutorialStage::Complete, skipped);
            (void)skeletonRevival_.AcknowledgeLivePair(skeletonRevival_.Snapshot().generation,
                combatSnapshot_.aliveCount == kSkeletonEnemyCapacity, combatSnapshot_.encounterComplete);
            if (config_.naturalPracticeRevival1_7 && skeletonRevival_.Snapshot().phase == SkeletonRevivalPhase::Live)
                combatTeaching_.CompleteNaturalPractice();
        }
        RefreshSnapshot(lastInput_);
    }
}

bool GameSimulation::ApplyShowcaseCheckpoint(std::int32_t checkpointId, bool countAsRetry)
{
    if(staticDetailLease_.resourceGeneration) { staticDetailLease_.restoreRequested=true;return false; }
    // Frozen evidence imports retain their historical contact/durability/cast rules.
    if (FindShowcaseCheckpoint(checkpointId) == nullptr) return false;
    legacyCombatCheckpoint_ = true;
    return ApplyCheckpoint(checkpointId, countAsRetry);
}

void GameSimulation::BeginCombatPractice(EnemyKind encounter)
{
    legacyCombatCheckpoint_ = false;
    skeletonRevivalWorkshopBypass_ = encounter == EnemyKind::Lich;
    revivedIdlePhaseZero_ = false;
    skeletonRevival_.Reset(config_.skeletonRevival1_7 && config_.combatFoundation1_7 &&
        config_.waterfallSkeletonEncounter && !skeletonRevivalWorkshopBypass_);
    combatTeaching_.Reset(config_.combatFoundation1_7 && lastInput_.tutorialEnabled);
    if (encounter == EnemyKind::Lich)
        combatTeaching_.ResetForKeeperPractice(config_.combatFoundation1_7 && lastInput_.tutorialEnabled);
    ApplyCheckpoint(encounter == EnemyKind::Lich ? 9 : 12,
                    encounter == EnemyKind::Lich);
    RefreshSnapshot(lastInput_);
}

bool GameSimulation::BeginMotionEvidenceEquipmentSeed()
{
    if (motionEvidenceEquipmentSeedActive_ ||
        config_.playerMountProfile != horde::gameplay::items::PlayerMountProfile::AnatomicalBody)
        return false;

    motionEvidencePreviousSwordStartsStowed_ = config_.swordStartsStowed;
    motionEvidencePreviousWaterfallSkeletonEncounter_ = config_.waterfallSkeletonEncounter;
    config_.swordStartsStowed = true;
    config_.waterfallSkeletonEncounter = true;
    if (!ApplyShowcaseCheckpoint(2, false))
    {
        config_.swordStartsStowed = motionEvidencePreviousSwordStartsStowed_;
        config_.waterfallSkeletonEncounter = motionEvidencePreviousWaterfallSkeletonEncounter_;
        return false;
    }
    motionEvidenceEquipmentSeedActive_ = true;
    return true;
}

void GameSimulation::EndMotionEvidenceEquipmentSeed()
{
    if (!motionEvidenceEquipmentSeedActive_) return;
    config_.swordStartsStowed = motionEvidencePreviousSwordStartsStowed_;
    config_.waterfallSkeletonEncounter = motionEvidencePreviousWaterfallSkeletonEncounter_;
    motionEvidenceEquipmentSeedActive_ = false;
    // Reset through the shared route path so temporary equipment and guards do
    // not leak into ordinary play. The route reset preserves monotonic floors.
    ResetRoute();
    ClearEvents();
}

void GameSimulation::ImportRewardCheckpoint(
    const horde::gameplay::interactions::ChestRewardSnapshot& chestReward,
    const horde::gameplay::interactions::InteractionState& interaction,
    const horde::gameplay::interactions::FinaleSequenceSnapshot& finale,
    const horde::gameplay::interactions::LanternPendulumSnapshot* pendulum)
{
    ImportRewardCheckpointState(chestReward, interaction, finale, pendulum,
                                RewardCheckpointPlacement::SafeRecovery);
}

void GameSimulation::ImportRewardCheckpointState(
    const horde::gameplay::interactions::ChestRewardSnapshot& chestReward,
    const horde::gameplay::interactions::InteractionState& interaction,
    const horde::gameplay::interactions::FinaleSequenceSnapshot& finale,
    const horde::gameplay::interactions::LanternPendulumSnapshot* pendulum,
    RewardCheckpointPlacement placement)
{
    CancelCampaignRestore();
    const bool authoredCapture = placement == RewardCheckpointPlacement::AuthoredCapture;
    const float authoredX = playerX_, authoredZ = playerZ_;
    const auto authoredSupport = playerSupport_;
    events_.Clear();
    chapterDialogue_.Reset(true);dialogueDucking_.Reset();chapterVisibleRaise_=0;openLocalReading_=bellwether::LocalReading::None;
    combatPresentation_.Reset();
    dodgeRemainingSeconds_ = 0.0f;
    CancelCombatTransients();
    combatContactTrace_.Clear();
    const bool wasRaised = playerSupport_.worldY != kRouteFloorWorldY;
    if(config_.developmentWorldRoute) { worldRoute_.Invalidate(); playerX_=worldRoute_.safeX; playerZ_=worldRoute_.safeZ; }
    ResetPlayerSupport();
    chestRewardSequence_.Import(chestReward);
    interactionState_ = interaction;
    if(config_.developmentRescueJourney) {
        RestoreRescueEquipment();rescueTraversal_.Reset();worldRoute_.Invalidate();worldRoute_.current=WorldZoneId::Dungeon;
        rescueOpeningSeconds_=0;
        if(chestReward.phase==interactions::ChestRewardPhase::LanternClaimed) {
            rescueTraversal_.NotifyLanternClaimed();rescueTraversal_.DeployOwned();rescueOpeningSeconds_=1;
            playerX_=traversal::kLowerLanding.x;playerZ_=traversal::kLowerLanding.z;
        }
        ResetPlayerSupport();
    }
    finaleSequence_.Import(finale);
    pendingInteractCommands_ = 0u;
    pendingToggleHeldLightPoseCommands_ = 0u;
    ClearQueuedDrawAttack();
    finaleCompletionEmitted_ =
        finaleSequence_.Snapshot().endingPhase ==
        horde::gameplay::interactions::FinaleEndingPhase::Complete;
    if (authoredCapture)
    {
        // Restore before resolving either the hand or the imported pendulum.
        // Restoring only the camera afterwards leaves equipment at a stale hinge.
        playerX_ = authoredX;
        playerZ_ = authoredZ;
        playerSupport_ = authoredSupport;
    }
    ResolveHeldItems();
    lanternPendulum_.Reset(
        heldItemFixedStepState_.worldFromLeftHand,
        heldItemFixedStepState_.kinematics.rewardLanternPresentationYawRadians);
    if (pendulum != nullptr && (authoredCapture || !wasRaised))
    {
        lanternPendulum_.Import(*pendulum);
        lanternPendulumResetPending_ = false;
    }
    else
    {
        lanternPendulumResetPending_ = true;
    }
    ResolvePlayerAnimation(0.0f);
    ResolveFireEmitters(0.0f);
    RefreshSnapshot(lastInput_);
}

void GameSimulation::ResetTiming()
{
    DiscardFlaskRequests();
    ClearScheduledCombatEdges(true);
    previousOwnerAdvanceSteadyNs_ = 0u;
    pendingAttackCommands_ = 0u;
    pendingParryCommands_ = 0u;
    pendingDodgeCommands_ = 0u;
    ClearQueuedDrawAttack();
    fixedStepRunner_.ResetAccumulator();
}

void GameSimulation::ClearEvents()
{
    events_.Clear();
    RefreshSnapshot(lastInput_);
    snapshot_.eventsEmittedThisTick = 0u;
    snapshot_.eventsEmittedThisFrame = 0u;
}

EntityId GameSimulation::EntityForEnemy(EnemyKind kind)
{
    switch (kind)
    {
    case EnemyKind::Skeleton: return EntityId::SkeletonA;
    case EnemyKind::Lich: return EntityId::Lich;
    default: return EntityId::Invalid;
    }
}

void GameSimulation::IngestCommands(const InputSnapshot& input, const bool ingestCombatEdges)
{
    if (ingestCombatEdges)
    {
        pendingAttackCommands_ = SaturatingAdd(
            pendingAttackCommands_, SequenceDelta(input.commands.attack, latestAttackSequence_));
        pendingParryCommands_ = SaturatingAdd(
            pendingParryCommands_, SequenceDelta(input.commands.parry, latestParrySequence_));
    }
    const std::uint64_t dodgeDelta = SequenceDelta(input.commands.dodge, latestDodgeSequence_);
    if (ingestCombatEdges && dodgeDelta > 0u)
    {
        pendingDodgeCommands_ = SaturatingAdd(pendingDodgeCommands_, dodgeDelta);
        // Capture the coherent left-stick publication associated with the
        // button edge; releasing the stick before the next fixed tick cannot
        // change the requested dodge direction.
        pendingDodgeForward_ = std::clamp(FiniteOr(input.moveForward, 0.0f), -1.0f, 1.0f);
        pendingDodgeStrafe_ = std::clamp(FiniteOr(input.moveStrafe, 0.0f), -1.0f, 1.0f);
    }
    pendingRouteResetCommands_ = SaturatingAdd(pendingRouteResetCommands_, SequenceDelta(input.commands.routeReset, latestRouteResetSequence_));
    pendingRetryCommands_ = SaturatingAdd(pendingRetryCommands_, SequenceDelta(input.commands.retry, latestRetrySequence_));
    pendingDrinkFlaskCommands_=SaturatingAdd(pendingDrinkFlaskCommands_,SequenceDelta(input.commands.drinkFlask,latestDrinkFlaskSequence_));
    pendingRestCommands_=SaturatingAdd(pendingRestCommands_,SequenceDelta(input.commands.rest,latestRestSequence_));
    pendingInteractCommands_ = SaturatingAdd(pendingInteractCommands_, SequenceDelta(input.commands.interact, latestInteractSequence_));
    pendingToggleHeldLightPoseCommands_ = SaturatingAdd(pendingToggleHeldLightPoseCommands_, SequenceDelta(
        input.commands.toggleHeldLightPose, latestToggleHeldLightPoseSequence_));
    pendingRunToggleCommands_ = SaturatingAdd(pendingRunToggleCommands_,
        SequenceDelta(input.commands.runToggle, latestRunToggleSequence_));
    pendingClearRunIntentCommands_ = SaturatingAdd(pendingClearRunIntentCommands_,
        SequenceDelta(input.commands.clearRunIntent, latestClearRunIntentSequence_));
    pendingCrouchToggleCommands_=SaturatingAdd(pendingCrouchToggleCommands_,SequenceDelta(input.commands.crouchToggle,latestCrouchToggleSequence_));
    pendingClearCrouchIntentCommands_=SaturatingAdd(pendingClearCrouchIntentCommands_,SequenceDelta(input.commands.clearCrouchIntent,latestClearCrouchIntentSequence_));
    pendingTutorialSkipCommands_ = SaturatingAdd(pendingTutorialSkipCommands_,
        SequenceDelta(input.commands.tutorialSkip, latestTutorialSkipSequence_));
    pendingTutorialReplayCommands_ = SaturatingAdd(pendingTutorialReplayCommands_,
        SequenceDelta(input.commands.tutorialReplay, latestTutorialReplaySequence_));
    latestTutorialSkipSequence_ = std::max(latestTutorialSkipSequence_, input.commands.tutorialSkip);
    latestTutorialReplaySequence_ = std::max(latestTutorialReplaySequence_, input.commands.tutorialReplay);
    latestAttackSequence_ = std::max(latestAttackSequence_, input.commands.attack);
    latestParrySequence_ = std::max(latestParrySequence_, input.commands.parry);
    latestDodgeSequence_ = std::max(latestDodgeSequence_, input.commands.dodge);
    latestRouteResetSequence_ = std::max(latestRouteResetSequence_, input.commands.routeReset);
    latestRetrySequence_ = std::max(latestRetrySequence_, input.commands.retry);
    latestDrinkFlaskSequence_=std::max(latestDrinkFlaskSequence_,input.commands.drinkFlask);
    latestRestSequence_=std::max(latestRestSequence_,input.commands.rest);
    latestInteractSequence_ = std::max(latestInteractSequence_, input.commands.interact);
    latestToggleHeldLightPoseSequence_ = std::max(
        latestToggleHeldLightPoseSequence_, input.commands.toggleHeldLightPose);
    latestRunToggleSequence_ = std::max(latestRunToggleSequence_,
                                        input.commands.runToggle);
    latestClearRunIntentSequence_ = std::max(latestClearRunIntentSequence_,
        input.commands.clearRunIntent);
    latestCrouchToggleSequence_=std::max(latestCrouchToggleSequence_,input.commands.crouchToggle);
    latestClearCrouchIntentSequence_=std::max(latestClearCrouchIntentSequence_,input.commands.clearCrouchIntent);
}

void GameSimulation::AddCombatTimingTrace(
    const CombatInputEdge& edge,
    const std::uint64_t publicationSequence,
    const std::uint64_t targetTick,
    const CombatInputTimingDisposition disposition)
{
    CombatInputTimingSnapshot& timing = snapshot_.combatInputTiming;
    const std::uint32_t index = timing.nextTraceIndex;
    if (timing.traceCount == kCombatInputTimingTraceCapacity)
    {
        timing.traceOverwriteCount = SaturatingAdd(timing.traceOverwriteCount, 1u);
    }
    else
    {
        ++timing.traceCount;
    }
    timing.traces[index] = {
        edge.kind, disposition, CombatInputTimingStatus::Scheduled,
        edge.commandSequence, 1u, 0u, edge.steadyTimeNanoseconds,
        publicationSequence, targetTick, 0u, 0u, 0u};
    timing.nextTraceIndex =
        (index + 1u) % static_cast<std::uint32_t>(kCombatInputTimingTraceCapacity);
}

void GameSimulation::ScheduleTimestampedCombatEdges(
    const InputSnapshot& input,
    const double frameDeltaSeconds,
    const std::uint64_t ownerAdvanceSteadyNs,
    const std::uint64_t publicationSequence)
{
    snapshot_.combatInputTiming.inputHistoryOverwriteCount = input.combatEdgeHistory.overwriteCount;
    const std::array<CombatInputEdgeKind, 3u> kinds{{
        CombatInputEdgeKind::Attack,
        CombatInputEdgeKind::Parry,
        CombatInputEdgeKind::Dodge}};
    std::array<std::uint64_t, 3u> latest{{
        latestAttackSequence_, latestParrySequence_, latestDodgeSequence_}};
    std::array<std::uint64_t, 3u> deltas{};
    std::array<std::array<CombatInputEdge, kCombatInputEdgeHistoryCapacity>, 3u> found{};
    std::array<std::uint32_t, 3u> foundCount{};
    std::array<bool, 3u> covered{};
    for (std::size_t kindIndex = 0u; kindIndex < kinds.size(); ++kindIndex)
    {
        deltas[kindIndex] = SequenceDelta(SequenceFor(input.commands, kinds[kindIndex]),
                                          latest[kindIndex]);
        covered[kindIndex] = deltas[kindIndex] == 0u;
    }

    const CombatInputEdgeHistory& history = input.combatEdgeHistory;
    const std::uint32_t count = std::min<std::uint32_t>(
        history.count, static_cast<std::uint32_t>(kCombatInputEdgeHistoryCapacity));
    const std::uint32_t oldest = (history.nextIndex +
        static_cast<std::uint32_t>(kCombatInputEdgeHistoryCapacity) - count) %
        static_cast<std::uint32_t>(kCombatInputEdgeHistoryCapacity);
    for (std::uint32_t offset = 0u; offset < count; ++offset)
    {
        const CombatInputEdge& edge = history.edges[
            (oldest + offset) % static_cast<std::uint32_t>(kCombatInputEdgeHistoryCapacity)];
        for (std::size_t kindIndex = 0u; kindIndex < kinds.size(); ++kindIndex)
        {
            if (edge.kind == kinds[kindIndex] &&
                edge.commandSequence > latest[kindIndex] &&
                edge.commandSequence <= SequenceFor(input.commands, kinds[kindIndex]) &&
                foundCount[kindIndex] < kCombatInputEdgeHistoryCapacity)
            {
                found[kindIndex][foundCount[kindIndex]++] = edge;
            }
        }
    }

    if (previousOwnerAdvanceSteadyNs_ != 0u)
    {
        for (std::size_t kindIndex = 0u; kindIndex < kinds.size(); ++kindIndex)
        {
            if (deltas[kindIndex] == 0u || deltas[kindIndex] >
                kCombatInputEdgeHistoryCapacity || foundCount[kindIndex] != deltas[kindIndex])
                continue;
            std::uint64_t expected = latest[kindIndex];
            bool sequenceComplete = true;
            for (std::uint32_t i = 0u; i < foundCount[kindIndex]; ++i)
            {
                if (expected == UINT64_MAX || found[kindIndex][i].commandSequence != ++expected)
                {
                    sequenceComplete = false;
                    break;
                }
            }
            covered[kindIndex] = sequenceComplete;
        }
    }

    std::array<CombatInputEdge, kCombatInputEdgeHistoryCapacity> ordered{};
    std::uint32_t orderedCount = 0u;
    for (std::size_t kindIndex = 0u; kindIndex < kinds.size(); ++kindIndex)
    {
        if (covered[kindIndex] && previousOwnerAdvanceSteadyNs_ != 0u)
        {
            for (std::uint32_t i = 0u; i < foundCount[kindIndex]; ++i)
                ordered[orderedCount++] = found[kindIndex][i];
        }
        else if (deltas[kindIndex] != 0u)
        {
            const CombatInputTimingDisposition disposition = previousOwnerAdvanceSteadyNs_ == 0u
                ? CombatInputTimingDisposition::FirstTimestampFallback
                : CombatInputTimingDisposition::MissingMetadataFallback;
            CombatInputEdge fallback{};
            fallback.kind = kinds[kindIndex];
            fallback.commandSequence = SequenceFor(input.commands, kinds[kindIndex]);
            fallback.steadyTimeNanoseconds = 0u;
            std::uint64_t fallbackTarget = SaturatingAdd(tickIndex_, 1u);
            bool followsScheduledEdge = overflowCombatCommandCounts_[kindIndex] > 0u;
            if (followsScheduledEdge)
                fallbackTarget = std::max(fallbackTarget,
                    overflowCombatTargetTicks_[kindIndex]);
            for (std::uint32_t queued = 0u; queued < scheduledCombatEdgeCount_; ++queued)
            {
                if (scheduledCombatEdges_[queued].edge.kind == kinds[kindIndex])
                {
                    followsScheduledEdge = true;
                    fallbackTarget = std::max(fallbackTarget,
                        scheduledCombatEdges_[queued].targetTick);
                }
            }
            AddCombatTimingTrace(fallback, publicationSequence,
                                 fallbackTarget, disposition);
            CombatInputTimingTrace& trace = snapshot_.combatInputTiming.traces[
                (snapshot_.combatInputTiming.nextTraceIndex + kCombatInputTimingTraceCapacity - 1u) %
                kCombatInputTimingTraceCapacity];
            trace.commandCount = deltas[kindIndex];
            snapshot_.combatInputTiming.timestampFallbackCount = SaturatingAdd(
                snapshot_.combatInputTiming.timestampFallbackCount, deltas[kindIndex]);
            if (followsScheduledEdge)
            {
                overflowCombatCommandCounts_[kindIndex] = SaturatingAdd(
                    overflowCombatCommandCounts_[kindIndex], deltas[kindIndex]);
                overflowCombatTargetTicks_[kindIndex] = fallbackTarget;
                if (kinds[kindIndex] == CombatInputEdgeKind::Dodge)
                {
                    overflowDodgeForward_ = std::clamp(FiniteOr(input.moveForward, 0.0f), -1.0f, 1.0f);
                    overflowDodgeStrafe_ = std::clamp(FiniteOr(input.moveStrafe, 0.0f), -1.0f, 1.0f);
                }
            }
            else if (kinds[kindIndex] == CombatInputEdgeKind::Attack)
            {
                pendingAttackCommands_ = SaturatingAdd(pendingAttackCommands_, deltas[kindIndex]);
            }
            else if (kinds[kindIndex] == CombatInputEdgeKind::Parry)
            {
                pendingParryCommands_ = SaturatingAdd(pendingParryCommands_, deltas[kindIndex]);
            }
            else
            {
                pendingDodgeCommands_ = SaturatingAdd(pendingDodgeCommands_, deltas[kindIndex]);
                pendingDodgeForward_ = std::clamp(FiniteOr(input.moveForward, 0.0f), -1.0f, 1.0f);
                pendingDodgeStrafe_ = std::clamp(FiniteOr(input.moveStrafe, 0.0f), -1.0f, 1.0f);
            }
        }
    }

    // The history is globally ordered; a tiny insertion sort is bounded by 32.
    for (std::uint32_t i = 1u; i < orderedCount; ++i)
    {
        const CombatInputEdge value = ordered[i];
        std::uint32_t j = i;
        while (j > 0u && ordered[j - 1u].order > value.order)
        {
            ordered[j] = ordered[j - 1u];
            --j;
        }
        ordered[j] = value;
    }

    const double acceptedDelta = std::isfinite(frameDeltaSeconds)
        ? std::clamp(frameDeltaSeconds, 0.0,
                     FixedStepRunner::kMaximumFrameContributionSeconds)
        : 0.0;
    const double projected = fixedStepRunner_.AccumulatorSeconds() + acceptedDelta;
    const double projectedSteps = std::floor(
        (projected + 1.0e-12) / FixedStepRunner::kFixedDeltaSeconds);
    const std::uint32_t ticksProduced = static_cast<std::uint32_t>(std::clamp(
        projectedSteps, 0.0,
        static_cast<double>(FixedStepRunner::kMaximumStepsPerAdvance)));

    for (std::uint32_t i = 0u; i < orderedCount; ++i)
    {
        const CombatInputEdge& edge = ordered[i];
        const CombatInputScheduleResult schedule = ScheduleCombatInputEdge(
            edge.steadyTimeNanoseconds, previousOwnerAdvanceSteadyNs_,
            ownerAdvanceSteadyNs, frameDeltaSeconds,
            fixedStepRunner_.AccumulatorSeconds(), tickIndex_, ticksProduced);
        std::uint64_t targetTick = schedule.targetTick;
        for (std::uint32_t queued = 0u; queued < scheduledCombatEdgeCount_; ++queued)
        {
            const ScheduledCombatEdge& earlier = scheduledCombatEdges_[queued];
            if (earlier.edge.kind == edge.kind &&
                earlier.edge.commandSequence < edge.commandSequence)
                targetTick = std::max(targetTick, earlier.targetTick);
        }
        const std::size_t kindIndex = CombatKindIndex(edge.kind);
        if (overflowCombatCommandCounts_[kindIndex] > 0u)
            targetTick = std::max(targetTick, overflowCombatTargetTicks_[kindIndex]);

        CombatInputTimingDisposition disposition = schedule.disposition;
        if (scheduledCombatEdgeCount_ < scheduledCombatEdges_.size())
        {
            scheduledCombatEdges_[scheduledCombatEdgeCount_++] = {
                edge, targetTick, publicationSequence};
            AddCombatTimingTrace(edge, publicationSequence, targetTick, disposition);
        }
        else
        {
            disposition = CombatInputTimingDisposition::QueueOverflowFallback;
            const std::size_t kindIndex = CombatKindIndex(edge.kind);
            for (std::uint32_t queued = 0u; queued < scheduledCombatEdgeCount_; ++queued)
            {
                if (scheduledCombatEdges_[queued].edge.kind == edge.kind)
                    targetTick = std::max(targetTick, scheduledCombatEdges_[queued].targetTick);
            }
            if (overflowCombatCommandCounts_[kindIndex] > 0u)
                targetTick = std::max(targetTick, overflowCombatTargetTicks_[kindIndex]);
            AddCombatTimingTrace(edge, publicationSequence,
                                 targetTick, disposition);
            overflowCombatCommandCounts_[kindIndex] = SaturatingAdd(
                overflowCombatCommandCounts_[kindIndex], 1u);
            overflowCombatTargetTicks_[kindIndex] = targetTick;
            if (edge.kind == CombatInputEdgeKind::Dodge)
            {
                overflowDodgeForward_ = edge.moveForward;
                overflowDodgeStrafe_ = edge.moveStrafe;
            }
            snapshot_.combatInputTiming.timestampFallbackCount = SaturatingAdd(
                snapshot_.combatInputTiming.timestampFallbackCount, 1u);
        }
    }
    std::uint64_t scheduledCount = scheduledCombatEdgeCount_;
    for (const std::uint64_t count : overflowCombatCommandCounts_)
        scheduledCount = SaturatingAdd(scheduledCount, count);
    snapshot_.combatInputTiming.scheduledEdgeCount = static_cast<std::uint32_t>(
        std::min<std::uint64_t>(scheduledCount, UINT32_MAX));
}

void GameSimulation::ActivateScheduledCombatEdges()
{
    std::uint32_t retained = 0u;
    for (std::uint32_t i = 0u; i < scheduledCombatEdgeCount_; ++i)
    {
        const ScheduledCombatEdge& scheduled = scheduledCombatEdges_[i];
        if (scheduled.targetTick > tickIndex_)
        {
            scheduledCombatEdges_[retained++] = scheduled;
            continue;
        }
        if (scheduled.edge.kind == CombatInputEdgeKind::Attack)
            pendingAttackCommands_ = SaturatingAdd(pendingAttackCommands_, 1u);
        else if (scheduled.edge.kind == CombatInputEdgeKind::Parry)
            pendingParryCommands_ = SaturatingAdd(pendingParryCommands_, 1u);
        else
        {
            pendingDodgeCommands_ = SaturatingAdd(pendingDodgeCommands_, 1u);
            pendingDodgeForward_ = scheduled.edge.moveForward;
            pendingDodgeStrafe_ = scheduled.edge.moveStrafe;
        }
    }
    for (std::size_t kindIndex = 0u; kindIndex < overflowCombatCommandCounts_.size(); ++kindIndex)
    {
        const std::uint64_t count = overflowCombatCommandCounts_[kindIndex];
        if (count == 0u || overflowCombatTargetTicks_[kindIndex] > tickIndex_)
            continue;
        if (kindIndex == CombatKindIndex(CombatInputEdgeKind::Attack))
            pendingAttackCommands_ = SaturatingAdd(pendingAttackCommands_, count);
        else if (kindIndex == CombatKindIndex(CombatInputEdgeKind::Parry))
            pendingParryCommands_ = SaturatingAdd(pendingParryCommands_, count);
        else
        {
            pendingDodgeCommands_ = SaturatingAdd(pendingDodgeCommands_, count);
            pendingDodgeForward_ = overflowDodgeForward_;
            pendingDodgeStrafe_ = overflowDodgeStrafe_;
        }
        overflowCombatCommandCounts_[kindIndex] = 0u;
        overflowCombatTargetTicks_[kindIndex] = 0u;
    }
    scheduledCombatEdgeCount_ = retained;
    std::uint64_t scheduledCount = retained;
    for (const std::uint64_t count : overflowCombatCommandCounts_)
        scheduledCount = SaturatingAdd(scheduledCount, count);
    snapshot_.combatInputTiming.scheduledEdgeCount = static_cast<std::uint32_t>(
        std::min<std::uint64_t>(scheduledCount, UINT32_MAX));
}

void GameSimulation::ClearScheduledCombatEdges(const bool discardAndConsume)
{
    parrySourceCommandSequence_ = 0u;
    for (std::uint32_t i = 0u; i < snapshot_.combatInputTiming.traceCount; ++i)
    {
        const std::uint32_t index = (snapshot_.combatInputTiming.nextTraceIndex +
            static_cast<std::uint32_t>(kCombatInputTimingTraceCapacity) -
            snapshot_.combatInputTiming.traceCount + i) %
            static_cast<std::uint32_t>(kCombatInputTimingTraceCapacity);
        CombatInputTimingTrace& trace = snapshot_.combatInputTiming.traces[index];
        if (trace.status == CombatInputTimingStatus::Scheduled)
            trace.status = CombatInputTimingStatus::Discarded;
    }
    if (discardAndConsume)
    {
        lastConsumedAttackSequence_ = std::max(lastConsumedAttackSequence_, latestAttackSequence_);
        lastConsumedParrySequence_ = std::max(lastConsumedParrySequence_, latestParrySequence_);
        lastConsumedDodgeSequence_ = std::max(lastConsumedDodgeSequence_, latestDodgeSequence_);
    }
    scheduledCombatEdgeCount_ = 0u;
    scheduledCombatEdges_.fill({});
    overflowCombatCommandCounts_.fill(0u);
    overflowCombatTargetTicks_.fill(0u);
    snapshot_.combatInputTiming.scheduledEdgeCount = 0u;
}

void GameSimulation::MarkCombatTimingConsumed(const CombatInputEdgeKind kind,
                                               const std::uint64_t oldConsumed,
                                               const std::uint64_t newConsumed)
{
    if (newConsumed <= oldConsumed)
        return;
    for (std::uint32_t i = 0u; i < snapshot_.combatInputTiming.traceCount; ++i)
    {
        const std::uint32_t index = (snapshot_.combatInputTiming.nextTraceIndex +
            static_cast<std::uint32_t>(kCombatInputTimingTraceCapacity) -
            snapshot_.combatInputTiming.traceCount + i) %
            static_cast<std::uint32_t>(kCombatInputTimingTraceCapacity);
        CombatInputTimingTrace& trace = snapshot_.combatInputTiming.traces[index];
        if (trace.kind != kind || trace.status != CombatInputTimingStatus::Scheduled)
            continue;
        const std::uint64_t rangeStart = trace.commandCount > trace.commandSequence
            ? 1u : trace.commandSequence - trace.commandCount + 1u;
        const std::uint64_t overlapStart = std::max(
            rangeStart, SaturatingAdd(oldConsumed, 1u));
        const std::uint64_t overlapEnd = std::min(trace.commandSequence, newConsumed);
        if (overlapEnd >= overlapStart)
        {
            trace.consumedCount = SaturatingAdd(
                trace.consumedCount, overlapEnd - overlapStart + 1u);
            trace.actualTick = tickIndex_;
            if (trace.consumedCount >= trace.commandCount)
                trace.status = CombatInputTimingStatus::Consumed;
        }
    }
}

void GameSimulation::LinkCombatTimingSemanticEvent(
    const CombatInputEdgeKind kind,
    const std::uint64_t commandSequence,
    const std::uint64_t eventSequence,
    const std::uint64_t eventTick)
{
    if (commandSequence == 0u || eventSequence == 0u)
        return;
    for (std::uint32_t i = 0u; i < snapshot_.combatInputTiming.traceCount; ++i)
    {
        const std::uint32_t index = (snapshot_.combatInputTiming.nextTraceIndex +
            static_cast<std::uint32_t>(kCombatInputTimingTraceCapacity) -
            snapshot_.combatInputTiming.traceCount + i) %
            static_cast<std::uint32_t>(kCombatInputTimingTraceCapacity);
        CombatInputTimingTrace& trace = snapshot_.combatInputTiming.traces[index];
        if (trace.kind == kind && trace.commandCount == 1u &&
            trace.commandSequence == commandSequence)
        {
            trace.semanticEventSequence = eventSequence;
            trace.semanticEventTick = eventTick;
            return;
        }
    }
}

bool GameSimulation::ConsumeWorldCommand()
{
    if(!staticDetailLease_.resourceGeneration && deferredStaticDetailReset_) {
        deferredStaticDetailReset_=deferredStaticDetailRetry_=false;ResetRoute();return true;
    }
    if(!staticDetailLease_.resourceGeneration && deferredStaticDetailRetry_) {
        deferredStaticDetailRetry_=false;RetryEncounter();return true;
    }
    if(staticDetailLease_.resourceGeneration &&
       (pendingRouteResetCommands_ || pendingRetryCommands_ || pendingTutorialReplayCommands_)) {
        staticDetailLease_.restoreRequested=true;
        return true; // Keep the world command pending until real restoration.
    }
    if (pendingRouteResetCommands_ > 0u)
    {
        --pendingRouteResetCommands_;
        ++lastConsumedRouteResetSequence_;
        ResetRoute();
        return true;
    }
    if (pendingRetryCommands_ > 0u)
    {
        --pendingRetryCommands_;
        ++lastConsumedRetrySequence_;
        RetryEncounter();
        return true;
    }
    if (pendingTutorialReplayCommands_ > 0u)
    {
        pendingTutorialReplayCommands_ = 0u;
        pendingTutorialSkipCommands_ = 0u;
        ResetRoute();
        return true;
    }
    if (pendingTutorialSkipCommands_ > 0u)
    {
        pendingTutorialSkipCommands_ = 0u;
        combatTeaching_.Skip();
    }
    return false;
}

bool GameSimulation::ApplyCheckpoint(std::int32_t checkpointId, bool isRetry)
{
    enemyHitParticles_.Clear();
    if(staticDetailLease_.resourceGeneration) { staticDetailLease_.restoreRequested=true;RefreshSnapshot(lastInput_);return false; }
    const ShowcaseCheckpoint* checkpoint = FindShowcaseCheckpoint(checkpointId);
    if (checkpoint == nullptr)
    {
        return false;
    }

    DiscardFlaskRequests();
    CancelCampaignRestore();
    ClearCampaignBoundary();
    // An accepted explicit checkpoint replaces the loaded session's pose.
    // Its staging/practice input must not wait for the superseded camera rebase.
    campaignInputPublicationFloor_.reset();
    chapterDialogue_.Reset(checkpointId!=0);dialogueDucking_.Reset();chapterVisibleRaise_=0;openLocalReading_=bellwether::LocalReading::None;
    pendingTutorialReplayCommands_ = 0u;
    pendingTutorialSkipCommands_ = 0u;
    gameplayTimeScale_ = 1.0f;
    ClearRunIntent();
    const auto encounterCheckpoint = ShowcaseCheckpointForEncounter(
        *checkpoint, config_.waterfallSkeletonEncounter);
    checkpoint = &encounterCheckpoint;
    ClearScheduledCombatEdges(true);

    events_.Clear();
    ResetPlayerSupport();
    combatContactTrace_.Clear();
    combatPresentation_.Reset();
    ShowcaseCheckpointState state = BuildShowcaseCheckpointState(*checkpoint);
    playerX_ = checkpoint->x;
    playerZ_ = checkpoint->z;
    playerYawRadians_ = checkpoint->yaw;
    playerPitchRadians_ = checkpoint->pitch;
    if(config_.developmentWorldRoute)
    {
        worldRoute_.Invalidate(); playerX_=worldRoute_.safeX; playerZ_=worldRoute_.safeZ;
        playerYawRadians_=3.14159265359f;
    }
    walkTime_ = 0.0f;
    walkCycleTime_ = 0.0f;
    walkPhaseOffset_ = 0.0f;
    walkVisualAmount_ = 0.0f;
    torchFailure_ = state.torchFailure;
    torchFailureSnapshot_ = torchFailure_.Snapshot();
    horde::gameplay::items::ImportHeldItemCheckpoint(
        heldItems_, torchFailureSnapshot_.heldByPlayer, tickIndex_);
    ResetSwordEquipment();
    waterfallWarningEmitted_ = false;
    enemyDirector_ = state.enemyDirector;
    if (config_.waterfallSkeletonEncounter && IsWaterfallSkeletonRoom(playerX_, playerZ_))
        enemyDirector_.Update(playerX_, playerZ_, EnemyKind::Skeleton);
    activeEnemyKind_ = enemyDirector_.Snapshot().selectedEnemy;
    lichEncounter_ = state.lichEncounter;
    lichEncounter_.SetReadableCombat(CurrentCombatRules());
    lichEncounter_.SetChapterDeathPresentation(config_.developmentRescueJourney && CurrentCombatRules());
    if (isRetry && !config_.developmentWorldRoute && checkpoint->preset == ShowcaseCheckpointPreset::LichActive)
    {
        playerX_ = kKeeperRetryPosition.x;
        playerZ_ = kKeeperRetryPosition.z;
        playerYawRadians_ = -1.57079632679f;
        playerPitchRadians_ = 0.0f;
        lichEncounter_.BeginRetryRecognition();
    }
    skeletonIdlePhasesEnabled_ = isRetry;
    skeletonIncidentalIdleSeconds_.fill(0.0f);
    skeletonIncidentalNextSeconds_ = {{12.0f, 18.0f}};
    skeletonIncidentalSpacingSeconds_ = 0.0f;
    lichAttackEligible_ = false;
    lichRevealAttackSequenceFloor_ = latestAttackSequence_;
    chestRewardSequence_ = state.chestRewardSequence;
    finaleSequence_ = state.finaleSequence;
    interactionState_ = state.interactionState;
    if (!torchFailureSnapshot_.heldByPlayer &&
        interactionState_.heldLightKind ==
            horde::gameplay::interactions::HeldLightKind::Torch)
    {
        interactionState_.heldLightKind =
            horde::gameplay::interactions::HeldLightKind::None;
    }
    const bool pairCheckpoint = checkpoint->preset == ShowcaseCheckpointPreset::TwoSkeletonCombat;
    // Explicit reset/retry/import owns the whole encounter state. Keep the
    // authored pair in its room even when a bay/Keeper checkpoint currently
    // selects the Lich; later room selection does not respawn enemies.
    const bool productionSkeletonEncounter = config_.waterfallSkeletonEncounter;
    const RoutePosition combatSpawnCenter = productionSkeletonEncounter
        ? kWaterfallSkeletonPairCenter
        : RoutePosition{0.0f, -4.65f};
    swordCombat_.Reset(productionSkeletonEncounter
                           ? kSkeletonEnemyCapacity
                           : ((isRetry || pairCheckpoint) ? kSkeletonEnemyCapacity : 1u),
                       combatSpawnCenter,
                       productionSkeletonEncounter ? &kWaterfallSkeletonGuardSpawns : nullptr,
                       CurrentCombatRules() ? 2 : 1);
    combatSnapshot_ = swordCombat_.Update(0.0f,
                                           playerX_,
                                           playerZ_,
                                           playerYawRadians_,
                                           config_.waterfallSkeletonEncounter,
                                           config_.waterfallSkeletonEncounter &&
                                               IsWaterfallSkeletonArena(playerX_, playerZ_),
                                           config_.waterfallSkeletonEncounter);
    const bool lichHasLineOfSight = !IsRouteAudioObstructed(playerX_,
                                                             playerZ_,
                                                             lichEncounter_.Snapshot().x,
                                                             lichEncounter_.Snapshot().z);
    const bool finaleActive = activeEnemyKind_ == EnemyKind::Lich &&
                              QueryShowcaseZone(playerX_, playerZ_) == ShowcaseZone::Finale;
    lichEncounter_.Update(0.0f,
                          playerX_,
                          playerZ_,
                          lichHasLineOfSight,
                          finaleActive);
    playerVitals_.ResetForEncounter();
    ResetPlayerFootsteps();
    for (PlayerFootstepCadence& cadence : enemyFootsteps_)
    {
        cadence.Reset();
    }
    // A reset/retry wins this tick, but every coherent monotonic edge that
    // arrived with it is still consumed exactly once. Advancing the consumed
    // sequences prevents pause/Home/ending polling from replaying a discarded
    // attack after the imported world state resumes.
    lastConsumedAttackSequence_ = std::max(lastConsumedAttackSequence_, latestAttackSequence_);
    lastConsumedParrySequence_ = std::max(lastConsumedParrySequence_, latestParrySequence_);
    lastConsumedDodgeSequence_ = std::max(lastConsumedDodgeSequence_, latestDodgeSequence_);
    lastConsumedInteractSequence_ += pendingInteractCommands_;
    lastConsumedToggleHeldLightPoseSequence_ += pendingToggleHeldLightPoseCommands_;
    pendingAttackCommands_ = 0u;
    pendingParryCommands_ = 0u;
    pendingDodgeCommands_ = 0u;
    pendingInteractCommands_ = 0u;
    pendingToggleHeldLightPoseCommands_ = 0u;
    dodgeRemainingSeconds_ = 0.0f;
    CancelCombatTransients();
    dodgeCooldownRemainingSeconds_ = 0.0f;
    retryCheckpoint_ = activeEnemyKind_ == EnemyKind::Lich ? 9 : 0;
    finaleCompletionEmitted_ = false;
    if (isRetry)
    {
        ++retryGeneration_;
    }
    fixedStepRunner_.ResetAccumulator();
    playerAnimationState_.Reset();
    ResolveHeldItems();
    lanternPendulum_.Reset(
        heldItemFixedStepState_.worldFromLeftHand,
        heldItemFixedStepState_.kinematics.rewardLanternPresentationYawRadians);
    lanternPendulumResetPending_ = true;
    ResolvePlayerAnimation(0.0f);
    for (std::size_t index = 0u; index < kUndergroundFireEmitterCount; ++index)
        effects::ResetFireEmitter(fireEmitters_[index]);
    for (auto& emitter : bellwetherFireEmitters_)
        effects::ResetFireEmitter(emitter);
    ResolveFireEmitters(0.0f);
    RefreshSnapshot(lastInput_);
    snapshot_.eventsEmittedThisTick = 0u;
    return true;
}

void GameSimulation::ResolveHeldItems()
{
    std::string diagnostic;
    const auto tavernDoorPose=bellwether::TavernDoor::PoseAt(tavernDoor_.opening);
    const PlayerCombatSnapshot presentationCombat =
        combatPresentation_.PlayerCombatForPresentation(combatSnapshot_.player);
    const horde::gameplay::items::HeldItemFixedStepInput input{
        playerX_,
        playerZ_,
        config_.developmentRescueJourney && rescueTraversal_.Snapshot().equipmentStowed
            ?rescueTraversal_.Snapshot().bodyYawRadians:playerYawRadians_,
        config_.developmentRescueJourney && rescueTraversal_.Snapshot().equipmentStowed ?0.0f:playerPitchRadians_,
        walkTime_,
        walkVisualAmount_,
        torchFailureSnapshot_,
        presentationCombat,
        combatSnapshot_.swordSwingRadians,
        interactionState_,
        config_.playerMountProfile,
        &heldItems_[1],
        presentationAspect_,
        playerSupport_.worldY,config_.developmentWorldRoute, false, UsesRescueExterior(),
        config_.authoredChapterTerrain && chapterTerrainGeneration_==worldRoute_.generation
            ? chapterTerrain_.get() : nullptr,posture_.drop,&tavernDoorPose};
    // Simulation owns the transition/visual blend. Kinematics keeps a stable
    // hand-endpoint matrix for gameplay; PlayerRenderSlot composes its single
    // rendered matrix from that endpoint and the animated Hips mount.
    const horde::gameplay::items::HeldItemState swordAuthority = heldItems_[1];
    auto resolvedItems = heldItems_;
    // Every socket contract is a checked rigid transform. A failure would
    // indicate a source-code contract violation; preserve the last immutable
    // state rather than publishing a renderer-authored fallback.
    horde::gameplay::items::ResolveHeldItemsFixedStep(
        resolvedItems, input, tickIndex_, heldItemFixedStepState_, diagnostic);
    heldItems_[0] = resolvedItems[0];
    heldItems_[1] = swordAuthority;
    heldItems_[1].worldFromItem = resolvedItems[1].worldFromItem;
    heldItems_[1].worldFromDetach = resolvedItems[1].worldFromDetach;
    heldItems_[1].detachTick = resolvedItems[1].detachTick;
    ApplyRescuePresentation();
}

void GameSimulation::RecordSuccessfulHitParticles()
{
    if (swordHitEventThisTick_ != 0 && swordHitTargetThisTick_ != EntityId::Invalid)
    {
        const bool keeper=swordHitTargetThisTick_==EntityId::Lich;
        const auto index=swordHitTargetThisTick_==EntityId::SkeletonB ? 1u : 0u;
        const float x=keeper?lichEncounter_.Snapshot().x:combatSnapshot_.combatants[index].x;
        const float z=keeper?lichEncounter_.Snapshot().z:combatSnapshot_.combatants[index].z;
        const float root=keeper?lichEncounter_.Snapshot().y:kRouteFloorWorldY;
        const float dx=x-playerX_, dz=z-playerZ_, distance=std::hypot(dx,dz);
        if(distance>.001f) {
            const float forwardX=dx/distance,forwardZ=dz/distance;
            const bool upward=combatSnapshot_.player.action==PlayerCombatAction::UpwardSliceActive;
            // The authoritative range/cone hit has no measured mesh intersection.
            // Use a named torso surface proxy on its player-facing side, not the
            // actor's feet or the live camera. Cut direction follows its latched
            // sword action; this does not claim skinned-triangle contact.
            enemyHitParticles_.Add(swordHitEventThisTick_,swordHitTargetThisTick_,
                {x-forwardX*.22f,root+1.05f,z-forwardZ*.22f},
                {forwardX*.55f+forwardZ*.75f,upward?.7f:-.35f,forwardZ*.55f-forwardX*.75f});
        }
    }
}

void GameSimulation::RecordSwordContactTrace()
{
    if (!CurrentCombatRules()) return;
    const auto action = combatSnapshot_.player.action;
    const auto cut = action == PlayerCombatAction::SwingActive
        ? PlayerAttackCut::DownwardCut
        : action == PlayerCombatAction::UpwardSliceActive
            ? PlayerAttackCut::UpwardSlice : PlayerAttackCut::None;
    if (cut == PlayerAttackCut::None) return;
    CombatContactSample sample;
    sample.tick = tickIndex_;
    sample.attackId = combatSnapshot_.activePlayerAttackId;
    sample.commandSequence = currentCutCommandSequence_;
    sample.consumedTick = currentCutConsumedTick_;
    sample.cut = cut; sample.phase = action;
    sample.phaseSeconds = combatSnapshot_.player.actionTime;
    sample.supportWorldY = playerSupport_.worldY;
    sample.target = swordHitTargetThisTick_;
    sample.semanticEventSequence = swordHitEventThisTick_;
    sample.outcome = swordHitEventThisTick_ != 0
        ? CombatContactOutcome::AcceptedSwordContact : CombatContactOutcome::NoContact;
    if (sample.target == EntityId::Lich)
    {
        sample.targetX = lichEncounter_.Snapshot().x;
        sample.targetZ = lichEncounter_.Snapshot().z;
    }
    else if (sample.target == EntityId::SkeletonA || sample.target == EntityId::SkeletonB)
    {
        const auto index = sample.target == EntityId::SkeletonA ? 0u : 1u;
        sample.targetX = combatSnapshot_.combatants[index].x;
        sample.targetZ = combatSnapshot_.combatants[index].z;
    }
    sample.hasSwordTransform = true;
    sample.worldFromSword = heldItems_[1].worldFromItem;
    combatContactTrace_.Push(sample);
}

bool GameSimulation::SwordDefenseReady() const
{
    const horde::gameplay::items::HeldItemState& sword = heldItems_[1];
    return !FlaskUtilityBusy() && sword.id == horde::gameplay::items::HeldItemId::Sword &&
           !sword.detached &&
           sword.parentMode == horde::gameplay::items::HeldItemParentMode::HandSocket &&
           !sword.transition.active;
}

bool GameSimulation::SwordDrawBlocksDefense() const
{
    const horde::gameplay::items::HeldItemState& sword = heldItems_[1];
    return automaticSwordDrawBlocksDefense_ && sword.transition.active &&
           sword.transition.kind == horde::gameplay::items::HeldItemTransitionKind::Draw;
}

bool GameSimulation::RequestSwordDraw(const std::int32_t reasonPayload,
                                     const bool blocksDefenseDuringDraw)
{
    using namespace horde::gameplay::items;
    if (reasonPayload==3 && swordIntentionallyStowed_)return false;
    if (FlaskUtilityBusy() || !config_.swordStartsStowed || SwordDefenseReady())
        return false;

    HeldItemState& sword = heldItems_[1];
    const HeldItemTransitionRequestResult request = RequestHeldItemTransition(
        sword, HeldItemTransitionKind::Draw, tickIndex_);
    if (request.status != HeldItemTransitionRequestStatus::Started &&
        request.status != HeldItemTransitionRequestStatus::InterruptedAndStarted)
    {
        return false;
    }
    swordIntentionallyStowed_=false;
    automaticSwordDrawBlocksDefense_ = blocksDefenseDuringDraw;
    Emit(GameplayEventType::PlayerSwordDrawStarted,
         EntityId::Player,
         EntityId::Invalid,
         playerX_,
         playerZ_,
         1.0f,
         reasonPayload);
    return true;
}

void GameSimulation::ResetSwordEquipment()
{
    swordSheathHold_.Reset();swordIntentionallyStowed_=false;
    ResetFlaskUtility();
    using namespace horde::gameplay::items;
    HeldItemState& sword = heldItems_[1];
    const std::uint64_t sequence = sword.transition.semanticEdgeSequence;
    sword = MakeHeldItemState(
        HeldItemId::Sword, HeldHand::RightHand,
        config_.swordStartsStowed ? HeldItemParentMode::BodyStow
                                  : HeldItemParentMode::HandSocket);
    sword.transition.semanticEdgeSequence = sequence;
    automaticSwordDrawBlocksDefense_ = false;
    ClearQueuedDrawAttack();
}

void GameSimulation::ClearQueuedDrawAttack()
{
    queuedDrawAttack_ = false;
    queuedDrawAttackCommandSequence_ = 0u;
}

void GameSimulation::AdvanceSwordEquipment(const float fixedDeltaSeconds)
{
    const horde::gameplay::items::HeldItemTransitionAdvanceResult result =
        horde::gameplay::items::AdvanceHeldItemTransition(
            heldItems_[1], tickIndex_, fixedDeltaSeconds, false);
    if (result.attachmentChanged)
        EmitSwordAttachmentChange();
    if (!heldItems_[1].transition.active)
        automaticSwordDrawBlocksDefense_ = false;
}

void GameSimulation::UpdateSwordSheathHold(const InputSnapshot& input,float seconds)
{
    const bool eligible=CurrentCombatRules() && config_.swordStartsStowed && !input.paused &&
        playerVitals_.Snapshot().phase==PlayerLifePhase::Alive && !input.guardHeld &&
        !FlaskUtilityBusy() && !rescueTraversal_.IsActive() && !rescueMovementSuppressedThisTick_ &&
        !IsKeeperRevealing(lichEncounter_.Snapshot().revealPhase) && dodgeRemainingSeconds_<=0 &&
        heldItems_[1].parentMode==items::HeldItemParentMode::HandSocket && !heldItems_[1].transition.active;
    const bool safe=combatSnapshot_.player.action==PlayerCombatAction::Idle && !pendingAttackCommands_ &&
        !pendingParryCommands_ && !queuedDrawAttack_;
    if(!swordSheathHold_.Step(input.attackHeld,input.attackInputSource,eligible,safe,seconds))return;
    const auto request=items::RequestHeldItemTransition(heldItems_[1],items::HeldItemTransitionKind::Sheath,tickIndex_);
    if(request.status==items::HeldItemTransitionRequestStatus::Started) {
        swordIntentionallyStowed_=true;ClearRunIntent();ClearQueuedDrawAttack();
    }
}

void GameSimulation::EmitSwordAttachmentChange()
{
    Emit(GameplayEventType::PlayerSwordAttachmentChanged,
         EntityId::Player,
         EntityId::Invalid,
         playerX_,
         playerZ_,
         1.0f,
         static_cast<std::int32_t>(heldItems_[1].parentMode));
}

void GameSimulation::UpdateRewardSequence(const float deltaSeconds,
                                          const bool commandsAvailable)
{
    using namespace horde::gameplay::interactions;

    if (interactionState_.heldLightKind == HeldLightKind::Torch &&
        !torchFailureSnapshot_.heldByPlayer)
    {
        interactionState_.heldLightKind = HeldLightKind::None;
    }

    const InteractionQuery query{playerX_, playerZ_, playerYawRadians_};
    while (pendingInteractCommands_ > 0u)
    {
        --pendingInteractCommands_;
        ++lastConsumedInteractSequence_;
        if (!commandsAvailable)
        {
            continue;
        }
        if(config_.developmentRescueJourney && chestRewardSequence_.Snapshot().phase == ChestRewardPhase::LanternClaimed) {
            InteractWithClaimedChapter();
            continue;
        }
        const ChestRewardAction action = chestRewardSequence_.TryInteract(query);
        if (action == ChestRewardAction::OpeningStarted)
        {
            Emit(GameplayEventType::ChestOpened,
                 EntityId::Player,
                 EntityId::RewardChest,
                 kRewardChestInteractionPosition.x,
                 kRewardChestInteractionPosition.z);
        }
        else if (action == ChestRewardAction::LanternClaimed)
        {
            EquipRewardLantern(interactionState_);
            finaleSequence_.NotifyLanternClaimed();
            if(config_.developmentRescueJourney) { rescueTraversal_.NotifyLanternClaimed();rescueTraversal_.DeployOwned(); }
            Emit(GameplayEventType::LanternClaimed,
                 EntityId::Player,
                 EntityId::RewardLantern,
                 kRewardChestInteractionPosition.x,
                 kRewardChestInteractionPosition.z);
        }
    }
    while (pendingToggleHeldLightPoseCommands_ > 0u)
    {
        --pendingToggleHeldLightPoseCommands_;
        ++lastConsumedToggleHeldLightPoseSequence_;
        if (commandsAvailable)
        {
            RequestHeldLightPoseToggle(interactionState_);
        }
    }

    const ChestRewardPhase chestPhaseBeforeUpdate =
        chestRewardSequence_.Snapshot().phase;
    chestRewardSequence_.Update(deltaSeconds);
    if (chestPhaseBeforeUpdate == ChestRewardPhase::Locked &&
        chestRewardSequence_.Snapshot().phase ==
            ChestRewardPhase::ClosedUnlocked)
    {
        Emit(GameplayEventType::ChestUnlocked,
             EntityId::Lich,
             EntityId::RewardChest,
             kRewardChestInteractionPosition.x,
             kRewardChestInteractionPosition.z);
    }
    AdvanceHeldLightPose(interactionState_, deltaSeconds);
    finaleSequence_.Update(deltaSeconds);

    if (!config_.developmentRescueJourney && finaleSequence_.Snapshot().endingPhase ==
            horde::gameplay::interactions::FinaleEndingPhase::Complete &&
        !finaleCompletionEmitted_)
    {
        finaleCompletionEmitted_ = true;
        Emit(GameplayEventType::FinaleCompleted,
             EntityId::Player,
             EntityId::Lich,
             playerX_,
             playerZ_);
    }
}

void GameSimulation::ResolvePlayerAnimation(const float fixedDeltaSeconds)
{
    const bool carryingOriginalTorch =
        interactionState_.heldLightKind ==
            horde::gameplay::interactions::HeldLightKind::Torch &&
        torchFailureSnapshot_.heldByPlayer;
    const float leftArmWeight = interactionState_.heldLightKind ==
        horde::gameplay::interactions::HeldLightKind::RewardLantern
        ? 1.0f
        : 1.0f - std::clamp(torchFailureSnapshot_.leftArmLowerBlend, 0.0f, 1.0f);
    playerAnimationState_.StepFixed(
        {walkVisualAmount_,
         walkCycleTime_,
         combatPresentation_.PlayerCombatForPresentation(combatSnapshot_.player),
         heldItemFixedStepState_.kinematics,
         leftArmWeight,
         interactionState_.heldLightKind == horde::gameplay::interactions::HeldLightKind::RewardLantern,
         lanternPendulum_.Snapshot().forwardAngleRadians,
         lanternPendulum_.Snapshot().strafeAngleRadians,
         carryingOriginalTorch, walkPhaseOffset_},
        fixedDeltaSeconds);

}

void GameSimulation::ResolveFireEmitters(const float fixedDeltaSeconds)
{
    horde::gameplay::effects::StepFireEmitterFixed(
        fireEmitters_[0],
        {heldItemFixedStepState_.light.worldFromFlame,
         heldItemFixedStepState_.light.worldFromLight,
         torchFailureSnapshot_.flameStrength,
         1.0f,
         QueryShowcaseZone(playerX_, playerZ_)},
        fixedDeltaSeconds);

    // Resolve after the existing encounter update: the triggering reveal tick
    // publishes its event, movement hold and both flames in the same snapshot.
    // Death is still visible after health reaches zero, including the earlier
    // chest unlock. Only the actual Dead clip completion extinguishes them.
    const auto& keeper = lichEncounter_.Snapshot();
    const float strength = keeper.revealStarted && !keeper.deathAnimationComplete ? 1.0f : 0.0f;
    for (std::size_t index = 0u; index < effects::kKeeperTorchAnchors.size(); ++index)
    {
        const auto worldFromItem = effects::KeeperTorchWorldFromItem(effects::kKeeperTorchAnchors[index]);
        effects::StepFireEmitterFixed(
            fireEmitters_[index + 1u],
            {items::MultiplyHeldItemTransforms(worldFromItem, items::OriginalTorchFlameSocketTransform()),
             items::MultiplyHeldItemTransforms(worldFromItem, items::OriginalTorchLightSocketTransform()),
             strength, 1.0f, ShowcaseZone::Finale},
            fixedDeltaSeconds);
    }
    // The exterior terrain and tavern publish together. The existing renderer
    // selects nearby outside emitters and traces their visibility through stone
    // and the doorway. Nothing new is submitted for the underground chapter.
    bellwetherFireReady_=UsesRescueExterior() && config_.authoredChapterTerrain &&
        chapterTerrain_ && chapterTerrainGeneration_==worldRoute_.generation;
    if(bellwetherFireReady_) {
        effects::StepFireEmitterFixed(bellwetherFireEmitters_[0],
            effects::BellwetherHearthFireInput(),fixedDeltaSeconds);
        effects::StepFireEmitterFixed(bellwetherFireEmitters_[1],
            effects::BellwetherCandleFireInput(),fixedDeltaSeconds);
        effects::StepFireEmitterFixed(bellwetherFireEmitters_[2],
            effects::BellwetherRiverForkLampFireInput(),fixedDeltaSeconds);
        effects::StepFireEmitterFixed(bellwetherFireEmitters_[3],
            effects::BellwetherRelicStallLampFireInput(),fixedDeltaSeconds);
        effects::StepFireEmitterFixed(bellwetherFireEmitters_[4],
            effects::BellwetherSmithLampFireInput(),fixedDeltaSeconds);
        effects::StepFireEmitterFixed(bellwetherFireEmitters_[5],
            effects::BellwetherGrateLampFireInput(),fixedDeltaSeconds);
        effects::StepFireEmitterFixed(bellwetherFireEmitters_[6],
            effects::BellwetherMillBenchLampFireInput(),fixedDeltaSeconds);
        effects::StepFireEmitterFixed(bellwetherFireEmitters_[effects::kBellwetherPorchLampRosterIndex],
            effects::BellwetherFireInput(bellwether::kSquarePorchLampFlame,bellwether::kSquarePorchLampLight,1.25f),
            fixedDeltaSeconds);
        effects::StepFireEmitterFixed(bellwetherFireEmitters_[8],
            effects::GardenHouseWindowFireInput(),fixedDeltaSeconds);
        effects::StepFireEmitterFixed(bellwetherFireEmitters_[effects::kSquareWaymarkerLampRosterIndex],
            effects::BellwetherFireInput(bellwether::kSquareWaymarkerFlame,bellwether::kSquareWaymarkerLight,1.4f),
            fixedDeltaSeconds);
        effects::StepFireEmitterFixed(bellwetherFireEmitters_[effects::kHouseBLampRosterIndex],
            effects::HouseBLampFireInput(),fixedDeltaSeconds);
        effects::StepFireEmitterFixed(bellwetherFireEmitters_[effects::kChurchRecordLampRosterIndex],
            effects::ChurchRecordLampFireInput(),fixedDeltaSeconds);
        effects::StepFireEmitterFixed(bellwetherFireEmitters_[effects::kWorkingSquareLampRosterIndex],
            effects::WorkingSquareLampFireInput(),fixedDeltaSeconds);
        effects::StepFireEmitterFixed(bellwetherFireEmitters_[effects::kWorkingSquareStoreLampRosterIndex],
            effects::WorkingSquareStoreLampFireInput(),fixedDeltaSeconds);
        effects::StepFireEmitterFixed(bellwetherFireEmitters_[effects::kFootwayLampRosterIndex],
            effects::FootwayLampFireInput(),fixedDeltaSeconds);
        effects::StepFireEmitterFixed(bellwetherFireEmitters_[effects::kGardenWashLampRosterIndex],
            effects::GardenWashLampFireInput(),fixedDeltaSeconds);
        effects::StepFireEmitterFixed(bellwetherFireEmitters_[effects::kTavernWindowLampRosterIndex],
            effects::TavernWindowLampFireInput(),fixedDeltaSeconds);
        effects::StepFireEmitterFixed(bellwetherFireEmitters_[effects::kStorePackingLampRosterIndex],
            effects::StorePackingLampInput(),fixedDeltaSeconds);
        if(const auto* room=effects::NearbyBellwetherRoomLamp(playerX_,playerZ_)) {
            if(!nearbyRoomFire_ || nearbyRoomFire_->stableId!=room->id) {
                nearbyRoomFire_=effects::MakeBellwetherRoomFire(*room);
            }
            effects::StepFireEmitterFixed(*nearbyRoomFire_,
                effects::BellwetherFireInput(room->flame,room->light,1.f),fixedDeltaSeconds);
        } else {
            nearbyRoomFire_.reset();
        }
    }
}

void GameSimulation::ClearRunIntent()
{
    runToggleActive_ = false;
    runActive_ = false;
    playerMovementSpeed_ = 0.0f;
    runInputBlockedUntilRelease_ = true;
    pendingRunToggleCommands_ = 0u;
    pendingClearRunIntentCommands_ = 0u;
    lastConsumedRunToggleSequence_ = std::max(
        lastConsumedRunToggleSequence_, latestRunToggleSequence_);
    lastConsumedClearRunIntentSequence_ = std::max(
        lastConsumedClearRunIntentSequence_, latestClearRunIntentSequence_);
}

void GameSimulation::ClearCrouchIntent()
{
    automaticCrouchRequested_=false;
    crouchToggleActive_=false;crouchInputBlockedUntilRelease_=lastInput_.crouchHeld;
    pendingCrouchToggleCommands_=pendingClearCrouchIntentCommands_=0;
    lastConsumedCrouchToggleSequence_=std::max(lastConsumedCrouchToggleSequence_,latestCrouchToggleSequence_);
    lastConsumedClearCrouchIntentSequence_=std::max(lastConsumedClearCrouchIntentSequence_,latestClearCrouchIntentSequence_);
}
bool GameSimulation::BodyHeightClear(float height) const
{
    if(!AuthoredBodySweepClear(playerX_,playerZ_,playerX_,playerZ_,playerSupport_.worldY,height,kPlayerCollisionRadius))return false;
    if(UsesRescueExterior() && config_.authoredChapterTerrain) {
        if(!chapterTerrain_||chapterTerrainGeneration_!=worldRoute_.generation)return false;
        return ArchiveContactClear(playerX_,playerZ_,playerX_,playerZ_,
            playerSupport_.worldY+.001f,playerSupport_.worldY+height,kPlayerCollisionRadius) &&
            TavernDoorContactClear(playerX_,playerZ_,playerX_,playerZ_,
            playerSupport_.worldY+.001f,playerSupport_.worldY+height,kPlayerCollisionRadius) &&
            horde::gameplay::traversal::ChapterExteriorObstacleClear(*chapterTerrain_,playerX_,playerZ_,playerX_,playerZ_,
            playerSupport_.worldY+.001f,playerSupport_.worldY+height,kPlayerCollisionRadius) &&
            chapterTerrain_->HorizontalBodyVolumeClear(playerX_,playerZ_,playerX_,playerZ_,playerSupport_.worldY,height,kPlayerCollisionRadius);
    }
    return true;
}
void GameSimulation::UpdatePosture(const InputSnapshot& input,float seconds)
{
    if(!input.crouchHeld)crouchInputBlockedUntilRelease_=false;
    if(pendingClearCrouchIntentCommands_)ClearCrouchIntent();
    if(pendingCrouchToggleCommands_) {
        if(pendingCrouchToggleCommands_&1u)crouchToggleActive_=!crouchToggleActive_;
        lastConsumedCrouchToggleSequence_=SaturatingAdd(lastConsumedCrouchToggleSequence_,pendingCrouchToggleCommands_);
        pendingCrouchToggleCommands_=0;
    }
    const bool requested=CurrentCombatRules() && playerSupport_.grounded && !rescueTraversal_.IsActive() &&
        (automaticCrouchRequested_ || crouchToggleActive_ || (input.crouchHeld&&!crouchInputBlockedUntilRelease_));
    automaticCrouchRequested_=false;
    posture_.Step(requested,seconds,[&](float height){return BodyHeightClear(height);});
    if(requested||posture_.Active()) {ClearRunIntent();dodgeRemainingSeconds_=0;}
}

void GameSimulation::UpdateMovement(const InputSnapshot& input, float deltaSeconds,
                                    const float previousWalkCycleTime)
{
    UpdatePosture(input,deltaSeconds);
    playerYawRadians_ = FiniteOr(input.yawRadians, playerYawRadians_);
    playerPitchRadians_ = std::clamp(FiniteOr(input.pitchRadians, playerPitchRadians_),
                                     kMinimumPitch,
                                     kMaximumPitch);
    const float previousX = playerX_;
    const float previousZ = playerZ_;

    if (!input.runHeld)
        runInputBlockedUntilRelease_ = false;
    if (pendingClearRunIntentCommands_ > 0u)
    {
        ClearRunIntent();
    }
    else if (pendingRunToggleCommands_ > 0u)
    {
        if ((pendingRunToggleCommands_ & 1u) != 0u)
            runToggleActive_ = !runToggleActive_;
        lastConsumedRunToggleSequence_ = SaturatingAdd(
            lastConsumedRunToggleSequence_, pendingRunToggleCommands_);
        pendingRunToggleCommands_ = 0u;
    }

    dodgeCooldownRemainingSeconds_ = std::max(
        0.0f, dodgeCooldownRemainingSeconds_ - deltaSeconds);
    if (IsKeeperRevealing(lichEncounter_.Snapshot().revealPhase))
    {
        // Looking and lifecycle commands remain responsive. Translation and
        // dodge edges cannot escape or queue behind the presentation hold.
        const std::uint64_t oldDodgeConsumed = lastConsumedDodgeSequence_;
        lastConsumedDodgeSequence_ = SaturatingAdd(lastConsumedDodgeSequence_, pendingDodgeCommands_);
        MarkCombatTimingConsumed(CombatInputEdgeKind::Dodge, oldDodgeConsumed,
                                 lastConsumedDodgeSequence_);
        pendingDodgeCommands_ = 0u;
        dodgeRemainingSeconds_ = 0.0f;
        CancelCombatTransients();
        ClearRunIntent();
        snapshot_.playerTravelledThisTick = 0.0f;
        walkVisualAmount_ = 0.0f;
        ResetPlayerFootsteps();
        return;
    }
    if (pendingDodgeCommands_ > 0u)
    {
        const std::uint64_t oldDodgeConsumed = lastConsumedDodgeSequence_;
        lastConsumedDodgeSequence_ = SaturatingAdd(lastConsumedDodgeSequence_, pendingDodgeCommands_);
        MarkCombatTimingConsumed(CombatInputEdgeKind::Dodge, oldDodgeConsumed,
                                 lastConsumedDodgeSequence_);
        pendingDodgeCommands_ = 0u;
        if (!posture_.Active() && !crouchToggleActive_ && !input.crouchHeld &&
            dodgeRemainingSeconds_ <= 0.0f && dodgeCooldownRemainingSeconds_ <= 0.0f)
        {
            float forward = pendingDodgeForward_;
            float strafe = pendingDodgeStrafe_;
            float magnitude = std::hypot(forward, strafe);
            if (magnitude < 0.16f)
            {
                forward = 1.0f;
                strafe = 0.0f;
                magnitude = 1.0f;
            }
            forward /= magnitude;
            strafe /= magnitude;
            const float forwardX = std::sin(playerYawRadians_);
            const float forwardZ = -std::cos(playerYawRadians_);
            const float rightX = std::cos(playerYawRadians_);
            const float rightZ = std::sin(playerYawRadians_);
            dodgeDirectionX_ = forwardX * forward + rightX * strafe;
            dodgeDirectionZ_ = forwardZ * forward + rightZ * strafe;
            dodgeRemainingSeconds_ = kDodgeDurationSeconds;
            dodgeProtectionAccepted_ = CurrentCombatRules();
            acceptedDodgeSequence_ = lastConsumedDodgeSequence_;
            acceptedDodgeConsumedTick_ = tickIndex_;
            dodgeCooldownRemainingSeconds_ = kDodgeCooldownSeconds;
            ClearRunIntent();
        }
    }

    // A combat action takes priority over run intent. A held key must be
    // released before it can request run again after the action completes.
    const bool actionInterruptsRun = input.hasAuthoritativePlayerPose ||
        combatSnapshot_.player.action != PlayerCombatAction::Idle;
    if (actionInterruptsRun)
        ClearRunIntent();

    const bool runRequested = !posture_.Active() && !crouchToggleActive_ && !input.crouchHeld &&
        (input.analogueMovement || (!runInputBlockedUntilRelease_ && (runToggleActive_ || input.runHeld))) && !actionInterruptsRun;
    runActive_ = false;

    const bool dodgingThisTick = dodgeRemainingSeconds_ > 0.0f;
    float movementIntent = 0.0f;
    if (input.hasAuthoritativePlayerPose)
    {
        playerX_ = FiniteOr(input.authoritativePlayerX, playerX_);
        playerZ_ = FiniteOr(input.authoritativePlayerZ, playerZ_);
        playerMovementSpeed_ = 0.0f;
        dodgeRemainingSeconds_ = 0.0f;
        CancelCombatTransients();
    }
    else
    {
        const bool detectHeadClearance=CurrentCombatRules() && playerSupport_.grounded &&
            dodgeRemainingSeconds_<=0 && !rescueTraversal_.IsActive() &&
            (std::abs(FiniteOr(input.moveForward,0.f))>.001f || std::abs(FiniteOr(input.moveStrafe,0.f))>.001f);
        if (dodgeRemainingSeconds_ > 0.0f)
        {
            const float dodgeStepSeconds = std::min(deltaSeconds, dodgeRemainingSeconds_);
            const float dodgeSpeed = kDodgeDistanceMetres / kDodgeDurationSeconds;
            playerX_ += dodgeDirectionX_ * dodgeSpeed * dodgeStepSeconds;
            playerZ_ += dodgeDirectionZ_ * dodgeSpeed * dodgeStepSeconds;
            dodgeRemainingSeconds_ = std::max(0.0f, dodgeRemainingSeconds_ - dodgeStepSeconds);
            movementIntent = 1.0f;
            playerMovementSpeed_ = 0.0f;
        }
        else
        {
            float forward = std::clamp(FiniteOr(input.moveForward, 0.0f), -1.0f, 1.0f);
            float strafe = std::clamp(FiniteOr(input.moveStrafe, 0.0f), -1.0f, 1.0f);
            const float magnitude = std::sqrt(forward * forward + strafe * strafe);
            movementIntent = std::min(1.0f, magnitude);
            if (magnitude > 0.0001f)
            {
                forward /= magnitude;
                strafe /= magnitude;
            }

            const float forwardX = std::sin(playerYawRadians_);
            const float forwardZ = -std::cos(playerYawRadians_);
            const float rightX = std::cos(playerYawRadians_);
            const float rightZ = std::sin(playerYawRadians_);
            const float maximumSpeed = posture_.Active()?std::min(1.f,config_.movementSpeedMetresPerSecond):runRequested
                ? kRunSpeedMetresPerSecond
                : config_.movementSpeedMetresPerSecond;
            const float targetSpeed = magnitude > 0.001f
                ? maximumSpeed * std::min(1.0f, magnitude)
                : 0.0f;
            if(posture_.Active())playerMovementSpeed_=std::min(playerMovementSpeed_,maximumSpeed);
            const bool rampMovement = runRequested || config_.developmentWorldRoute ||
                playerMovementSpeed_ > config_.movementSpeedMetresPerSecond;
            if (rampMovement)
            {
                playerMovementSpeed_ += std::clamp(
                    targetSpeed - playerMovementSpeed_,
                    -kMovementAccelerationMetresPerSecondSquared * deltaSeconds,
                     kMovementAccelerationMetresPerSecondSquared * deltaSeconds);
            }
            else
            {
                // Keep ordinary, no-run 1.6.2 movement timing exact. Smooth
                // ramps are limited to the new run transition and opted-in
                // development route; coming down from run remains smooth.
                playerMovementSpeed_ = targetSpeed;
            }
            movementIntent = maximumSpeed > 0.001f
                ? std::clamp(playerMovementSpeed_ / maximumSpeed, 0.0f, 1.0f)
                : std::min(1.0f, magnitude); // Existing stationary pose diagnostics retain walk intent.
            const float travelledStep = playerMovementSpeed_ * deltaSeconds;
            playerX_ += (forwardX * forward + rightX * strafe) * travelledStep;
            playerZ_ += (forwardZ * forward + rightZ * strafe) * travelledStep;
        }
        const auto& companion=chapterCompanion_.State();
        const bool companionBodyOverlapsPlayer =
            companion.y < playerSupport_.worldY + posture_.Height() &&
            playerSupport_.worldY < companion.y + kStandingBodyHeight;
        if (!input.hasAuthoritativePlayerPose && companion.grounded &&
            companionBodyOverlapsPlayer)
        {
            ResolveMovementAgainstCircle({companion.x, companion.z},
                kPlayerCollisionRadius + horde::gameplay::dialogue::kCompanionCollisionRadius,
                previousX, previousZ, playerX_, playerZ_);
        }
        // Static route geometry remains authoritative after actor contact, so
        // circle sliding cannot carry the player through a wall or closed door.
        ResolveMovementCollision(previousX, previousZ, detectHeadClearance);
        const LichSnapshot& keeper = lichEncounter_.Snapshot();
        if (!config_.developmentWorldRoute &&
            !keeper.revealComplete && keeper.phase != LichPhase::Dead)
        {
            ResolveMovementAgainstCircle({keeper.x, keeper.z},
                kKeeperPresentationCollisionRadius + kPlayerCollisionRadius,
                previousX, previousZ, playerX_, playerZ_);
            ResolveMovementCollision(previousX, previousZ, detectHeadClearance);
        }
    }

    if(staticDetailLease_.resourceGeneration && !staticDetailLease_.Contains(playerX_,playerZ_)) {
        playerX_=previousX;playerZ_=previousZ;
        staticDetailLease_.restoreRequested=true;
    }
    ResolvePlayerSupport();
    const float travelled = std::hypot(playerX_ - previousX, playerZ_ - previousZ);
    if (!input.hasAuthoritativePlayerPose && dodgeRemainingSeconds_ <= 0.0f &&
        (runRequested || config_.developmentWorldRoute ||
         playerMovementSpeed_ > config_.movementSpeedMetresPerSecond))
    {
        const float walkSpeed = std::max(config_.movementSpeedMetresPerSecond, 0.001f);
        // Phase follows collision-resolved path length. Blocked commanded
        // speed cannot create a faster leg stride against a wall.
        walkCycleTime_ += travelled / walkSpeed - deltaSeconds;
    }
    if (CurrentCombatRules() && !input.hasAuthoritativePlayerPose && !dodgingThisTick &&
        config_.movementSpeedMetresPerSecond > 0.001f)
    {
        const float forwardTravel = (playerX_ - previousX) * std::sin(playerYawRadians_) -
                                    (playerZ_ - previousZ) * std::cos(playerYawRadians_);
        walkPhaseOffset_ = horde::gameplay::animation::UpdateBackwardWalkPhaseOffset(
            walkPhaseOffset_, walkCycleTime_ - previousWalkCycleTime,
            travelled, forwardTravel, config_.movementSpeedMetresPerSecond);
    }
    if (input.hasAuthoritativePlayerPose)
    {
        movementIntent = travelled > 0.00001f ? 1.0f : 0.0f;
    }
    snapshot_.playerTravelledThisTick = travelled;
    runActive_ = runRequested && travelled > 0.00001f && dodgeRemainingSeconds_ <= 0.0f;
    const float blend = std::clamp(deltaSeconds * 8.0f, 0.0f, 1.0f);
    // A stopped capsule returns to idle instead of holding one raised walk
    // foot indefinitely against a wall. Keep footstep cadence's movementIntent
    // and all gameplay clocks unchanged; zero-speed capture fixtures stay exact.
    const bool motorBlocked = CurrentCombatRules() && !input.hasAuthoritativePlayerPose &&
        !dodgingThisTick && config_.movementSpeedMetresPerSecond > 0.001f && travelled <= 0.000001f;
    const float visualMovementIntent = motorBlocked ? 0.0f : movementIntent;
    walkVisualAmount_ += (visualMovementIntent - walkVisualAmount_) * blend;
    const bool footstep = playerFootsteps_.Update(travelled,
                                                movementIntent > 0.02f && !input.hasAuthoritativePlayerPose,
                                                playerSupport_.grounded);
    const auto wetContact = CurrentCombatRules() ? waterContact_.Step(deltaSeconds,
        playerX_,playerSupport_.worldY,playerZ_,playerSupport_.grounded,footstep,
        deltaSeconds>0 ? travelled/deltaSeconds : 0,lastInput_.waterfallWidthScale,false,
        UsesRescueExterior() && chapterTerrain_ && chapterTerrainGeneration_==worldRoute_.generation ?
            effects::WaterContactDomain::RegionalExterior:effects::WaterContactDomain::Tomb)
        : horde::gameplay::effects::WaterContactResult{};
    if(wetContact.streamEntry && config_.combatFoundation1_7 && !legacyCombatCheckpoint_)
        Emit(GameplayEventType::WaterfallContact,EntityId::Player,EntityId::Invalid,
             playerX_,playerZ_,.35f,0,playerSupport_.worldY+.85f);
    if (footstep)
    {
        const bool wetStep = wetContact.wetStep && CurrentCombatRules();
        Emit(wetStep ? GameplayEventType::PlayerWetFootstep : GameplayEventType::PlayerFootstep,
             EntityId::Player,
             EntityId::Invalid,
             playerX_,
             playerZ_,wetContact.wetStep ? wetContact.intensity : 1.f,
             wetStep ? 0 : dryFootstepCues_.Next(playerSupport_.surface),
             wetContact.wetStep ? wetContact.sourceY : 0.f);
    }
}

bool GameSimulation::CurrentCombatRules() const
{
    return config_.combatFoundation1_7 && !legacyCombatCheckpoint_;
}

bool GameSimulation::UsesSkeletonRevival() const
{
    return config_.skeletonRevival1_7 && config_.waterfallSkeletonEncounter &&
        CurrentCombatRules() && !skeletonRevivalWorkshopBypass_;
}

bool GameSimulation::OpeningEncounterComplete() const
{
    return UsesSkeletonRevival()
        ? skeletonRevival_.Snapshot().phase == SkeletonRevivalPhase::Complete
        : combatSnapshot_.encounterComplete;
}

bool GameSimulation::KeeperOpeningAdmission() const
{
    const auto& lesson = combatTeaching_.Snapshot();
    // Leaving the optional opening lesson admits the Keeper, not a skeleton
    // victory. Guards and opening Retry remain live; a later earned exterior
    // checkpoint can preserve their actual surviving state after the Keeper.
    return !UsesSkeletonRevival() || OpeningEncounterComplete() ||
        (config_.sequentialPractice1_7 && lesson.stage == TutorialStage::Skipped &&
         !lesson.exitPending && !lesson.safePractice);
}

bool GameSimulation::ConfigureSkeletonRevivalPresentation(std::uint64_t generation,
    float deadSeconds, float standSeconds, bool ready, bool visualReady)
{
    if (!config_.skeletonRevival1_7 || !generation || generation < skeletonRevivalResourceGeneration_)
        return false;
    if ((ready || visualReady) && (!std::isfinite(deadSeconds) || deadSeconds <= 0.f ||
                  !std::isfinite(standSeconds) || standSeconds <= 0.f)) return false;
    if ((ready || visualReady) && skeletonRevival_.Snapshot().SuppressesActors() &&
        (deadSeconds != skeletonRevivalDeadDurationSeconds_ || standSeconds != skeletonRevivalStandDurationSeconds_))
        return false;
    skeletonRevivalResourceGeneration_ = generation;
    skeletonRevivalPresentationReady_ = ready;
    skeletonRevivalVisualReady_ = ready || visualReady;
    if (ready || visualReady) {
        skeletonRevivalDeadDurationSeconds_ = deadSeconds;
        skeletonRevivalStandDurationSeconds_ = standSeconds;
    }
    if(!ready) skeletonRevival_.CancelTransient();
    RefreshSnapshot(lastInput_);
    return true;
}

void GameSimulation::UpdateSkeletonRevival(const InputSnapshot& input, float deltaSeconds)
{
    if (!UsesSkeletonRevival()) { skeletonRevival_.CancelTransient(); return; }
    const auto& teaching = combatTeaching_.Snapshot();
    SkeletonRevivalInput bridge;
    bridge.practiceFinished = teaching.stage == TutorialStage::Complete ||
        (config_.naturalPracticeRevival1_7 && teaching.stage==TutorialStage::Ready && !teaching.exitPending);
    // Initial tutorial OFF is an actual opt-out too. Eligibility/pause alone is
    // never Skip, and a deliberate disable must finish its protected safe exit.
    bridge.practiceSkipped = teaching.stage == TutorialStage::Skipped ||
        (!input.tutorialEnabled && !teaching.exitPending && !teaching.safePractice);
    bridge.bothDead = combatSnapshot_.combatantCount == kSkeletonEnemyCapacity && combatSnapshot_.encounterComplete;
    bridge.bothAlive = combatSnapshot_.combatantCount == kSkeletonEnemyCapacity &&
                       combatSnapshot_.aliveCount == kSkeletonEnemyCapacity;
    bridge.bothDeathAnimationsComplete = swordCombat_.DefeatedPairReadyToRevive(skeletonRevivalDeadDurationSeconds_);
    bridge.playerAlive = playerVitals_.Snapshot().phase == PlayerLifePhase::Alive;
    bridge.paused = input.paused;
    bridge.presentationReady = skeletonRevivalPresentationReady_;
    bridge.riseDurationSeconds = skeletonRevivalDeadDurationSeconds_ + skeletonRevivalStandDurationSeconds_;
    // This is an in-place rearm safety margin, not a new movement collider or a
    // request to relocate a corpse. The player can always step out of the area.
    constexpr float rearmSeparationMetres = .75f;
    bridge.actorClearance = std::all_of(combatSnapshot_.combatants.begin(),
        combatSnapshot_.combatants.begin() + combatSnapshot_.combatantCount, [&](const auto& actor) {
            return std::hypot(playerX_ - actor.x, playerZ_ - actor.z) >= rearmSeparationMetres;
        });
    const auto& state = skeletonRevival_.Step(deltaSeconds, bridge);
    if (state.signalPulse) {
        const auto& keeper = lichEncounter_.Snapshot();
        Emit(GameplayEventType::LichRevivalCry, EntityId::Lich, EntityId::Player, keeper.x, keeper.z);
    }
    if (state.revivePulse) {
        if (swordCombat_.ReviveDefeatedPairInPlace(skeletonRevivalDeadDurationSeconds_)) {
            if(config_.naturalPracticeRevival1_7) combatTeaching_.CompleteNaturalPractice();
            combatSnapshot_ = swordCombat_.Snapshot();
            revivedIdlePhaseZero_ = true; // Both new-life clocks start at the admitted Idle0 join.
            (void)skeletonRevival_.AcknowledgeLivePair(state.generation,
                combatSnapshot_.aliveCount == kSkeletonEnemyCapacity, combatSnapshot_.encounterComplete);
        } else {
            // Keep progress blocked rather than fake a successful revival.
            // The ordinary explicit Retry remains available and retains consumption.
            skeletonRevivalPresentationReady_ = false;
        }
    }
    if (skeletonRevival_.Snapshot().phase == SkeletonRevivalPhase::Complete)
        enemyDirector_.MarkDead(EnemyKind::Skeleton);
}

void GameSimulation::CancelCombatTransients()
{
    swordSheathHold_.Cancel();
    enemyHitParticles_.Clear();
    guardReleaseRequired_ = guardReleaseRequired_ || lastInput_.guardHeld;
    swordCombat_.SetGuardHeld(false);
    combatSnapshot_.player = swordCombat_.Snapshot().player;
    waterContact_.Reset();
    dodgeProtectionAccepted_ = false;
    keeperRepelRemainingSeconds_ = 0.0f;
    gameplayTimeScale_ = 1.0f;
    combatTeaching_.CancelTransient();
    skeletonRevival_.CancelTransient();
    currentCutCommandSequence_ = currentCutConsumedTick_ = 0;
    queuedUpCutCommandSequence_ = queuedUpCutConsumedTick_ = 0;
    swordHitTargetThisTick_ = EntityId::Invalid;
    swordHitEventThisTick_ = 0;
}

void GameSimulation::BeginKeeperRepel()
{
    const auto& keeper = lichEncounter_.Snapshot();
    const float dx = playerX_ - keeper.x, dz = playerZ_ - keeper.z;
    const float distance = std::hypot(dx, dz);
    keeperRepelDirectionX_ = distance > 0.0001f ? dx / distance : -std::sin(playerYawRadians_);
    keeperRepelDirectionZ_ = distance > 0.0001f ? dz / distance : std::cos(playerYawRadians_);
    keeperRepelRemainingSeconds_ = LichEncounter::kRepelDuration;
    keeperRepelTravelledMetres_ = 0.0f;
    ClearRunIntent(); // Dodge/parry and looking remain available.
}

void GameSimulation::ApplyKeeperRepel(float deltaSeconds)
{
    if (keeperRepelRemainingSeconds_ <= 0.0f) return;
    if (!CurrentCombatRules() || lichEncounter_.Snapshot().phase == LichPhase::Dead ||
        playerVitals_.Snapshot().phase != PlayerLifePhase::Alive)
    { keeperRepelRemainingSeconds_ = 0.0f; return; }
    const float seconds = std::min(deltaSeconds, keeperRepelRemainingSeconds_);
    const float stepDistance = LichEncounter::kRepelDistance * seconds / LichEncounter::kRepelDuration;
    const float oldX = playerX_, oldZ = playerZ_, oldY = playerSupport_.worldY;
    const auto previousWorldRoute = worldRoute_;
    playerX_ += keeperRepelDirectionX_ * stepDistance;
    playerZ_ += keeperRepelDirectionZ_ * stepDistance;
    ResolveMovementCollision(oldX, oldZ);
    ResolvePlayerSupport();
    // Repel cannot force a support transition, fall, or height snap.
    if (!playerSupport_.grounded || std::abs(playerSupport_.worldY - oldY) > 0.0001f)
    {
        playerX_ = oldX; playerZ_ = oldZ;
        worldRoute_ = previousWorldRoute;
        ResolvePlayerSupport();
    }
    const float travelled = std::hypot(playerX_ - oldX, playerZ_ - oldZ);
    keeperRepelTravelledMetres_ += travelled;
    snapshot_.playerTravelledThisTick += travelled;
    keeperRepelRemainingSeconds_ = std::max(0.0f, keeperRepelRemainingSeconds_ - seconds);
}

void GameSimulation::UpdateEncounters(const InputSnapshot& input, float deltaSeconds)
{
    ApplyKeeperRepel(deltaSeconds);
    const auto encounterOverride = config_.waterfallSkeletonEncounter &&
        IsWaterfallSkeletonRoom(playerX_, playerZ_)
            ? EnemyKind::Skeleton : EnemyKind::None;
    enemyDirector_.Update(playerX_, playerZ_, encounterOverride);
    const EnemyKind selectedEnemy = enemyDirector_.Snapshot().selectedEnemy;
    if (selectedEnemy != activeEnemyKind_)
    {
        activeEnemyKind_ = selectedEnemy;
        if (!lichEncounter_.Snapshot().revealStarted && (!UsesSkeletonRevival() || OpeningEncounterComplete()))
            playerVitals_.ResetForEncounter();
        retryCheckpoint_ = UsesSkeletonRevival() && !OpeningEncounterComplete()
            ? 0 : activeEnemyKind_ == EnemyKind::Lich ? 9 : 0;
        // Opening enemies and the keeper persist through route selection.
        // Only explicit reset/retry/checkpoint import may initialise them.
    }

    if (config_.waterfallSkeletonEncounter &&
        activeEnemyKind_ == EnemyKind::Skeleton && !SwordDefenseReady())
    {
        const float distanceToWaterfall = std::hypot(
            playerX_ - kWaterfallSkeletonPairCenter.x,
            playerZ_ - kWaterfallSkeletonPairCenter.z);
        const bool inEarlyCueRange = distanceToWaterfall <= kWaterfallSwordCueRadius;
        const bool canSeeEncounter = !IsRouteAudioObstructed(
            playerX_, playerZ_,
            kWaterfallSkeletonPairCenter.x, kWaterfallSkeletonPairCenter.z);
        if (inEarlyCueRange && canSeeEncounter && !waterfallWarningEmitted_)
        {
            Emit(GameplayEventType::SkeletonEncounterWarning,
                 EntityId::SkeletonA,
                 EntityId::Player,
                 kWaterfallSkeletonPairCenter.x,
                 kWaterfallSkeletonPairCenter.z,
                 0.72f);
            waterfallWarningEmitted_ = true;
        }
        if ((inEarlyCueRange && canSeeEncounter) ||
            IsWaterfallSkeletonArena(playerX_, playerZ_))
        {
            // Semantic event only; audio selection remains an application
            // mapping decision. Arena fallback covers an occluded approach.
            RequestSwordDraw(3, true);
        }
    }

    const bool finaleActive = QueryShowcaseZone(playerX_, playerZ_) == ShowcaseZone::Finale;
    const bool openingAllowsKeeper = KeeperOpeningAdmission();
    const auto& keeperBeforeActions = lichEncounter_.Snapshot();
    const bool keeperHoldsActions = IsKeeperRevealing(keeperBeforeActions.revealPhase) ||
        (!keeperBeforeActions.revealStarted && openingAllowsKeeper && activeEnemyKind_ == EnemyKind::Lich &&
         finaleActive && torchFailureSnapshot_.phase == TorchFailurePhase::Settled &&
         HasReachedKeeperArrivalThreshold(playerX_, playerZ_));
    if (keeperHoldsActions)
    {
        // Include the triggering and final reveal ticks, so neither an old cut
        // nor any buffered input becomes a swing at the combat boundary.
        const std::uint64_t oldAttackConsumed = lastConsumedAttackSequence_;
        lastConsumedAttackSequence_ = SaturatingAdd(lastConsumedAttackSequence_, pendingAttackCommands_);
        MarkCombatTimingConsumed(CombatInputEdgeKind::Attack, oldAttackConsumed,
                                 lastConsumedAttackSequence_);
        pendingAttackCommands_ = 0u;
        const std::uint64_t oldParryConsumed = lastConsumedParrySequence_;
        lastConsumedParrySequence_ = SaturatingAdd(lastConsumedParrySequence_, pendingParryCommands_);
        MarkCombatTimingConsumed(CombatInputEdgeKind::Parry, oldParryConsumed,
                                 lastConsumedParrySequence_);
        pendingParryCommands_ = 0u;
        dodgeRemainingSeconds_ = 0.0f;
        CancelCombatTransients();
        swordCombat_.CancelPlayerActions();
        lichAttackEligible_ = false;
        lichRevealAttackSequenceFloor_ = latestAttackSequence_;
    }
    if (!input.guardHeld) guardReleaseRequired_ = false;
    const bool guardReady = CurrentCombatRules() && SwordDefenseReady() && !keeperHoldsActions &&
        dodgeRemainingSeconds_ <= 0.0f && !rescueMovementSuppressedThisTick_ &&
        !rescueTraversal_.IsActive();
    if (input.guardHeld && !guardReady) guardReleaseRequired_ = true;
    swordCombat_.SetGuardHeld(guardReady && !guardReleaseRequired_ && input.guardHeld);
    const bool parryAvailable = SwordDefenseReady() && swordCombat_.CanAcceptParry() &&
        (!CurrentCombatRules() || !input.guardHeld || !guardReleaseRequired_);
    bool playerActionAccepted = false;
    const auto acceptAttack = [&](const std::uint64_t commandSequence)
    {
        if (!SwordDefenseReady())
            return false;
        const bool fromGuard = swordCombat_.Snapshot().player.action == PlayerCombatAction::Guard;
        const PlayerAttackCut acceptedCut = swordCombat_.RequestAttack();
        if (acceptedCut == PlayerAttackCut::None)
            return false;
        if (acceptedCut == PlayerAttackCut::DownwardCut)
        {
            if (CurrentCombatRules() && fromGuard) combatTeaching_.BeginGuardAttack();
            currentCutCommandSequence_ = commandSequence;
            currentCutConsumedTick_ = tickIndex_;
            queuedUpCutCommandSequence_ = queuedUpCutConsumedTick_ = 0;
            lichAttackEligible_ = lichEncounter_.Snapshot().revealComplete &&
                commandSequence > lichRevealAttackSequenceFloor_;
        }
        else
        {
            // A buffered continuation must not relabel the still-running
            // downward cut. Promote its source only when the upward cut starts.
            queuedUpCutCommandSequence_ = commandSequence;
            queuedUpCutConsumedTick_ = tickIndex_;
            lichAttackEligible_ = lichAttackEligible_ &&
                lichEncounter_.Snapshot().revealComplete &&
                commandSequence > lichRevealAttackSequenceFloor_;
        }
        const std::uint64_t eventSequence = Emit(
            GameplayEventType::PlayerSwing,
            EntityId::Player,
            EntityId::Invalid,
            playerX_,
            playerZ_,
            1.0f,
            static_cast<std::int32_t>(acceptedCut));
        LinkCombatTimingSemanticEvent(CombatInputEdgeKind::Attack,
                                     commandSequence,
                                     eventSequence, tickIndex_);
        return true;
    };
    if (queuedDrawAttack_ && SwordDefenseReady() && !keeperHoldsActions)
    {
        const std::uint64_t queuedSequence = queuedDrawAttackCommandSequence_;
        ClearQueuedDrawAttack();
        playerActionAccepted = acceptAttack(queuedSequence);
    }
    if (pendingAttackCommands_ > 0u)
    {
        // Consume one monotonic edge per fixed tick. A coherent publication
        // may legitimately jump 0 -> 2 when both clicks arrive between ticks;
        // collapsing the whole delta into one RequestAttack silently erased
        // the upward continuation.
        --pendingAttackCommands_;
        const std::uint64_t oldAttackConsumed = lastConsumedAttackSequence_;
        lastConsumedAttackSequence_ = SaturatingAdd(lastConsumedAttackSequence_, 1u);
        MarkCombatTimingConsumed(CombatInputEdgeKind::Attack, oldAttackConsumed,
                                 lastConsumedAttackSequence_);
        if (!SwordDefenseReady())
        {
            RequestSwordDraw(1, false);
            const auto& draw = heldItems_[1].transition;
            if (!queuedDrawAttack_ && draw.active &&
                draw.kind == horde::gameplay::items::HeldItemTransitionKind::Draw)
            {
                queuedDrawAttack_ = true;
                queuedDrawAttackCommandSequence_ = lastConsumedAttackSequence_;
            }
        }
        else if (!playerActionAccepted)
        {
            playerActionAccepted = acceptAttack(lastConsumedAttackSequence_);
        }
    }
    if (pendingParryCommands_ > 0u)
    {
        const std::uint64_t oldParryConsumed = lastConsumedParrySequence_;
        lastConsumedParrySequence_ = SaturatingAdd(lastConsumedParrySequence_, pendingParryCommands_);
        MarkCombatTimingConsumed(CombatInputEdgeKind::Parry, oldParryConsumed,
                                 lastConsumedParrySequence_);
        pendingParryCommands_ = 0u;
        if (!SwordDefenseReady())
        {
            if (!playerActionAccepted)
                RequestSwordDraw(2, false);
            // Consume and discard this edge. A parry pressed before the hand
            // attachment edge cannot become a later, buffered defense.
        }
        else if (parryAvailable && !playerActionAccepted)
        {
            swordCombat_.RequestParry();
            parrySourceCommandSequence_ = lastConsumedParrySequence_;
        }
        swordCombat_.ConsumeGuardPress();
    }

    const auto previousSkeletons = combatSnapshot_.combatants;
    swordHitTargetThisTick_ = EntityId::Invalid;
    swordHitEventThisTick_ = 0;
    swordCombat_.SetSpecialAttacksEnabled(CurrentCombatRules() && config_.specialSkeletonAttacks1_7);
    const auto& lesson=combatTeaching_.Snapshot();
    const bool practice=config_.sequentialPractice1_7 && CurrentCombatRules() && lesson.safePractice && activeEnemyKind_==EnemyKind::Skeleton &&
        !(config_.naturalPracticeRevival1_7 && UsesSkeletonRevival() && lesson.stage==TutorialStage::Ready);
    swordCombat_.SetPracticeLesson(practice,
        lesson.stage==TutorialStage::Parry ? EnemyAttackKind::GuardBreak :
        lesson.stage==TutorialStage::Dodge ? EnemyAttackKind::Unblockable : EnemyAttackKind::Normal);

    combatSnapshot_ = swordCombat_.Update(deltaSeconds,
                                           playerX_,
                                           playerZ_,
                                           playerYawRadians_,
                                           config_.waterfallSkeletonEncounter,
                                           config_.waterfallSkeletonEncounter &&
                                               IsWaterfallSkeletonArena(playerX_, playerZ_),
                                           config_.waterfallSkeletonEncounter);
    if (CurrentCombatRules() && activeEnemyKind_==EnemyKind::Skeleton)
        combatTeaching_.ObserveDodge(combatSnapshot_,playerX_,playerZ_,acceptedDodgeSequence_,
            dodgeProtectionAccepted_ && dodgeRemainingSeconds_>0.f);
    EntityId skeletonDamageSource = EntityId::Invalid;
    EnemyAttackKind incomingAttackKind = EnemyAttackKind::Unblockable;
    if (queuedUpCutCommandSequence_ != 0 &&
        (combatSnapshot_.player.action == PlayerCombatAction::UpwardSliceWindup ||
         combatSnapshot_.player.action == PlayerCombatAction::UpwardSliceActive ||
         combatSnapshot_.player.action == PlayerCombatAction::UpwardSliceRecovery))
    {
        currentCutCommandSequence_ = queuedUpCutCommandSequence_;
        currentCutConsumedTick_ = queuedUpCutConsumedTick_;
        queuedUpCutCommandSequence_ = queuedUpCutConsumedTick_ = 0;
    }
    skeletonIncidentalSpacingSeconds_ = std::max(
        0.0, skeletonIncidentalSpacingSeconds_ - deltaSeconds);
    for (std::size_t index = 0u; index < combatSnapshot_.combatantCount; ++index)
    {
        const SkeletonCombatantSnapshot& previous = previousSkeletons[index];
        const SkeletonCombatantSnapshot& current = combatSnapshot_.combatants[index];
        const EntityId entity = SkeletonEntity(index);
        if (activeEnemyKind_ == EnemyKind::Skeleton &&
            previous.animation != EnemyAnimation::Attack &&
            current.animation == EnemyAnimation::Attack)
        {
            Emit(GameplayEventType::EnemyAttackStarted,
                 entity,
                 EntityId::Player,
                 current.x,
                 current.z);
        }
        if (activeEnemyKind_ == EnemyKind::Skeleton && (current.health < previous.health ||
            (practice && combatSnapshot_.playerContactPulse &&
             combatSnapshot_.playerContactTargetId==static_cast<std::int32_t>(index))))
        {
            swordHitTargetThisTick_ = entity;
            swordHitEventThisTick_ = Emit(GameplayEventType::EnemyHit,
                 EntityId::Player,
                 entity,
                 current.x,
                 current.z);
        }
        if (activeEnemyKind_ == EnemyKind::Skeleton && previous.health > 0 && current.health <= 0)
        {
            Emit(GameplayEventType::EnemyDefeated,
                 EntityId::Player,
                 entity,
                 current.x,
                 current.z);
        }
        if (CurrentCombatRules() && activeEnemyKind_ == EnemyKind::Skeleton &&
            current.action == EnemyCombatAction::AttackWindup &&
            current.attackKind == EnemyAttackKind::GuardBreak &&
            previous.actionTime < CombatTimeline::kSkeletonAttackWindupSeconds - 0.26f &&
            current.actionTime >= CombatTimeline::kSkeletonAttackWindupSeconds - 0.26f)
            Emit(GameplayEventType::ParryPrepareCue, entity, EntityId::Player,
                 current.x, current.z, 0.45f);
        if (current.playerHitPulse)
        {
            skeletonDamageSource = entity;
            incomingAttackKind = current.playerHitKind;
        }
        if (current.parrySuccessPulse)
        {
            if (CurrentCombatRules()) combatTeaching_.ParrySucceeded();
            const std::uint64_t eventSequence = Emit(
                GameplayEventType::PlayerParrySucceeded,
                EntityId::Player,
                entity,
                current.x,
                 current.z);
            combatPresentation_.BeginParrySuccess(eventSequence, tickIndex_, entity);
            LinkCombatTimingSemanticEvent(CombatInputEdgeKind::Parry,
                                         parrySourceCommandSequence_,
                                         eventSequence, tickIndex_);
            parrySourceCommandSequence_ = 0u;
        }
        const bool skeletonWalking = activeEnemyKind_ == EnemyKind::Skeleton &&
                                     current.animation == EnemyAnimation::Walking;
        if (enemyFootsteps_[index].Update(deltaSeconds, skeletonWalking))
        {
            Emit(GameplayEventType::EnemyFootstep,
                 entity,
                 EntityId::Invalid,
                 current.x,
                 current.z);
        }
        const bool incidentalEligible = skeletonIdlePhasesEnabled_ &&
            activeEnemyKind_ == EnemyKind::Skeleton && current.health > 0 &&
            current.action == EnemyCombatAction::Locomotion &&
            current.animation == EnemyAnimation::Idle;
        if (incidentalEligible)
        {
            // Sparse semantic cues share simulation/lifecycle ownership with
            // combat. Idle accumulation never changes walking/contact clocks.
            skeletonIncidentalIdleSeconds_[index] += deltaSeconds;
            if (skeletonIncidentalSpacingSeconds_ <= 0.000001 &&
                skeletonIncidentalIdleSeconds_[index] + 0.000001 >=
                    skeletonIncidentalNextSeconds_[index])
            {
                Emit(GameplayEventType::SkeletonIncidental, entity,
                     EntityId::Invalid, current.x, current.z, 0.30f);
                skeletonIncidentalNextSeconds_[index] =
                    skeletonIncidentalIdleSeconds_[index] + 28.0f;
                skeletonIncidentalSpacingSeconds_ = 6.0f;
            }
        }
    }
    if (!UsesSkeletonRevival() && activeEnemyKind_ == EnemyKind::Skeleton && combatSnapshot_.encounterComplete)
    {
        enemyDirector_.MarkSelectedDead();
    }

    const LichSnapshot previousLich = lichEncounter_.Snapshot();
    const LichPhase previousLichPhase = previousLich.phase;
    if (!previousLich.revealComplete)
    {
        lichAttackEligible_ = false;
        lichRevealAttackSequenceFloor_ = latestAttackSequence_;
    }
    const bool lineOfSight = !IsRouteAudioObstructed(playerX_,
                                                      playerZ_,
                                                      lichEncounter_.Snapshot().x,
                                                      lichEncounter_.Snapshot().z);
    const LichSnapshot& lich = lichEncounter_.Update(
        activeEnemyKind_ == EnemyKind::Lich || IsKeeperRevealing(previousLich.revealPhase) ||
            previousLich.phase == LichPhase::Dead ? deltaSeconds : 0.0f,
        playerX_,
        playerZ_,
        lineOfSight,
        activeEnemyKind_ == EnemyKind::Lich && finaleActive && openingAllowsKeeper,
        torchFailureSnapshot_.phase == TorchFailurePhase::Settled &&
            HasReachedKeeperArrivalThreshold(playerX_, playerZ_));

    if (!previousLich.revealStarted && lich.revealStarted)
    {
        Emit(GameplayEventType::KeeperRevealStarted, EntityId::Lich, EntityId::Player, lich.x, lich.z);
        if(CurrentCombatRules()) {
            dialogue::Context c;c.listener={playerX_,kShowcaseEyeWorldY+PlayerHeightDelta(playerSupport_.worldY)-posture_.drop,playerZ_};
            c.yaw=playerYawRadians_;
            chapterDialogue_.Request(dialogue::Line::KeeperSense,{lich.x,lich.y,lich.z},c);
        }
    }
    if (previousLich.revealPhase == KeeperRevealPhase::Awakening &&
        (lich.revealPhase == KeeperRevealPhase::Warning || lich.revealPhase == KeeperRevealPhase::Ready))
    {
        Emit(GameplayEventType::KeeperWarning, EntityId::Lich, EntityId::Player, lich.x, lich.z);
        if(CurrentCombatRules()) {
            dialogue::Context c;c.listener={playerX_,kShowcaseEyeWorldY+PlayerHeightDelta(playerSupport_.worldY)-posture_.drop,playerZ_};
            c.yaw=playerYawRadians_;
            chapterDialogue_.Request(dialogue::Line::KeeperCloser,{lich.x,lich.y,lich.z},c);
        }
    }
    if (!previousLich.revealComplete && lich.revealComplete)
    {
        lichAttackEligible_ = false;
        lichRevealAttackSequenceFloor_ = latestAttackSequence_;
        Emit(GameplayEventType::KeeperCombatReady, EntityId::Lich, EntityId::Player, lich.x, lich.z);
    }

    if (activeEnemyKind_ == EnemyKind::Lich && lichAttackEligible_ && combatSnapshot_.playerAttackPulse &&
        !IsRouteAudioObstructed(playerX_, playerZ_, lich.x, lich.z) &&
        SwordCombat::IsPlayerTargetInRangeCone(playerX_,
                                                playerZ_,
                                                playerYawRadians_,
                                                lich.x,
                                                lich.z) &&
        lichEncounter_.TryAcceptPlayerHit(playerX_, playerZ_))
    {
        swordHitTargetThisTick_ = EntityId::Lich;
        swordHitEventThisTick_ = Emit(GameplayEventType::EnemyHit,
             EntityId::Player,
             EntityId::Lich,
             lich.x,
             lich.z);
        if (CurrentCombatRules() && lichEncounter_.Snapshot().phase == LichPhase::Repelling)
            BeginKeeperRepel();
        if (lichEncounter_.Snapshot().phase == LichPhase::Dead)
        {
            keeperRepelRemainingSeconds_ = 0.0f;
            Emit(GameplayEventType::LichDefeated,
                 EntityId::Player,
                 EntityId::Lich,
                 lich.x,
                 lich.z);
            if (finaleSequence_.NotifyLichDefeated())
            {
                chestRewardSequence_.BeginUnlockCountdown();
            }
        }
    }
    if (activeEnemyKind_ == EnemyKind::Lich &&
        previousLichPhase != LichPhase::Charging &&
        lichEncounter_.Snapshot().phase == LichPhase::Charging)
    {
        Emit(GameplayEventType::LichChargeStarted,
             EntityId::Lich,
             EntityId::Player,
             lich.x,
             lich.z,
             lich.staffLightStrength);
    }
    if (CurrentCombatRules() && activeEnemyKind_ == EnemyKind::Lich &&
        lichEncounter_.Snapshot().dischargeWarningPulse)
        Emit(GameplayEventType::LichDischargeWarning, EntityId::Lich, EntityId::Player,
             lich.x, lich.z, 0.45f);
    if (activeEnemyKind_ == EnemyKind::Lich && lichEncounter_.Snapshot().damagePulse)
    {
        Emit(GameplayEventType::LichImpact,
             EntityId::Lich,
             EntityId::Player,
             playerX_,
             playerZ_);
    }

    const bool playerDamagePulse =
        (activeEnemyKind_ == EnemyKind::Skeleton && skeletonDamageSource != EntityId::Invalid) ||
        (activeEnemyKind_ == EnemyKind::Lich && lichEncounter_.Snapshot().damagePulse);
    const bool keeperRevealInvulnerable = IsKeeperRevealing(previousLich.revealPhase) ||
        IsKeeperRevealing(lich.revealPhase);
    if (input.damageEnabled && playerDamagePulse && !keeperRevealInvulnerable &&
        !SwordDrawBlocksDefense())
    {
        const bool dodgeProtected = CurrentCombatRules() &&
            DodgeProtectionWindow::Contains(kDodgeDurationSeconds - dodgeRemainingSeconds_,
                dodgeProtectionAccepted_ && dodgeRemainingSeconds_ > 0.0f);
        PlayerDamageResult damageResult = PlayerDamageResult::Ignored;
        CombatContactSample damageSample;
        damageSample.tick = tickIndex_;
        if (dodgeRemainingSeconds_ > 0 && dodgeProtectionAccepted_)
        {
            damageSample.commandSequence = acceptedDodgeSequence_;
            damageSample.consumedTick = acceptedDodgeConsumedTick_;
        }
        damageSample.incomingAttackKind = incomingAttackKind;
        damageSample.phase = combatSnapshot_.player.action;
        damageSample.phaseSeconds = combatSnapshot_.player.actionTime;
        damageSample.target = activeEnemyKind_ == EnemyKind::Skeleton
            ? skeletonDamageSource : EntityId::Lich;
        damageSample.supportWorldY = playerSupport_.worldY;
        damageSample.dodgeElapsedSeconds = dodgeRemainingSeconds_ > 0
            ? kDodgeDurationSeconds - dodgeRemainingSeconds_ : 0;
        if (activeEnemyKind_ == EnemyKind::Lich)
        {
            damageSample.targetX = lich.x;
            damageSample.targetZ = lich.z;
        }
        else
        {
            const auto index = skeletonDamageSource == EntityId::SkeletonA ? 0u : 1u;
            damageSample.targetX = combatSnapshot_.combatants[index].x;
            damageSample.targetZ = combatSnapshot_.combatants[index].z;
        }
        damageSample.outcome = CombatContactOutcome::PostHitProtected;
        const bool frontalGuard = CurrentCombatRules() && input.guardHeld && !guardReleaseRequired_ &&
            combatSnapshot_.player.action == PlayerCombatAction::Guard &&
            activeEnemyKind_ == EnemyKind::Skeleton &&
            SwordCombat::IsPlayerTargetInRangeCone(playerX_, playerZ_, playerYawRadians_,
                damageSample.targetX, damageSample.targetZ);
        if (dodgeProtected)
        {
            damageSample.outcome = CombatContactOutcome::DodgeProtected;
            ++dodgeProtectedHitCount_;
            if (playerVitals_.Snapshot().invulnerabilityRemaining <= 0.00001f)
                combatTeaching_.DodgeSucceeded();
        }
        else if (frontalGuard && incomingAttackKind == EnemyAttackKind::Normal)
        {
            // An actual eligible ordinary contact is blocked, not reduced damage
            // or a practice-suppressed miss. It consumes no health/invulnerability.
            damageSample.outcome = CombatContactOutcome::GuardBlocked;
            damageSample.semanticEventSequence = Emit(GameplayEventType::PlayerGuardBlocked,
                EntityId::Player, damageSample.target, playerX_, playerZ_, 1.0f, 0,
                PlayerEyeWorldY(playerSupport_.worldY) - posture_.drop);
            if (playerVitals_.Snapshot().invulnerabilityRemaining <= 0.00001f)
                combatTeaching_.BlockSucceeded();
        }
        else
        {
            if (frontalGuard && incomingAttackKind == EnemyAttackKind::GuardBreak)
            {
                // End mitigation immediately and require a physical release.
                // Existing release pose blending remains intact; no free parry.
                guardReleaseRequired_ = true;
                swordCombat_.SetGuardHeld(false);
                combatSnapshot_.player = swordCombat_.Snapshot().player;
                damageSample.guardBroken = true;
            }
            if (CurrentCombatRules() && combatTeaching_.Snapshot().safePractice)
            {
                damageSample.outcome = CombatContactOutcome::PracticeMiss;
                combatTeaching_.PracticeMiss();
            }
            else damageResult = playerVitals_.TryApplyDamage(false);
        }
        if (damageResult == PlayerDamageResult::Damaged)
        {
            damageSample.outcome = CombatContactOutcome::DamageAccepted;
            damageSample.semanticEventSequence = Emit(GameplayEventType::PlayerDamaged,
                 activeEnemyKind_ == EnemyKind::Skeleton
                     ? skeletonDamageSource
                     : EntityForEnemy(activeEnemyKind_),
                 EntityId::Player,
                 playerX_,
                 playerZ_);
        }
        if (damageResult == PlayerDamageResult::Killed)
        {
            combatPresentation_.Reset();
            retryCheckpoint_ = activeEnemyKind_ == EnemyKind::Lich ? 9 : 0;
            pendingAttackCommands_ = 0u;
            damageSample.outcome = CombatContactOutcome::DamageAccepted;
            damageSample.semanticEventSequence = Emit(GameplayEventType::PlayerKilled,
                 activeEnemyKind_ == EnemyKind::Skeleton
                     ? skeletonDamageSource
                     : EntityForEnemy(activeEnemyKind_),
                 EntityId::Player,
                 playerX_,
                 playerZ_);
        }
        if (CurrentCombatRules()) combatContactTrace_.Push(damageSample);
    }

    combatTeaching_.ObserveGuardAttack(combatSnapshot_, input.guardHeld && !guardReleaseRequired_,
        playerVitals_.Snapshot().phase != PlayerLifePhase::Alive || !SwordDefenseReady() ||
        dodgeRemainingSeconds_ > 0.0f || playerVitals_.Snapshot().invulnerabilityRemaining > 0.00001f,
        swordHitTargetThisTick_ != EntityId::Invalid);
    combatTeaching_.Update(input.tutorialEnabled,
        input.tutorialSlowdownEnabled, input.paused ||
            playerVitals_.Snapshot().phase != PlayerLifePhase::Alive ||
            IsKeeperRevealing(lichEncounter_.Snapshot().revealPhase),
        combatSnapshot_, lichEncounter_.Snapshot(), activeEnemyKind_, CurrentCombatRules());
    UpdateSkeletonRevival(input, deltaSeconds);
    if (activeEnemyKind_ == EnemyKind::Lich && lichEncounter_.Snapshot().deathAnimationComplete)
    {
        enemyDirector_.MarkSelectedDead();
    }
}

std::uint64_t GameSimulation::Emit(GameplayEventType type,
                                   EntityId source,
                                   EntityId target,
                                   float x,
                                   float z,
                                   float intensity,
                                   std::int32_t payload,
                                   float worldY)
{
    GameplayEvent event;
    event.tickIndex = tickIndex_;
    event.type = type;
    event.source = source;
    event.target = target;
    event.worldX = x;
    event.worldZ = z;
    event.worldY = worldY;
    const auto rescueTorsoOffset=traversal::RescueTorsoOffset(rescueTraversal_.Snapshot());
    event.listenerY = PlayerEyeWorldY(playerSupport_.worldY)+rescueTorsoOffset.y-posture_.drop;
    event.listenerX = playerX_+rescueTorsoOffset.x;
    event.listenerZ = playerZ_+rescueTorsoOffset.z;
    event.listenerYawRadians = playerYawRadians_;
    event.intensity = intensity;
    event.payload = payload;
    const std::uint64_t sequence = events_.NextSequence();
    return events_.Push(event) ? sequence : 0u;
}

bool GameSimulation::UsesFlaskUtility() const
{
    return config_.healingFlask1_7 && config_.flaskUtilityCandidate;
}

bool GameSimulation::PublishFlaskUpgradeReadiness(WorldZoneToken token,
    const healing::FlaskUpgradeReadiness& readiness)
{
    if(!UsesFlaskUtility() || !config_.developmentRescueJourney || token.zone!=WorldZoneId::Lookout ||
       !token.generation || token.generation!=worldRoute_.generation)return false;
    const auto floor=flaskUpgradeWorldGeneration_==token.generation?flaskUpgradeResourceGeneration_:0;
    if((!readiness.resourceGeneration && floor) || readiness.resourceGeneration<floor)return false;
    if(readiness.site) {
        std::string diagnostic;
        if(!readiness.resourceGeneration || !chapterTerrain_ || chapterTerrainGeneration_!=token.generation ||
           !healing::ValidateFlaskUpgradeSite(*readiness.site,diagnostic))return false;
        const auto& p=readiness.site->supportPoint;const auto clue=kWorldRoutePoints[6];
        const auto ground=chapterTerrain_->Query(p[0],p[2]);
        if(std::hypot(p[0]-clue.x,p[2]-clue.z)>4.f || !ground.found || !ground.walkable ||
           std::abs(ground.worldY-p[1])>.001f)return false;
        if(flaskUpgradeWorldGeneration_==token.generation && flaskUpgradeSite_ &&
           *flaskUpgradeSite_!=*readiness.site)return false;
    }
    if(flaskUpgradeWorldGeneration_!=token.generation)flaskUpgradeSite_.reset();
    flaskUpgradeWorldGeneration_=token.generation;
    flaskUpgradeResourceGeneration_=std::max(floor,readiness.resourceGeneration);
    if(readiness.site)flaskUpgradeSite_=readiness.site;
    flaskUpgradeReady_=readiness.site.has_value();
    RefreshSnapshot(lastInput_);return true;
}

bool GameSimulation::FlaskUpgradeEligible(const InputSnapshot& input) const
{
    if(!UsesFlaskUtility() || !flaskUpgradeReady_ || !flaskUpgradeSite_ || flaskUpgradeWorldGeneration_!=worldRoute_.generation ||
       !flaskUpgradeResourceGeneration_ || healingFlask_.Snapshot().resources.upgraded ||
       healingFlask_.Snapshot().action!=healing::FlaskAction::Idle || FlaskUtilityBusy() ||
       !UsesRescueExterior() || worldRoute_.current!=WorldZoneId::Lookout ||
       worldRoute_.readiness[static_cast<std::size_t>(WorldZoneId::Lookout)]!=ZoneReadiness::Ready ||
       !chapterTerrain_ || chapterTerrainGeneration_!=worldRoute_.generation || !playerSupport_.grounded ||
       input.paused || playerVitals_.Snapshot().phase!=PlayerLifePhase::Alive || input.guardHeld ||
       pendingAttackCommands_ || pendingParryCommands_ || pendingDodgeCommands_ ||
       pendingDrinkFlaskCommands_ || pendingRestCommands_ || queuedDrawAttack_ ||
       heldItems_[1].transition.active || combatSnapshot_.player.action!=PlayerCombatAction::Idle ||
       combatSnapshot_.attackerIndex>=0 || dodgeRemainingSeconds_>0 || posture_.Active() ||
       rescueTraversal_.IsActive() || rescueMovementSuppressedThisTick_ || staticDetailLease_.resourceGeneration ||
       pendingCampaignRestore_ || input.hasAuthoritativePlayerPose || chapterDialogue_.State().line!=dialogue::Line::None)return false;
    const auto& p=flaskUpgradeSite_->supportPoint;
    const float dx=p[0]-playerX_,dz=p[2]-playerZ_,dy=p[1]-playerSupport_.worldY;
    const float horizontal=std::hypot(dx,dz);
    const float yaw=FiniteOr(input.yawRadians,playerYawRadians_);
    if(std::hypot(horizontal,dy)>1.5f || std::abs(dy)>.35f ||
       (horizontal>.0001f && (dx*std::sin(yaw)-dz*std::cos(yaw))<.5f*horizontal))return false;
    return chapterTerrain_->NonWalkableVolumeClear(playerX_,playerZ_,p[0],p[2],
        std::min(p[1],playerSupport_.worldY)+.1f,std::max(p[1],playerSupport_.worldY)+.8f,.03f);
}

bool GameSimulation::TryFlaskUpgradeInteraction()
{
    return FlaskUpgradeEligible(lastInput_) && healingFlask_.TryUpgrade();
}

bool GameSimulation::FlaskUtilityBusy() const
{
    return UsesFlaskUtility() && flaskHandReturn_.Snapshot().phase != items::UtilityHandPhase::Idle;
}

void GameSimulation::CancelFlaskUtility()
{
    if (FlaskUtilityBusy()) flaskHandReturn_.Cancel();
}

void GameSimulation::ResetFlaskUtility()
{
    flaskHandReturn_.Reset();
    flaskEquipmentLease_.Reset();
}

void GameSimulation::PrepareFlaskUtility(const InputSnapshot& input, const bool competingIntent)
{
    if (!UsesFlaskUtility()) return;
    auto& sword = heldItems_[1];
    flaskEquipmentLease_.Observe(sword);
    if (FlaskUtilityBusy())
    {
        if (!flaskEquipmentLease_.AllowsUtilityProgress(sword))
        {
            // A foreign transition is never adopted, interrupted or made ready.
            healingFlask_.Cancel();
            ResetFlaskUtility();
            return;
        }
        if (healingFlask_.Snapshot().action != healing::FlaskAction::Drinking)
            flaskHandReturn_.Cancel();
        if (flaskHandReturn_.EquipmentReleaseReady() &&
            !flaskEquipmentLease_.RequestReturn(sword, tickIndex_, true))
        {
            healingFlask_.Cancel();
            ResetFlaskUtility();
        }
        return;
    }
    const bool drink = pendingDrinkFlaskCommands_ > 0;
    const bool rest = pendingRestCommands_ > 0;
    if (!drink || rest || competingIntent || queuedDrawAttack_ ||
        healingFlask_.Snapshot().action != healing::FlaskAction::Idle) return;
    const auto context = FlaskContextFor(input, false, false);
    if (!context.drinkEligible) return;
    // Admission is atomic. Probe the token/counter before publishing Stow; a
    // failed medical/action admission cannot leave a partially owned sword.
    auto proposedSword = sword;
    auto proposedLease = flaskEquipmentLease_;
    auto proposedHand = flaskHandReturn_;
    if (!proposedLease.Begin(proposedSword, tickIndex_) || !proposedHand.Begin() ||
        !healingFlask_.BeginDrink(context)) return;
    sword = proposedSword;
    flaskEquipmentLease_ = proposedLease;
    flaskHandReturn_ = proposedHand;
    lastConsumedDrinkFlaskSequence_ = std::max(lastConsumedDrinkFlaskSequence_, latestDrinkFlaskSequence_);
    pendingDrinkFlaskCommands_ = 0;
}

void GameSimulation::AdvanceFlaskUtility(const float gameplaySeconds)
{
    if (!FlaskUtilityBusy()) return;
    flaskEquipmentLease_.Observe(heldItems_[1]);
    if (!flaskEquipmentLease_.AllowsUtilityProgress(heldItems_[1]))
    {
        healingFlask_.Cancel();
        ResetFlaskUtility();
        return;
    }
    // Using is synchronized only from the medical owner's post-damage result.
    // Only a cancelled return consumes this same bounded gameplay delta here.
    flaskHandReturn_.Step(std::min(double(gameplaySeconds), healing::HealingFlask::kMaximumStepSeconds));
    if (flaskHandReturn_.Snapshot().cancelled &&
        flaskHandReturn_.EquipmentReleaseReady() && flaskEquipmentLease_.ReturnedFor(heldItems_[1]))
        ResetFlaskUtility();
}

void GameSimulation::DiscardUtilityCombatCommands()
{
    ClearQueuedDrawAttack();
    parrySourceCommandSequence_ = 0;
    lastConsumedAttackSequence_ = std::max(lastConsumedAttackSequence_, latestAttackSequence_);
    lastConsumedParrySequence_ = std::max(lastConsumedParrySequence_, latestParrySequence_);
    pendingAttackCommands_ = pendingParryCommands_ = 0;
    // Keep dodge scheduling and ordinary movement live. Attack/parry presses
    // during the occupied return cannot become delayed free actions afterwards.
    std::uint32_t retained = 0;
    for (std::uint32_t i=0; i<scheduledCombatEdgeCount_; ++i)
        if (scheduledCombatEdges_[i].edge.kind == CombatInputEdgeKind::Dodge)
            scheduledCombatEdges_[retained++] = scheduledCombatEdges_[i];
    std::fill(scheduledCombatEdges_.begin()+retained, scheduledCombatEdges_.end(), ScheduledCombatEdge{});
    scheduledCombatEdgeCount_ = retained;
    snapshot_.combatInputTiming.scheduledEdgeCount = retained;
    for (unsigned i=0; i<2; ++i) {
        overflowCombatCommandCounts_[i] = 0;
        overflowCombatTargetTicks_[i] = 0;
    }
    for (std::uint32_t i=0; i<snapshot_.combatInputTiming.traceCount; ++i) {
        const auto index=(snapshot_.combatInputTiming.nextTraceIndex+
            static_cast<std::uint32_t>(kCombatInputTimingTraceCapacity)-snapshot_.combatInputTiming.traceCount+i)%
            static_cast<std::uint32_t>(kCombatInputTimingTraceCapacity);
        auto& trace=snapshot_.combatInputTiming.traces[index];
        if (trace.kind != CombatInputEdgeKind::Dodge && trace.status == CombatInputTimingStatus::Scheduled)
            trace.status = CombatInputTimingStatus::Discarded;
    }
}

void GameSimulation::DiscardFlaskRequests()
{
    CancelFlaskUtility();
    healingFlask_.Cancel();
    lastConsumedDrinkFlaskSequence_=std::max(lastConsumedDrinkFlaskSequence_,latestDrinkFlaskSequence_);
    lastConsumedRestSequence_=std::max(lastConsumedRestSequence_,latestRestSequence_);
    pendingDrinkFlaskCommands_=pendingRestCommands_=0;
    snapshot_.healingFlask=healingFlask_.Snapshot();
    snapshot_.flaskUtilityCandidate=UsesFlaskUtility();
    snapshot_.flaskHandReturn=flaskHandReturn_.Snapshot();
    snapshot_.lastConsumedDrinkFlaskSequence=lastConsumedDrinkFlaskSequence_;
    snapshot_.lastConsumedRestSequence=lastConsumedRestSequence_;
    snapshot_.flaskDrinkEligible=false;snapshot_.flaskRestAnchor=0;
}

bool GameSimulation::FlaskCompetingIntent(const InputSnapshot& input) const
{
    return input.paused || std::abs(input.moveForward)>.0001f || std::abs(input.moveStrafe)>.0001f ||
        input.guardHeld || pendingAttackCommands_ || pendingParryCommands_ || pendingDodgeCommands_ ||
        pendingInteractCommands_ || pendingToggleHeldLightPoseCommands_ ||
        pendingRouteResetCommands_ || pendingRetryCommands_;
}

bool GameSimulation::AtEarnedBellwetherRestSite() const
{
    return campaignBoundary_ && campaignBoundary_->id==campaign::CheckpointId::BellwetherTavern &&
        campaignBoundary_->dialogue.tavernConversationLinesResolved==dialogue::kTavernConversation.size() &&
        traversal::IsOnBellwetherTavernRoomFloor(playerX_,playerSupport_.worldY,playerZ_);
}

std::optional<campaign::CheckpointId> GameSimulation::EligibleFlaskRestAnchor() const
{
    if(!config_.healingFlask1_7 || !config_.developmentRescueJourney || !chapterTerrain_)return std::nullopt;
    const auto endpoint=kWorldRoutePoints.back();
    if(!rescueTraversal_.Snapshot().exteriorSide)return std::nullopt;
    const auto tavern=campaign::CheckpointId::BellwetherTavern;
    if(AtEarnedBellwetherRestSite() &&
       healing::FlaskRestReachClear(*chapterTerrain_,{playerX_,playerSupport_.worldY,playerZ_},
           campaign::kBellwetherCheckpointPosition) &&
       BuildCampaignCheckpoint(tavern,true,true))return tavern;
    for(const auto id:{campaign::CheckpointId::SafeExit,campaign::CheckpointId::ForestEndpoint}) {
        auto anchor=traversal::kExteriorLanding;
        if(id==campaign::CheckpointId::ForestEndpoint) {
            const auto support=traversal::ChapterExteriorSupport(chapterTerrain_.get(),endpoint.x,endpoint.z);
            if(!support.grounded)continue;
            anchor={endpoint.x,support.worldY,endpoint.z};
        }
        const auto centre=healing::FlaskRestBasinCentre(anchor,id==campaign::CheckpointId::ForestEndpoint);
        if(!healing::FlaskRestReachClear(*chapterTerrain_,{playerX_,playerSupport_.worldY,playerZ_},centre))continue;
        // Keep all earned story/contact predicates and canonical saved spawn;
        // only the action's physical reach follows the visible furniture.
        if(BuildCampaignCheckpoint(id,true,true))return id;
    }
    return std::nullopt;
}

std::uint32_t GameSimulation::NearbyFlaskRestAnchor() const
{
    if(!config_.healingFlask1_7 || !chapterTerrain_ || !campaignBoundary_ ||
       chapterTerrainGeneration_!=worldRoute_.generation || !playerSupport_.grounded ||
       rescueTraversal_.IsActive() || pendingCampaignRestore_ ||
       playerVitals_.Snapshot().phase!=PlayerLifePhase::Alive)return 0;
    // A latched campaign record proves the story was actually earned. Do not
    // rerun usable-now checks here: walking/guarding must not erase discovery.
    const bool exterior=rescueTraversal_.Snapshot().exteriorSide;
    const auto hearth=campaign::kBellwetherCheckpointPosition;
    const auto tavern=campaign::CheckpointId::BellwetherTavern;
    if(exterior && AtEarnedBellwetherRestSite() &&
       worldRoute_.readiness[static_cast<std::size_t>(campaign::Destination(tavern))]==ZoneReadiness::Ready &&
       std::hypot(playerX_-hearth.x,playerZ_-hearth.z)<=3.f)
        return static_cast<std::uint32_t>(tavern);
    for(const auto id:{campaign::CheckpointId::SafeExit,campaign::CheckpointId::ForestEndpoint}) {
        if(!exterior || !rescueTraversal_.Snapshot().firstAscentCompleted ||
           (id==campaign::CheckpointId::ForestEndpoint &&
            (campaignBoundary_->contentRevision<2 || !campaign::CompletedForestProgress(chapterDialogue_.ExportProgress()))) ||
           worldRoute_.readiness[static_cast<std::size_t>(campaign::Destination(id))]!=ZoneReadiness::Ready)continue;
        auto p=traversal::kExteriorLanding;
        if(id==campaign::CheckpointId::ForestEndpoint) {
            const auto end=kWorldRoutePoints.back();const auto ground=chapterTerrain_->Query(end.x,end.z);
            if(!ground.found || !ground.walkable)continue;
            p={end.x,ground.worldY,end.z};
        }
        p=healing::FlaskRestBasinCentre(p,id==campaign::CheckpointId::ForestEndpoint);
        if(std::hypot(playerX_-p.x,playerZ_-p.z)<=3.f &&
           std::abs(playerSupport_.worldY-p.y)<=.35f)return static_cast<std::uint32_t>(id);
    }
    return 0;
}

void GameSimulation::RefreshFlaskGuidance(const InputSnapshot& input)
{
    snapshot_.flaskNearbyRestAnchor=NearbyFlaskRestAnchor();
    if(snapshot_.flaskRestAnchor)snapshot_.flaskNearbyRestAnchor=snapshot_.flaskRestAnchor;
    using healing::FlaskHint;
    const auto& flask=healingFlask_.Snapshot();
    const auto context=FlaskContextFor(input,false,false);
    snapshot_.flaskHint=flask.action==healing::FlaskAction::Drinking?FlaskHint::Drinking:
        flask.action==healing::FlaskAction::Resting?FlaskHint::Resting:
        FlaskUtilityBusy()?FlaskHint::Returning:
        tickIndex_<flaskInterruptedUntilTick_?FlaskHint::Interrupted:
        flask.resources.charges==0?FlaskHint::Empty:
        context.healthHalfUnits>=6?FlaskHint::FullHealth:
        !context.drinkEligible?FlaskHint::StandStill:FlaskHint::Ready;
}

healing::FlaskContext GameSimulation::FlaskContextFor(const InputSnapshot& input,
                                                    bool cancel,bool acceptedDamage) const
{
    const auto& health=playerVitals_.Snapshot();
    const bool ready=!config_.developmentWorldRoute && !config_.developmentRescueJourney && !config_.authoredChapterTerrain?
        true:chapterTerrain_ && chapterTerrainGeneration_==worldRoute_.generation &&
             worldRoute_.readiness[static_cast<std::size_t>(worldRoute_.current)]==ZoneReadiness::Ready;
    const bool available=config_.healingFlask1_7 && !input.paused && health.phase==PlayerLifePhase::Alive &&
        ready && playerSupport_.grounded && !rescueTraversal_.IsActive() && !rescueMovementSuppressedThisTick_ &&
        !staticDetailLease_.resourceGeneration && !pendingCampaignRestore_ &&
        !IsKeeperRevealing(lichEncounter_.Snapshot().revealPhase);
    const bool stationary=std::abs(input.moveForward)<=.0001f && std::abs(input.moveStrafe)<=.0001f &&
        playerMovementSpeed_<=.0001f && snapshot_.playerTravelledThisTick<=.0001f;
    const bool utilityBusy=FlaskUtilityBusy();
    const bool equipmentFree=utilityBusy ? flaskEquipmentLease_.AllowsUtilityProgress(heldItems_[1]) :
        !heldItems_[1].transition.active;
    const bool freeHands=combatSnapshot_.player.action==PlayerCombatAction::Idle &&
        dodgeRemainingSeconds_<=0.0f && !input.guardHeld && !queuedDrawAttack_ && equipmentFree &&
        (!utilityBusy || flaskHandReturn_.Snapshot().phase==items::UtilityHandPhase::Using);
    const bool drink=available && stationary && freeHands;
    const bool fight=combatSnapshot_.attackerIndex>=0 || lichEncounter_.Snapshot().phase==LichPhase::Charging;
    return {health.vitality*2-(health.halfHeart?1:0),drink,
        drink && !fight && completedRestGeneration_!=UINT64_MAX &&
        chapterDialogue_.State().line==dialogue::Line::None && EligibleFlaskRestAnchor().has_value(),
        cancel,acceptedDamage};
}

void GameSimulation::StepHealingFlask(const InputSnapshot& input,float gameplaySeconds,
                                     bool competingIntent,int healthBeforeEncounter)
{
    if(!config_.healingFlask1_7 || input.paused){
        DiscardFlaskRequests();
        snapshot_.healingFlask=healingFlask_.Snapshot();
        snapshot_.lastConsumedDrinkFlaskSequence=lastConsumedDrinkFlaskSequence_;
        snapshot_.lastConsumedRestSequence=lastConsumedRestSequence_;
        snapshot_.flaskDrinkEligible=false;snapshot_.flaskRestAnchor=0;
        return;
    }
    const auto& health=playerVitals_.Snapshot();
    const int currentHealth=health.vitality*2-(health.halfHeart?1:0);
    auto context=FlaskContextFor(input,competingIntent,currentHealth<healthBeforeEncounter);
    const auto before=healingFlask_.Snapshot();
    auto proposedHand=flaskHandReturn_;
    const bool utilityDrink=UsesFlaskUtility() && before.action==healing::FlaskAction::Drinking;
    if(utilityDrink) {
        const double next=std::min(healing::HealingFlask::kDrinkSeconds,
            before.elapsedSeconds+std::min(double(gameplaySeconds),healing::HealingFlask::kMaximumStepSeconds));
        const bool clockMatches=flaskHandReturn_.Snapshot().phase==items::UtilityHandPhase::Using &&
            !flaskHandReturn_.Snapshot().cancelled &&
            flaskHandReturn_.Snapshot().usingElapsedSeconds==before.elapsedSeconds;
        const bool finalReady=next+1e-9<healing::HealingFlask::kDrinkSeconds ||
            flaskEquipmentLease_.ReturnedFor(heldItems_[1]);
        if(!clockMatches || !finalReady || !proposedHand.SynchronizeUsing(next))context.drinkEligible=false;
    }
    const bool drink=pendingDrinkFlaskCommands_>0,rest=pendingRestCommands_>0;
    lastConsumedDrinkFlaskSequence_=std::max(lastConsumedDrinkFlaskSequence_,latestDrinkFlaskSequence_);
    lastConsumedRestSequence_=std::max(lastConsumedRestSequence_,latestRestSequence_);
    pendingDrinkFlaskCommands_=pendingRestCommands_=0;
    // Exactly one fresh displayed action can begin. Never reinterpret Rest.
    if(drink!=rest) {
        if(drink) {
            if(!UsesFlaskUtility())(void)healingFlask_.BeginDrink(context);
        }
        else (void)healingFlask_.BeginRest(context);
    }
    const auto completion=healingFlask_.Step(gameplaySeconds,context);
    if(before.action!=healing::FlaskAction::Idle && !completion.completed &&
       healingFlask_.Snapshot().action==healing::FlaskAction::Idle)
        flaskInterruptedUntilTick_=tickIndex_+180;
    if(utilityDrink) {
        if(completion.completed) {
            flaskHandReturn_=proposedHand;
            ResetFlaskUtility();
        }
        else if(healingFlask_.Snapshot().action==healing::FlaskAction::Drinking)
            flaskHandReturn_=proposedHand;
        else CancelFlaskUtility();
    }
    if(completion.completed) {
        if(completion.healHalfUnits>0)(void)playerVitals_.TryHealHalfUnits(completion.healHalfUnits);
        flaskCompletionTick_=tickIndex_;
        if(completion.action==healing::FlaskAction::Resting && completedRestGeneration_!=UINT64_MAX)
            ++completedRestGeneration_;
    }
    snapshot_.healingFlask=healingFlask_.Snapshot();
    snapshot_.flaskUtilityCandidate=UsesFlaskUtility();
    snapshot_.flaskHandReturn=flaskHandReturn_.Snapshot();
    snapshot_.playerVitals=playerVitals_.Snapshot();
    snapshot_.lastConsumedDrinkFlaskSequence=lastConsumedDrinkFlaskSequence_;
    snapshot_.lastConsumedRestSequence=lastConsumedRestSequence_;
    snapshot_.flaskCompletionTick=flaskCompletionTick_;
    snapshot_.campaignRetryRequestGeneration=campaignRetryRequestGeneration_;
    snapshot_.completedRestGeneration=completedRestGeneration_;
    snapshot_.flaskDrinkEligible=context.drinkEligible && !FlaskUtilityBusy() &&
        snapshot_.playerVitals.vitality*2-(snapshot_.playerVitals.halfHeart?1:0)<6 &&
        snapshot_.healingFlask.resources.charges>0;
    const auto anchor=context.restEligible?EligibleFlaskRestAnchor():std::nullopt;
    snapshot_.flaskRestAnchor=anchor?static_cast<std::uint32_t>(*anchor):0u;
    RefreshFlaskGuidance(input);
}

void GameSimulation::RefreshSnapshot(const InputSnapshot& input)
{
    snapshot_.chapterDialogue=chapterDialogue_.State();
    snapshot_.tavernKeeper=IsBellwetherTavernKeeperReady() && chapterTerrain_ &&
        chapterTerrainGeneration_==worldRoute_.generation ? tavernKeeper_.Pose() : std::nullopt;
    const auto chapterContext=ChapterInteractionContext(input.paused);
    const bool currentExterior=chapterContext.exterior && chapterTerrainGeneration_==worldRoute_.generation;
    snapshot_.recordKeeper=currentExterior && IsBellwetherResidentReady(traversal::kRecordKeeperResident) ? recordKeeper_ : std::nullopt;
    snapshot_.artificer=currentExterior && IsBellwetherResidentReady(traversal::kArtificerResident) ? artificer_ : std::nullopt;
    snapshot_.salvager=currentExterior && IsBellwetherResidentReady(traversal::kSalvagerResident) ? salvager_ : std::nullopt;
    snapshot_.relicDealer=currentExterior && IsBellwetherResidentReady(traversal::kRelicDealerResident) ? relicDealer_ : std::nullopt;
    snapshot_.millTallyAction=CurrentMillTallyAction(chapterContext);
    snapshot_.roadSilverInCache=config_.bellwetherTrade && treasurePurse_.CanCollectOrdinarySilver();
    snapshot_.ordinarySilverAction=CurrentOrdinarySilverAction(chapterContext);
    snapshot_.relicDealerTradeAvailable=snapshot_.ordinarySilverAction==campaign::OrdinarySilverAction::None &&
        chapterDialogue_.CanStartRelicDealer(chapterContext);
    snapshot_.salvagerAction=CurrentSalvagerAction(chapterContext);
    snapshot_.shorePracticeStage=shorePracticeStage_;
    snapshot_.shorePracticeBreathTicksRemaining=shorePracticeBreathTicksRemaining_;
    snapshot_.salvagerShorePracticeCompleted=salvagerShorePracticeCompleted_;
    // Services can be advertised while their residents are outside the loaded lanes.
    snapshot_.millServiceAvailable=config_.bellwetherCombinedResidents ||
        config_.bellwetherSpecialist==bellwether::Specialist::Artificer;
    snapshot_.shorePracticeServiceAvailable=config_.bellwetherCombinedResidents ||
        config_.bellwetherSpecialist==bellwether::Specialist::Salvager;
    snapshot_.recordKeeperAction=RecordKeeperAction(chapterContext);
    snapshot_.treasurePurse=treasurePurse_;
    snapshot_.tavernConversationAvailable=snapshot_.tavernKeeper &&
        chapterDialogue_.CanStartTavernConversation(chapterContext);
    snapshot_.kitTreasureTalkAvailable=chapterDialogue_.CanAskKitAboutTreasure(chapterContext);
    snapshot_.tavernDirectionsAvailable=chapterDialogue_.CanShowTavernDirections(chapterContext);
    snapshot_.kitCompassOwned=kitCompassOwned_;
    snapshot_.kitCompassHandoffNotice=kitCompassHandoffNoticeSeconds_>0.0f;
    const float facingYaw=std::isfinite(input.yawRadians) ? input.yawRadians : chapterContext.yaw;
    snapshot_.localReadingTarget=CurrentLocalReading(chapterContext,facingYaw);
    openLocalReading_=bellwether::StepLocalReading(snapshot_.localReadingTarget,openLocalReading_,false);
    snapshot_.openLocalReading=openLocalReading_;
    snapshot_.tavernLanternFittingAvailable=CanBuyLanternFitting(chapterContext);
    snapshot_.tavernLanternAvailable=chapterDialogue_.CanOfferTavernLantern(chapterContext);
    snapshot_.waysideArchive=waysideArchive_;
    snapshot_.waysideArchiveAction=WaysideArchiveAction(chapterContext);
    snapshot_.millPreparation=millPreparation_;
    snapshot_.millAction=CurrentMillAction(chapterContext);
    snapshot_.millLeakTestPhase=millLeakTestPhase_;
    snapshot_.millDriveTesting=millDriveTurnSeconds_.has_value();
    snapshot_.millDriveAngleRadians=bellwether::kMillDriveTestRadians *
        (millDriveTurnSeconds_ ? *millDriveTurnSeconds_/bellwether::kMillDriveTestSeconds :
         bellwether::MillProgress(millPreparation_)>=bellwether::MillProgress(bellwether::MillPreparation::GearingVerified) ? 1.f : 0.f);
    snapshot_.millWaterwheelAngleRadians=millWaterwheelAngleRadians_;
    snapshot_.stockHeadPoses=stockIdle_.Poses();
    snapshot_.tavernDoor=tavernDoor_;
    snapshot_.tavernDoorAction=TavernDoorAction(chapterContext);
    snapshot_.gardenGrateTalkAvailable=chapterDialogue_.CanStartGardenGrateTalk(chapterContext);
    snapshot_.privyRag=privyRagState_;
    snapshot_.privyRagAction=CurrentPrivyRagAction(chapterContext);
    snapshot_.residentGreeting=dialogue::Line::None;
    if(!snapshot_.HasChapterInteractPrompt() && !snapshot_.tavernLanternAvailable)
        snapshot_.residentGreeting=chapterDialogue_.AvailableGreeting(chapterContext);
    snapshot_.dialogueBedGain=config_.developmentRescueJourney &&
        playerVitals_.Snapshot().phase==PlayerLifePhase::Alive ? dialogueDucking_.Gain():1.f;
    snapshot_.chapterCompanion=chapterCompanion_.State();
    if (config_.developmentRescueJourney && config_.authoredChapterTerrain &&
        rescueTraversal_.Snapshot().exteriorSide) {
        const bool settled = snapshot_.chapterCompanion.bellwetherArrival ==
            dialogue::BellwetherArrivalStage::Seated;
        snapshot_.villageDaylight = traversal::AdvanceBellwetherDaylight(
            snapshot_.villageDaylight,playerX_,playerZ_,settled);
    }
    snapshot_.tickIndex = tickIndex_;
    snapshot_.combatContactTrace = combatContactTrace_;
    snapshot_.enemyHitParticles = enemyHitParticles_;
    snapshot_.inputPublicationSequence = inputPublicationSequence_;
    snapshot_.inputMoveForward = input.moveForward;
    snapshot_.inputMoveStrafe = input.moveStrafe;
    snapshot_.lastConsumedAttackSequence = lastConsumedAttackSequence_;
    snapshot_.lastConsumedParrySequence = lastConsumedParrySequence_;
    snapshot_.lastConsumedDodgeSequence = lastConsumedDodgeSequence_;
    snapshot_.lastConsumedRouteResetSequence = lastConsumedRouteResetSequence_;
    snapshot_.lastConsumedRetrySequence = lastConsumedRetrySequence_;
    snapshot_.lastConsumedInteractSequence = lastConsumedInteractSequence_;
    snapshot_.lastConsumedToggleHeldLightPoseSequence =
        lastConsumedToggleHeldLightPoseSequence_;
    snapshot_.lastConsumedRunToggleSequence = lastConsumedRunToggleSequence_;
    snapshot_.lastConsumedClearRunIntentSequence = lastConsumedClearRunIntentSequence_;
    snapshot_.developmentWorldRoute=config_.developmentWorldRoute;
    snapshot_.stagedWorldPreparation=stagedWorldPreparation_;
    snapshot_.worldRoute=worldRoute_;
    snapshot_.staticDetailLease=staticDetailLease_;
    snapshot_.playerSupportSurface=playerSupport_.surface;
    snapshot_.playerSupportWorldY = playerSupport_.worldY;
    snapshot_.playerHeightDelta = PlayerHeightDelta(playerSupport_.worldY);
    snapshot_.playerSupportId = playerSupport_.id;
    snapshot_.playerGrounded = playerSupport_.grounded;
    snapshot_.playerSupportGeneration = config_.developmentWorldRoute ? worldRoute_.generation : supportGeneration_;
    snapshot_.developmentSupportFixture = config_.developmentSupportFixture;
    snapshot_.playerX = playerX_;
    snapshot_.playerZ = playerZ_;
    snapshot_.playerYawRadians = playerYawRadians_;
    snapshot_.playerPitchRadians = playerPitchRadians_;
    snapshot_.movementForward = FiniteOr(input.moveForward, 0.0f);
    snapshot_.movementStrafe = FiniteOr(input.moveStrafe, 0.0f);
    snapshot_.playerMovementSpeedMetresPerSecond = playerMovementSpeed_;
    snapshot_.walkTime = walkTime_;
    snapshot_.walkAmount = walkVisualAmount_;
    snapshot_.torchLightStrength = std::clamp(FiniteOr(input.torchLightStrength, 1.8f), 0.65f, 2.4f);
    snapshot_.dodgeActive = dodgeRemainingSeconds_ > 0.0f;
    snapshot_.dodgeElapsedSeconds = snapshot_.dodgeActive
        ? kDodgeDurationSeconds - dodgeRemainingSeconds_ : 0.0f;
    snapshot_.modernCombatRules = CurrentCombatRules();
    snapshot_.dodgeInvulnerable = CurrentCombatRules() && DodgeProtectionWindow::Contains(
        snapshot_.dodgeElapsedSeconds, dodgeProtectionAccepted_ && snapshot_.dodgeActive);
    snapshot_.acceptedDodgeSequence = acceptedDodgeSequence_;
    snapshot_.dodgeProtectedHitCount = dodgeProtectedHitCount_;
    snapshot_.combatTeaching = combatTeaching_.Snapshot();
    snapshot_.combatTeaching.cardToken = combatTeachingCardGeneration_ == snapshot_.combatTeaching.generation &&
        !snapshot_.combatTeaching.exitPending ? combatTeachingCardToken_ : 0u;
    snapshot_.combatTeaching.lessonSuppressed = !SwordDefenseReady();
    snapshot_.combatTeaching.naturalContinuation = config_.naturalPracticeRevival1_7 && UsesSkeletonRevival();
    snapshot_.combatTeaching.continuationPhase = static_cast<std::uint8_t>(skeletonRevival_.Snapshot().phase);
    snapshot_.combatTeaching.liveFightNotice = snapshot_.combatTeaching.naturalContinuation &&
        skeletonRevival_.Snapshot().phase == SkeletonRevivalPhase::Live &&
        skeletonRevival_.Snapshot().phaseSeconds < 6.f && activeEnemyKind_ == EnemyKind::Skeleton &&
        !rescueTraversal_.Snapshot().exteriorSide &&
        playerVitals_.Snapshot().phase == PlayerLifePhase::Alive;
    snapshot_.skeletonRevival = UsesSkeletonRevival() ? skeletonRevival_.Snapshot() : SkeletonRevivalSnapshot{};
    snapshot_.skeletonRevivalPresentationReady = UsesSkeletonRevival() && skeletonRevivalPresentationReady_;
    snapshot_.skeletonRevivalVisualReady = UsesSkeletonRevival() && skeletonRevivalVisualReady_;
    snapshot_.skeletonRevivalDeadDurationSeconds = UsesSkeletonRevival() ? skeletonRevivalDeadDurationSeconds_ : 0.f;
    snapshot_.skeletonRevivalStandDurationSeconds = UsesSkeletonRevival() ? skeletonRevivalStandDurationSeconds_ : 0.f;
    const auto recovery=FlaskContextFor(input,false,false);
    snapshot_.flaskDrinkEligible=recovery.drinkEligible && recovery.healthHalfUnits<6 &&
        healingFlask_.Snapshot().resources.charges>0;
    const auto rest=recovery.restEligible?EligibleFlaskRestAnchor():std::nullopt;
    snapshot_.flaskRestAnchor=rest?static_cast<std::uint32_t>(*rest):0u;
    RefreshFlaskGuidance(input);
    // Recompute from the phases just advanced on this authoritative tick, not
    // the pre-step teaching cue. Readability survives disabled/completed lessons.
    snapshot_.combatTeaching.attackReadability = EvaluateAttackReadability(
        combatSnapshot_, lichEncounter_.Snapshot(), activeEnemyKind_,
        CurrentCombatRules() && !input.paused &&
            playerVitals_.Snapshot().phase == PlayerLifePhase::Alive);
    snapshot_.keeperRepelRemainingSeconds = keeperRepelRemainingSeconds_;
    snapshot_.keeperRepelTravelledMetres = keeperRepelTravelledMetres_;
    snapshot_.gameplayTimeScale = gameplayTimeScale_;
    snapshot_.runActive = runActive_;
    snapshot_.runToggleActive = runToggleActive_;
    snapshot_.playerCrouchDropMetres=posture_.drop;
    snapshot_.crouchActive=posture_.Active();snapshot_.crouchStandingBlocked=posture_.standingBlocked;
    snapshot_.lastConsumedCrouchToggleSequence=lastConsumedCrouchToggleSequence_;
    snapshot_.lastConsumedClearCrouchIntentSequence=lastConsumedClearCrouchIntentSequence_;
    snapshot_.dodgeCooldownRemainingSeconds = dodgeCooldownRemainingSeconds_;
    snapshot_.zone = QueryShowcaseZone(playerX_, playerZ_);
    snapshot_.activeEnemyKind = activeEnemyKind_;
    snapshot_.skeletonEnemyCount = combatSnapshot_.combatantCount;
    snapshot_.activeSkeletonCount = combatSnapshot_.aliveCount;
    snapshot_.skeletonAttackerId = combatSnapshot_.attackerIndex >= 0
        ? SkeletonEntity(static_cast<std::size_t>(combatSnapshot_.attackerIndex))
        : EntityId::Invalid;
    snapshot_.openingEncounterComplete = OpeningEncounterComplete();
    for (std::size_t index = 0u; index < combatSnapshot_.combatants.size(); ++index)
    {
        const SkeletonCombatantSnapshot& source = combatSnapshot_.combatants[index];
        SkeletonEnemySnapshot& target = snapshot_.skeletonEnemies[index];
        target.id = SkeletonEntity(index);
        target.x = source.x;
        target.z = source.z;
        target.facingRadians = source.facingRadians;
        target.animationTime = source.animationTime;
        target.idlePhaseSeconds = skeletonIdlePhasesEnabled_ && !revivedIdlePhaseZero_ && index == 1u ? 0.73f : 0.0f;
        target.damageFlash = source.damageFlash;
        target.health = source.health;
        target.animation = source.animation;
        target.action = source.action;
        target.reaction = source.reaction;
        target.actionTime = source.actionTime;
        target.reactionTime = source.reactionTime;
        target.dead = source.health <= 0;
        target.playerHitPulse = source.playerHitPulse;
        target.parrySuccessPulse = source.parrySuccessPulse;
        target.attackKind = source.attackKind;
        target.playerHitKind = source.playerHitKind;
        target.forceCurrentCombatPose = CurrentCombatRules() &&
            ((source.action != EnemyCombatAction::Locomotion && source.action != EnemyCombatAction::Dead) ||
             combatSnapshot_.player.action == PlayerCombatAction::SwingActive ||
             combatSnapshot_.player.action == PlayerCombatAction::UpwardSliceActive);
    }
    snapshot_.activeEnemyId = EntityForEnemy(activeEnemyKind_);
    if (activeEnemyKind_ == EnemyKind::Skeleton)
    {
        if (snapshot_.skeletonAttackerId != EntityId::Invalid)
        {
            snapshot_.activeEnemyId = snapshot_.skeletonAttackerId;
        }
        else if (snapshot_.skeletonEnemies[0].dead && !snapshot_.skeletonEnemies[1].dead)
        {
            snapshot_.activeEnemyId = EntityId::SkeletonB;
        }
    }
    snapshot_.retryCheckpoint = retryCheckpoint_;
    snapshot_.retryGeneration = retryGeneration_;
    snapshot_.paused = input.paused;
    snapshot_.playerAlive = playerVitals_.Snapshot().phase == PlayerLifePhase::Alive;
    snapshot_.finaleComplete = !config_.developmentRescueJourney && finaleSequence_.Snapshot().endingPhase ==
        horde::gameplay::interactions::FinaleEndingPhase::Complete;
    snapshot_.interaction = interactionState_;
    snapshot_.chestReward = chestRewardSequence_.Snapshot();
    snapshot_.chestPrompt = chestRewardSequence_.QueryPrompt({
        playerX_, playerZ_, playerYawRadians_});
    snapshot_.finale = finaleSequence_.Snapshot();
    snapshot_.lanternPendulum = lanternPendulum_.Snapshot();
    snapshot_.rewardLanternWorldFromHinge = RescueLanternHinge();
    snapshot_.torchFailure = torchFailureSnapshot_;
    snapshot_.waterContact = waterContact_.Snapshot();
    snapshot_.heldItems = heldItems_;
    snapshot_.swordSheathHoldProgress=swordSheathHold_.Progress();
    snapshot_.swordIntentionallyStowed=swordIntentionallyStowed_ && !heldItems_[1].transition.active &&
        heldItems_[1].parentMode==items::HeldItemParentMode::BodyStow;
    snapshot_.automaticSwordDrawBlocksDefense = SwordDrawBlocksDefense();
    snapshot_.heldItemKinematics = heldItemFixedStepState_.kinematics;
    snapshot_.playerAnimation = playerAnimationState_.Snapshot();
    snapshot_.playerAnimation.crouchPelvisDropMetres=posture_.drop;
    snapshot_.heldLight = heldItemFixedStepState_.light;
    snapshot_.enemyRoster = enemyDirector_.Snapshot();
    snapshot_.swordCombat = combatSnapshot_;
    snapshot_.playerCombat = combatSnapshot_.player;
    snapshot_.combatPresentation = combatPresentation_.Snapshot();
    snapshot_.combatInputTiming.inputHistoryOverwriteCount = input.combatEdgeHistory.overwriteCount;
    std::uint64_t scheduledCombatCount = scheduledCombatEdgeCount_;
    for (const std::uint64_t count : overflowCombatCommandCounts_)
        scheduledCombatCount = SaturatingAdd(scheduledCombatCount, count);
    snapshot_.combatInputTiming.scheduledEdgeCount = static_cast<std::uint32_t>(
        std::min<std::uint64_t>(scheduledCombatCount, UINT32_MAX));
    snapshot_.lich = lichEncounter_.Snapshot();
    snapshot_.lich.finaleSkylightOpenProgress = snapshot_.finale.skylightOpenProgress;
    snapshot_.lich.finaleDawnRevealProgress = snapshot_.finale.dawnRevealProgress;
    snapshot_.lich.finaleEndingPhase = static_cast<FinaleEndingPhase>(
        snapshot_.finale.endingPhase);
    snapshot_.playerVitals = playerVitals_.Snapshot();
    snapshot_.healingFlaskEnabled=config_.healingFlask1_7;
    snapshot_.flaskUtilityCandidate=UsesFlaskUtility();
    snapshot_.flaskHandReturn=flaskHandReturn_.Snapshot();
    snapshot_.healingFlask=healingFlask_.Snapshot();
    snapshot_.lastConsumedDrinkFlaskSequence=lastConsumedDrinkFlaskSequence_;
    snapshot_.lastConsumedRestSequence=lastConsumedRestSequence_;
    snapshot_.flaskCompletionTick=flaskCompletionTick_;
    snapshot_.campaignRetryRequestGeneration=campaignRetryRequestGeneration_;
    snapshot_.completedRestGeneration=completedRestGeneration_;
    snapshot_.fireEmitters = fireEmitters_;
    snapshot_.fireEmitterCount = kUndergroundFireEmitterCount;
    // Bellwether and the tomb torches occupy different zones. Keep the shared
    // renderer's fixed upload capacity and publish only the current roster.
    if (bellwetherFireReady_) {
        const auto exteriorLamp=effects::SelectBellwetherExteriorLamp(playerX_,playerZ_);
        snapshot_.fireEmitters = {fireEmitters_[0],bellwetherFireEmitters_[0],bellwetherFireEmitters_[1],
                                  bellwetherFireEmitters_[exteriorLamp]};
        const auto torso=traversal::RescueTorsoOffset(rescueTraversal_.Snapshot());
        const float eyeX=playerX_+torso.x, eyeZ=playerZ_+torso.z;
        auto worldFires=std::span{snapshot_.fireEmitters}.subspan<1>();
        effects::IncludeNearbyWorldFire(worldFires,bellwetherFireEmitters_[8],eyeX,eyeZ);
        // A nearby fixture can take the slot of a distant indoor flame. Keep
        // the held light and the primary street lamp on the way to the door.
        struct LocalLamp { std::size_t index; float radius; };
        constexpr std::array localLamps{
            LocalLamp{effects::kSquareWaymarkerLampRosterIndex,9.f},
            LocalLamp{effects::kWorkingSquareLampRosterIndex,13.f},
            LocalLamp{effects::kBellwetherPorchLampRosterIndex,20.f},
            LocalLamp{effects::kTavernWindowLampRosterIndex,6.f},
            LocalLamp{effects::kStorePackingLampRosterIndex,8.f},
        };
        for(const auto& lamp:localLamps) {
            const auto& candidate=bellwetherFireEmitters_[lamp.index];
            if(candidate.stableId!=worldFires.back().stableId)
                effects::IncludeNearbyWorldFire(worldFires.first<2>(),candidate,eyeX,eyeZ,lamp.radius);
        }
        if(nearbyRoomFire_)
            effects::IncludeNearbyWorldFire(worldFires.first<2>(),*nearbyRoomFire_,eyeX,eyeZ);
        snapshot_.fireEmitterCount = snapshot_.fireEmitters.size();
    }
    snapshot_.flaskUpgrade={};
    if(UsesFlaskUtility() && flaskUpgradeReady_ && flaskUpgradeSite_ && flaskUpgradeWorldGeneration_==worldRoute_.generation &&
       flaskUpgradeResourceGeneration_ && chapterTerrain_ && chapterTerrainGeneration_==worldRoute_.generation &&
       !healingFlask_.Snapshot().resources.upgraded) {
        snapshot_.flaskUpgrade={flaskUpgradeSite_,flaskUpgradeWorldGeneration_,flaskUpgradeResourceGeneration_,
            FlaskUpgradeEligible(input)};
    }
    snapshot_.playerMountProfile = config_.playerMountProfile;
    snapshot_.fixedStepAccumulatorSeconds = fixedStepRunner_.AccumulatorSeconds();
    snapshot_.catchUpOverrunCount = fixedStepRunner_.OverrunCount();
    snapshot_.queuedEventCount = events_.Size();
    snapshot_.eventQueueHighWaterMark = events_.HighWaterMark();
    snapshot_.eventQueueOverflowCount = events_.OverflowCount();
    PublishRescueSnapshot();
    // Derive after all death/traversal/capture overrides. No new gameplay clock,
    // accepted command or save state: cancellation uses the existing accepted
    // transient flag, so a timer left suspended by traversal cannot resurrect it.
    snapshot_.playerAnimation.dodge = {};
    if (CurrentCombatRules() && dodgeProtectionAccepted_ && snapshot_.dodgeActive &&
            snapshot_.playerAlive && !snapshot_.paused && !snapshot_.crouchActive &&
            !snapshot_.rescue.equipmentStowed && !rescueMovementSuppressedThisTick_ &&
            !input.hasAuthoritativePlayerPose && !IsKeeperRevealing(snapshot_.lich.revealPhase))
    {
        const auto lowerBody = EvaluateLowerBodyPose(snapshot_.walkTime, snapshot_.walkAmount);
        snapshot_.playerAnimation.dodge = animation::EvaluatePlayerDodgePresentation(true,
            snapshot_.dodgeElapsedSeconds, kDodgeDurationSeconds,
            dodgeDirectionX_, dodgeDirectionZ_, snapshot_.playerYawRadians,
            lowerBody.torsoTwistRadians);
    }
    // Snapshot-derived presentation only, after all state/capture overrides.
    // No second clock, incoming-damage pulse, renderer roster or lesson cue
    // may choose this source or restart its authoritative windup.
    snapshot_.attackWarning = BuildAttackWarningPresentation(
        snapshot_.swordCombat, snapshot_.lich, snapshot_.activeEnemyKind,
        snapshot_.skeletonAttackerId,
        snapshot_.modernCombatRules && snapshot_.playerAlive && !snapshot_.paused);
}

} // namespace horde::gameplay::simulation

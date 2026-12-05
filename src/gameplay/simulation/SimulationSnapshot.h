#pragma once

#include "gameplay/campaign/TreasurePurse.h"

#include "gameplay/dialogue/TavernKeeperPlacement.h"
#include "gameplay/dialogue/RecordKeeperPlacement.h"
#include "gameplay/effects/WaterContact.h"
#include "gameplay/dialogue/ChapterDialogue.h"
#include "gameplay/dialogue/CompanionRouteFixture.h"
#include "gameplay/simulation/DevelopmentSupportFixture.h"
#include "gameplay/simulation/DevelopmentWorldRoute.h"
#include "gameplay/simulation/StaticDetailLease.h"
#include "gameplay/traversal/DevelopmentRescueJourney.h"
#include "gameplay/traversal/BellwetherMill.h"
#include "gameplay/traversal/BellwetherPrivy.h"
#include "gameplay/traversal/BellwetherStock.h"
#include "gameplay/traversal/BellwetherSalvager.h"
#include "gameplay/traversal/BellwetherWaymarker.h"
#include "gameplay/traversal/BellwetherWestRoute.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "gameplay/ShowcaseGameplay.h"
#include "gameplay/healing/HealingFlask.h"
#include "gameplay/healing/FlaskUpgradeSite.h"
#include "gameplay/SwordCombat.h"
#include "gameplay/effects/FireEmitterState.h"
#include "gameplay/animation/PlayerAnimationState.h"
#include "gameplay/items/HeldItemState.h"
#include "gameplay/items/UtilityHandReturn.h"
#include "gameplay/items/HeldItemKinematics.h"
#include "gameplay/interactions/ChestRewardSequence.h"
#include "gameplay/interactions/FinaleSequence.h"
#include "gameplay/interactions/InteractionState.h"
#include "gameplay/items/LanternPendulum.h"
#include "gameplay/simulation/CombatPresentation.h"
#include "gameplay/simulation/CombatTeaching.h"
#include "gameplay/simulation/AttackWarningPresentation.h"
#include "gameplay/simulation/SkeletonRevivalBridge.h"
#include "gameplay/simulation/CombatContactTrace.h"
#include "gameplay/effects/EnemyHitParticles.h"
#include "gameplay/simulation/CombatInputTiming.h"
#include "gameplay/simulation/GameplayEvent.h"
#include "gameplay/traversal/WaysideArchive.h"
#include "gameplay/traversal/BellwetherTavernDoor.h"

namespace horde::gameplay::simulation
{

inline constexpr std::size_t kSkeletonEnemyCapacity = 2u;

enum class SpeakerBearing : std::uint8_t { Ahead, Left, Right, Behind };

struct SkeletonEnemySnapshot
{
    EntityId id = EntityId::Invalid;
    float x = 0.0f;
    float z = -4.65f;
    float facingRadians = 0.0f;
    float animationTime = 0.0f;
    // Presentation-only idle sample offset; combat/action clocks stay exact.
    float idlePhaseSeconds = 0.0f;
    float damageFlash = 0.0f;
    std::int32_t health = 1;
    EnemyAnimation animation = EnemyAnimation::Walking;
    EnemyCombatAction action = EnemyCombatAction::Locomotion;
    CombatReaction reaction = CombatReaction::None;
    float actionTime = 0.0f;
    float reactionTime = 0.0f;
    bool dead = false;
    bool playerHitPulse = false;
    bool parrySuccessPulse = false;
    EnemyAttackKind attackKind = EnemyAttackKind::Normal;
    EnemyAttackKind playerHitKind = EnemyAttackKind::Normal;
    // Contact/readability proofs must skin the exact published combat pose.
    // Ordinary locomotion and frozen evidence retain the existing 30Hz policy.
    bool forceCurrentCombatPose = false;
    float worldY = horde::gameplay::kRouteFloorWorldY;
};

struct SimulationSnapshot
{
    horde::gameplay::dialogue::Snapshot chapterDialogue{};
    bool tavernConversationAvailable=false;
    bool kitTreasureTalkAvailable=false;
    bool tavernDirectionsAvailable=false;
    // Kit's compass is persistent campaign ownership; the notice is a short
    // simulation-owned presentation pulse after an actual handoff.
    bool kitCompassOwned=false;
    bool kitCompassHandoffNotice=false;
    bellwether::LocalReading localReadingTarget=bellwether::LocalReading::None;
    bellwether::LocalReading openLocalReading=bellwether::LocalReading::None;
    bool tavernLanternFittingAvailable=false;
    bool tavernLanternAvailable=false;
    dialogue::RecordKeeperAction recordKeeperAction=dialogue::RecordKeeperAction::None;
    campaign::TreasurePurse treasurePurse{};
    bellwether::WaysideArchive waysideArchive;
    bellwether::ArchiveAction waysideArchiveAction=bellwether::ArchiveAction::None;
    bellwether::MillPreparation millPreparation{};
    bellwether::MillAction millAction{};
    bellwether::MillLeakTestPhase millLeakTestPhase{};
    bool millDriveTesting=false;
    float millDriveAngleRadians=0.f;
    // Continuous waterwheel presentation, driven by the shared active fixed step.
    float millWaterwheelAngleRadians=0.f;
    bellwether::StockHeadPoses stockHeadPoses{};
    bellwether::ShorePracticeStage shorePracticeStage{};
    bellwether::SalvagerAction salvagerAction{};
    std::uint16_t shorePracticeBreathTicksRemaining=0;
    bool salvagerShorePracticeCompleted=false;
    bool millServiceAvailable=false;
    bool shorePracticeServiceAvailable=false;
    bool relicDealerTradeAvailable=false;
    bool roadSilverInCache=false;
    campaign::OrdinarySilverAction ordinarySilverAction{};
    campaign::MillTallyAction millTallyAction{};
    float villageDaylight = 0.f;
    bellwether::TavernDoor tavernDoor;
    bellwether::DoorAction tavernDoorAction=bellwether::DoorAction::None;
    bool gardenGrateTalkAvailable=false;
    dialogue::Line residentGreeting=dialogue::Line::None;
    bellwether::PrivyRagState privyRag=bellwether::PrivyRagState::Available;
    bellwether::PrivyRagAction privyRagAction=bellwether::PrivyRagAction::None;
    [[nodiscard]] bool HasChapterInteractPrompt() const {
        return residentGreeting!=dialogue::Line::None || tavernConversationAvailable || kitTreasureTalkAvailable || tavernDirectionsAvailable ||
            localReadingTarget!=bellwether::LocalReading::None || tavernLanternFittingAvailable ||
            recordKeeperAction!=dialogue::RecordKeeperAction::None || waysideArchiveAction!=bellwether::ArchiveAction::None ||
            tavernDoorAction!=bellwether::DoorAction::None || millAction!=bellwether::MillAction::None ||
            salvagerAction!=bellwether::SalvagerAction::None || relicDealerTradeAvailable ||
            ordinarySilverAction!=campaign::OrdinarySilverAction::None ||
            millTallyAction!=campaign::MillTallyAction::None ||
            gardenGrateTalkAvailable || privyRagAction!=bellwether::PrivyRagAction::None;
    }
    std::optional<horde::gameplay::dialogue::TavernKeeperPose> tavernKeeper;
    std::optional<dialogue::RecordKeeperPose> recordKeeper;
    std::optional<bellwether::ArtificerPose> artificer;
    std::optional<bellwether::SalvagerPose> salvager;
    std::optional<bellwether::RelicDealerPose> relicDealer;
    // Transient shared presentation multiplier, never a saved user setting.
    float dialogueBedGain=1.f;
    horde::gameplay::dialogue::CompanionSnapshot chapterCompanion{};
    std::uint64_t tickIndex = 0;
    CombatContactTraceSnapshot combatContactTrace{};
    horde::gameplay::effects::EnemyHitParticles enemyHitParticles{};
    std::uint64_t inputPublicationSequence = 0;
    // Diagnostic observation of the coherent publication consumed by this
    // snapshot, including zero-tick and pause synchronization frames.
    float inputMoveForward = 0.0f;
    float inputMoveStrafe = 0.0f;
    std::uint64_t lastConsumedAttackSequence = 0;
    std::uint64_t lastConsumedParrySequence = 0;
    std::uint64_t lastConsumedDodgeSequence = 0;
    std::uint64_t lastConsumedRouteResetSequence = 0;
    std::uint64_t lastConsumedRetrySequence = 0;
    std::uint64_t lastConsumedInteractSequence = 0;
    std::uint64_t lastConsumedToggleHeldLightPoseSequence = 0;
    std::uint64_t lastConsumedRunToggleSequence = 0;
    std::uint64_t lastConsumedClearRunIntentSequence = 0;

    bool developmentWorldRoute = false;
    bool stagedWorldPreparation = false;
    WorldRouteState worldRoute{};
    StaticDetailLease staticDetailLease{};
    bool developmentRescueJourney = false;
    horde::gameplay::traversal::RescueTraversalSnapshot rescue{};
    horde::gameplay::traversal::RescuePrompt rescuePrompt = horde::gameplay::traversal::RescuePrompt::None;
    SupportSurface playerSupportSurface = SupportSurface::Stone;
    float playerSupportWorldY = horde::gameplay::kRouteFloorWorldY;
    float playerHeightDelta = 0.0f;
    PlayerSupportId playerSupportId = PlayerSupportId::RouteFloor;
    bool playerGrounded = true;
    bool developmentSupportFixture = false;
    std::uint64_t playerSupportGeneration = 1u;
    float playerX = 0.0f;
    float playerZ = 1.85f;
    float playerYawRadians = 0.0f;
    float playerPitchRadians = -0.05f;
    [[nodiscard]] SpeakerBearing HearthKitBearing() const {
        if (!tavernConversationAvailable) return SpeakerBearing::Ahead;
        const float dx = chapterCompanion.x - playerX;
        const float dz = chapterCompanion.z - playerZ;
        const float sinYaw = std::sin(playerYawRadians);
        const float cosYaw = std::cos(playerYawRadians);
        const float forward = dx * sinYaw - dz * cosYaw;
        const float right = dx * cosYaw + dz * sinYaw;
        // Within 20 degrees of the centre line, say only "Talk to Kit".
        // The same narrow cone to the rear avoids ambiguous left/right cues.
        constexpr float tan20Degrees = 0.36397023f;
        if (std::abs(right) <= std::abs(forward) * tan20Degrees)
            return forward < 0.f ? SpeakerBearing::Behind : SpeakerBearing::Ahead;
        return right < 0.f ? SpeakerBearing::Left : SpeakerBearing::Right;
    }
    float playerTravelledThisTick = 0.0f;
    float movementForward = 0.0f;
    float movementStrafe = 0.0f;
    float playerMovementSpeedMetresPerSecond = 0.0f;
    float walkTime = 0.0f;
    float walkAmount = 0.0f;
    float torchLightStrength = 1.8f;
    float dodgeCooldownRemainingSeconds = 0.0f;
    bool dodgeActive = false;
    bool dodgeInvulnerable = false;
    bool modernCombatRules = false;
    float dodgeElapsedSeconds = 0.0f;
    std::uint64_t acceptedDodgeSequence = 0u;
    std::uint64_t dodgeProtectedHitCount = 0u;
    CombatTeachingSnapshot combatTeaching{};
    AttackWarningPresentation attackWarning{};
    SkeletonRevivalSnapshot skeletonRevival{};
    bool skeletonRevivalPresentationReady = false;
    bool skeletonRevivalVisualReady = false; // Current clip can render a frozen rise while audio reloads.
    float skeletonRevivalDeadDurationSeconds = 0.0f;
    float skeletonRevivalStandDurationSeconds = 0.0f;
    float keeperRepelRemainingSeconds = 0.0f;
    float keeperRepelTravelledMetres = 0.0f;
    float gameplayTimeScale = 1.0f;
    bool runActive = false;
    bool runToggleActive = false;
    float playerCrouchDropMetres=0;
    bool crouchActive=false,crouchStandingBlocked=false;
    std::uint64_t lastConsumedCrouchToggleSequence=0,lastConsumedClearCrouchIntentSequence=0;

    ShowcaseZone zone = ShowcaseZone::Opening;
    EnemyKind activeEnemyKind = EnemyKind::Skeleton;
    EntityId activeEnemyId = EntityId::SkeletonA;
    std::array<SkeletonEnemySnapshot, kSkeletonEnemyCapacity> skeletonEnemies{};
    std::size_t skeletonEnemyCount = kSkeletonEnemyCapacity;
    std::size_t activeSkeletonCount = kSkeletonEnemyCapacity;
    EntityId skeletonAttackerId = EntityId::Invalid;
    bool openingEncounterComplete = false;
    std::int32_t retryCheckpoint = 0;
    std::uint32_t retryGeneration = 0;
    bool paused = false;
    bool playerAlive = true;
    bool finaleComplete = false;

    horde::gameplay::interactions::InteractionState interaction{};
    horde::gameplay::interactions::ChestRewardSnapshot chestReward{};
    horde::gameplay::interactions::ChestRewardPrompt chestPrompt =
        horde::gameplay::interactions::ChestRewardPrompt::None;
    horde::gameplay::interactions::FinaleSequenceSnapshot finale{};
    horde::gameplay::interactions::LanternPendulumSnapshot lanternPendulum{};
    horde::gameplay::items::HeldItemTransform rewardLanternWorldFromHinge{};

    TorchFailureSnapshot torchFailure{};
    horde::gameplay::effects::WaterContactSnapshot waterContact{};
    float swordSheathHoldProgress=0;
    bool swordIntentionallyStowed=false;
    horde::gameplay::items::HeldItemStates heldItems =
        horde::gameplay::items::MakeDefaultHeldItemStates();
    horde::gameplay::items::HeldItemKinematicsState heldItemKinematics{};
    horde::gameplay::animation::PlayerAnimationSnapshot playerAnimation{};
    horde::gameplay::items::HeldLightState heldLight{};
    EnemyRosterSnapshot enemyRoster{};
    CombatSnapshot swordCombat{};
    PlayerCombatSnapshot playerCombat{};
    CombatPresentationSnapshot combatPresentation{};
    CombatInputTimingSnapshot combatInputTiming{};
    LichSnapshot lich{};
    PlayerVitalsSnapshot playerVitals{};
    bool healingFlaskEnabled = false;
    healing::FlaskSnapshot healingFlask{};
    healing::FlaskUpgradeSnapshot flaskUpgrade{};
    bool flaskUtilityCandidate = false;
    items::UtilityHandReturnSnapshot flaskHandReturn{};
    bool flaskDrinkEligible = false;
    // Zero means unavailable; otherwise the existing earned checkpoint ID.
    std::uint32_t flaskRestAnchor = 0;
    // Discovery is independent of usable-now. Only a previously earned, nearby
    // boundary on this side/height can advertise its basin while moving.
    std::uint32_t flaskNearbyRestAnchor = 0;
    healing::FlaskHint flaskHint = healing::FlaskHint::Ready;
    std::uint64_t lastConsumedDrinkFlaskSequence = 0,lastConsumedRestSequence = 0;
    std::uint64_t flaskCompletionTick = 0;
    // Owner handoffs, not persisted progress or filesystem acknowledgements.
    std::uint64_t campaignRetryRequestGeneration = 0,completedRestGeneration = 0;

    std::array<horde::gameplay::effects::FireEmitterState,
               horde::gameplay::effects::kFireEmitterCapacity> fireEmitters{};
    std::size_t fireEmitterCount = 0u;

    std::uint32_t simulationTicksThisFrame = 0;
    double fixedStepAccumulatorSeconds = 0.0;
    std::uint64_t catchUpOverrunCount = 0;
    std::size_t queuedEventCount = 0;
    std::size_t eventQueueHighWaterMark = 0;
    std::uint64_t eventQueueOverflowCount = 0;
    std::size_t eventsEmittedThisTick = 0;
    std::size_t eventsEmittedThisFrame = 0;
    horde::gameplay::items::PlayerMountProfile playerMountProfile =
        horde::gameplay::items::PlayerMountProfile::LegacyViewRelative;
    // True only during the automatic pre-encounter draw's temporary defense lockout.
    bool automaticSwordDrawBlocksDefense = false;

    // A reminder of the existing manual proof, never a completion or input event.
    bool NeedsRaiseLanternPrompt() const
    {
        using namespace horde::gameplay::interactions;
        if(tavernLanternAvailable)
            return interaction.heldLightKind==HeldLightKind::RewardLantern && interaction.heldLightPose==HeldLightPose::Low;
        return chapterDialogue.waitingForRaise && !chapterDialogue.proofAccepted &&
            developmentRescueJourney && rescue.phase == horde::gameplay::traversal::Phase::UpperSafe &&
            interaction.heldLightKind == HeldLightKind::RewardLantern &&
            interaction.heldLightPose == HeldLightPose::Low;
    }

    horde::gameplay::interactions::FinaleEndingPhase EndingPhaseForUi() const
    {
        return developmentRescueJourney
            ? horde::gameplay::interactions::FinaleEndingPhase::Inactive
            : finale.endingPhase;
    }
};

} // namespace horde::gameplay::simulation

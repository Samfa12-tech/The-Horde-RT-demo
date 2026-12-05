#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include "gameplay/campaign/CampaignCheckpoint.h"

#include "gameplay/ShowcaseGameplay.h"
#include "gameplay/SpatialAudio.h"
#include "gameplay/DryFootstepFeedback.h"
#include "gameplay/SwordCombat.h"
#include "gameplay/effects/FireEmitterState.h"
#include "gameplay/effects/WaterContact.h"
#include "gameplay/animation/PlayerAnimationState.h"
#include "gameplay/items/HeldItemState.h"
#include "gameplay/items/UtilityEquipmentLease.h"
#include "gameplay/items/UtilityHandReturn.h"
#include "gameplay/items/HeldItemKinematics.h"
#include "gameplay/interactions/ChestRewardSequence.h"
#include "gameplay/interactions/FinaleSequence.h"
#include "gameplay/interactions/InteractionState.h"
#include "gameplay/items/LanternPendulum.h"
#include "gameplay/simulation/CombatPresentation.h"
#include "gameplay/simulation/AttackHoldToSheath.h"
#include "gameplay/simulation/CombatInputTiming.h"
#include "gameplay/simulation/FixedStepRunner.h"
#include "gameplay/simulation/CharacterPosture.h"
#include "gameplay/simulation/GameplayEvent.h"
#include "gameplay/simulation/InputSnapshot.h"
#include "gameplay/simulation/SimulationSnapshot.h"
#include "gameplay/simulation/ForestBirdAmbience.h"
#include "gameplay/simulation/ChapterLocalAmbience.h"
#include "gameplay/dialogue/ResidentYaw.h"
#include "audio/DialogueDucking.h"
#include "gameplay/simulation/DevelopmentSupportFixture.h"
#include "gameplay/simulation/DevelopmentWorldRoute.h"
#include "gameplay/simulation/TriangleSupportSurface.h"
#include "gameplay/traversal/DevelopmentRescueJourney.h"
#include "gameplay/traversal/BellwetherResidentRoster.h"
#include "gameplay/traversal/BellwetherPrivy.h"

namespace horde::gameplay::validation
{
class MotionEvidenceScenario;
}

namespace horde::gameplay::simulation { class GameSimulation; }
namespace horde::gameplay
{
struct DevelopmentCheckpoint;
struct DevelopmentCheckpointStageEvidence;
struct DevelopmentCheckpointStepFixedObservation;
bool StageDevelopmentCheckpointSimulation(simulation::GameSimulation&,
    const DevelopmentCheckpoint&, DevelopmentCheckpointStageEvidence*,
    const DevelopmentCheckpointStepFixedObservation*);
}

namespace horde::gameplay::simulation
{

struct GameSimulationConfig
{
    float playerStartX = 0.0f;
    float playerStartZ = 1.85f;
    float playerStartYawRadians = 0.0f;
    float playerStartPitchRadians = 0.0f;
    float movementSpeedMetresPerSecond = 1.9f;
    horde::gameplay::items::PlayerMountProfile playerMountProfile =
        horde::gameplay::items::PlayerMountProfile::LegacyViewRelative;
    // Historical fixtures remain ready-handed. Applications opt into the
    // shared BodyStow transition and repaired anatomical hand pose below.
    bool swordStartsStowed = false;
    bool waterfallSkeletonEncounter = false;
    bool developmentSupportFixture = false;
    bool developmentWorldRoute = false;
    bool developmentRescueJourney = false;
    bool authoredChapterTerrain = false; // Live applications; historical route fixtures stay explicit.
    // Current development gameplay; legacy constructor/capture fixtures retain
    // their authored rules unless the live application profile selects this.
    bool combatFoundation1_7 = false;
    // Historical fixtures remain explicit; the live profile pairs specials with RT warnings.
    bool specialSkeletonAttacks1_7 = false;
    bool sequentialPractice1_7 = false; // Explicit historical fixtures retain their lesson rules.
    // Remains explicit until the authored clip/private cue package is admitted.
    bool skeletonRevival1_7 = false;
    bool naturalPracticeRevival1_7 = false; // Private admitted application: protected kills, automatic revival handoff.
    // Shared chapter presentation; historical constructor fixtures stay explicit.
    bool companionTurnStart = false;
    // Diagnostic owner slice only. UI/hand/save admission is still separate.
    bool healingFlask1_7 = false;
    // Explicit source/native integration trial; normal platform callers stay OFF.
    bool flaskUtilityCandidate = false;
    // Set by the scene profile when the placed tavern keeper is admitted.
    bool bellwetherTavernKeeperAdmitted = false;
    bellwether::Specialist bellwetherSpecialist = bellwether::Specialist::None;
    // Private combined campaign: the owner publishes current GPU-ready residents.
    bool bellwetherCombinedResidents = false;
    bool bellwetherTrade = false;
    // Package admission affects the presentation envelope only.
    dialogue::RecordedVoiceLines bellwetherRecordedVoiceLines{};
};

// Keep the historical constructor configuration available for deterministic
// legacy fixtures. Applications select the accepted profile, waterfall guards,
// and shared stowed-start/draw-on-encounter behavior.
inline constexpr GameSimulationConfig ProductionGameSimulationConfig()
{
    GameSimulationConfig config;
    config.playerMountProfile = horde::gameplay::items::PlayerMountProfile::AnatomicalBody;
    config.waterfallSkeletonEncounter = true;
    config.swordStartsStowed = true;
    config.combatFoundation1_7 = true;
    config.specialSkeletonAttacks1_7 = true;
    config.sequentialPractice1_7 = true;
    // Authored stationary departures; routine bends retain legacy walking.
    config.companionTurnStart = true;
    return config;
}

enum class PausedInputPolicy
{
    DiscardAllCommands,
    PreserveWorldCommands,
};

class GameSimulation
{
public:
    explicit GameSimulation(GameSimulationConfig config = {});

    // Supply the current logical render-view aspect from the surface owner.
    // Call on the simulation owner thread before advancing fixed steps.
    void SetPresentationAspect(float logicalViewAspect);
    // Owner-thread asset receipt; missing/recreated presentation freezes a rise.
    // It does not enable the feature or award gameplay/checkpoint progress.
    bool ConfigureSkeletonRevivalPresentation(std::uint64_t resourceGeneration,
        float deadDurationSeconds, float standDurationSeconds, bool ready = true, bool visualReady = false);

    std::uint32_t AdvanceFrame(const InputSnapshot& input,
                               double frameDeltaSeconds,
                               std::uint64_t inputPublicationSequence = 0u,
                               std::uint64_t ownerAdvanceSteadyNs = 0u);
    void StepFixed(const InputSnapshot& input,
                   float fixedDeltaSeconds = static_cast<float>(FixedStepRunner::kFixedDeltaSeconds),
                   std::uint64_t inputPublicationSequence = 0u);
    // Owner-thread barrier: real lifecycle transitions discard every stale edge.
    // Ordinary menu transitions may retain explicit reset/retry commands for
    // the owner to apply, while still discarding all combat/interaction edges.
    void SynchronizePausedInput(const InputSnapshot& input,
                                std::uint64_t inputPublicationSequence = 0u,
                                PausedInputPolicy policy = PausedInputPolicy::DiscardAllCommands);

    // Owner-thread development control; invalidates previous support immediately.
    void SetDevelopmentSupportFixture(bool enabled, std::uint64_t generation);
    void SetDevelopmentWorldRoute(bool enabled, bool stagedPreparation = false);
    void SetDevelopmentRescueJourney(bool enabled, bool authoredTerrain = false);
    // Live play is deliberately distinct from historical frozen checkpoint imports.
    void StartLiveDevelopmentRescueJourney(bool authoredTerrain = false);
    bool PublishChapterTerrain(WorldZoneToken token, std::shared_ptr<const TriangleSupportSurface> terrain);
    bool PublishWorldZoneReadiness(WorldZoneToken token, ZoneReadiness readiness);
    // Owner-thread receipt of the residents whose GPU assets are currently ready.
    // Changes only the immutable snapshot and never advances or saves gameplay.
    bool PublishBellwetherResidents(traversal::ResidentMask residents);
    // Current owner receipt only; never awards progress. Empty receipts
    // withdraw presentation; stale world/resource responses reject.
    bool PublishFlaskUpgradeReadiness(WorldZoneToken token,const healing::FlaskUpgradeReadiness& readiness);
    bool HoldStaticDetailLease(const StaticDetailLease& lease);
    bool ReleaseStaticDetailLease(std::uint64_t resourceGeneration);
    void InvalidateWorldZoneReadiness();
    void ResetRoute();
    void RetryEncounter();
    bool ApplyShowcaseCheckpoint(std::int32_t checkpointId, bool countAsRetry = false);
    void BeginCombatPractice(EnemyKind encounter);
    void ImportRewardCheckpoint(
        const horde::gameplay::interactions::ChestRewardSnapshot& chestReward,
        const horde::gameplay::interactions::InteractionState& interaction,
        const horde::gameplay::interactions::FinaleSequenceSnapshot& finale,
        const horde::gameplay::interactions::LanternPendulumSnapshot* pendulum = nullptr);
    void ResetTiming();
    void ClearEvents();
    // Render-owner confirmation after a successful matching Showcase present.
    // A CPU pose, upload or dispatch alone cannot acknowledge the reunion.
    bool AcknowledgeChapterPresentation(std::uint64_t simulationTick,
        std::uint64_t dialogueGeneration);

    // Logical-only owner-thread API. Begin leaves live gameplay untouched.
    // Commit consumes actual destination readiness and current input floors;
    // it waits paused for a newer neutral publication rebased to the saved
    // yaw/pitch (sequence zero is the direct-host stepping convention).
    // No storage or platform calls occur.
    std::optional<campaign::Checkpoint> CaptureCampaignCheckpoint(campaign::CheckpointId id) const;
    // Separate milestone policy: only canonical authored respawn anchors are
    // stored; current movement/camera pose never becomes a saved position.
    std::optional<campaign::Checkpoint> CaptureAuthoredCampaignBoundary(campaign::CheckpointId id) const;
    const std::optional<campaign::Checkpoint>& LatestCampaignBoundary() const {return campaignBoundary_;}
    std::uint64_t CampaignBoundaryRevision() const {return campaignBoundaryRevision_;}
    std::optional<campaign::RestoreToken> BeginCampaignRestore(const campaign::Checkpoint& checkpoint);
    bool CommitCampaignRestore(campaign::RestoreToken token, WorldZoneToken readyDestination,
        std::shared_ptr<const TriangleSupportSurface> terrain, const InputSnapshot& currentInput,
        std::uint64_t currentInputPublicationSequence = 0);
    void CancelCampaignRestore() { pendingCampaignRestore_.reset(); }
    bool CancelCampaignRestore(campaign::RestoreToken token) {
        if(!pendingCampaignRestore_ || pendingCampaignRestore_->token!=token) return false;
        pendingCampaignRestore_.reset();return true;
    }

    const SimulationSnapshot& Snapshot() const { return snapshot_; }
    const BoundedGameplayEventQueue& Events() const { return events_; }
    const FixedStepRunner& Timing() const { return fixedStepRunner_; }

private:
    enum class HeadAttentionActor : std::size_t { TavernKeeper, RecordKeeper, Artificer, Salvager, RelicDealer, Kit, Count };
    struct PendingCampaignRestore {
        campaign::Checkpoint checkpoint;
        campaign::RestoreToken token;
        std::uint64_t sourceGeneration = 0;
    };
    std::optional<PendingCampaignRestore> pendingCampaignRestore_;
    std::optional<campaign::Checkpoint> campaignBoundary_;
    std::uint64_t campaignBoundaryRevision_=0;
    std::optional<campaign::Checkpoint> BuildCampaignCheckpoint(campaign::CheckpointId,bool canonical, bool allowFlaskAction = false) const;
    void LatchCampaignBoundary();
    void ClearCampaignBoundary();
    std::uint64_t campaignRequestSequence_ = 0;
    std::uint64_t campaignDestinationGeneration_ = 0;
    std::optional<std::uint64_t> campaignInputPublicationFloor_;
    InputSnapshot FilterCampaignInput(const InputSnapshot& input, std::uint64_t publicationSequence);
    StaticDetailLease staticDetailLease_{};
    bool deferredStaticDetailReset_ = false;
    bool deferredStaticDetailRetry_ = false;
    traversal::ResidentMask bellwetherResidentMask_=traversal::kTownResidentMask;
    bool IsBellwetherResidentReady(traversal::ResidentMask resident) const;
    bool IsBellwetherTavernKeeperReady() const;
    void EnsureBellwetherResidentPoses(bool requireAuthoredTerrain = false);
    friend class horde::gameplay::validation::MotionEvidenceScenario;
    friend bool horde::gameplay::StageDevelopmentCheckpointSimulation(GameSimulation&,
        const horde::gameplay::DevelopmentCheckpoint&,
        horde::gameplay::DevelopmentCheckpointStageEvidence*,
        const horde::gameplay::DevelopmentCheckpointStepFixedObservation*);
    // The motion evidence scenario is the only owner allowed to scope this
    // opt-in config around an ordinary checkpoint reset.
    bool BeginMotionEvidenceEquipmentSeed();
    void EndMotionEvidenceEquipmentSeed();

    // Only the friend development staging helper may retain an authored pose.
    // Public reconstruction always returns to the valid recovery side.
    enum class RewardCheckpointPlacement { SafeRecovery, AuthoredCapture };
    void ImportRewardCheckpointState(
        const horde::gameplay::interactions::ChestRewardSnapshot& chestReward,
        const horde::gameplay::interactions::InteractionState& interaction,
        const horde::gameplay::interactions::FinaleSequenceSnapshot& finale,
        const horde::gameplay::interactions::LanternPendulumSnapshot* pendulum,
        RewardCheckpointPlacement placement);

    void StepFixedTick(const InputSnapshot& input, float fixedDeltaSeconds,
                       std::uint64_t inputPublicationSequence,
                       bool activateTimestampedEdges = true);
    static EntityId EntityForEnemy(EnemyKind kind);
    void IngestCommands(const InputSnapshot& input, bool ingestCombatEdges = true);
    bool HoldForCombatTeachingCard(const InputSnapshot& input, bool acceptResponse);
    void DiscardCombatTeachingCardInput(const InputSnapshot& input);
    void ScheduleTimestampedCombatEdges(const InputSnapshot& input,
                                        double frameDeltaSeconds,
                                        std::uint64_t ownerAdvanceSteadyNs,
                                        std::uint64_t inputPublicationSequence);
    void ActivateScheduledCombatEdges();
    void ClearScheduledCombatEdges(bool discardAndConsume);
    void AddCombatTimingTrace(const CombatInputEdge& edge,
                              std::uint64_t publicationSequence,
                              std::uint64_t targetTick,
                              CombatInputTimingDisposition disposition);
    void MarkCombatTimingConsumed(CombatInputEdgeKind kind,
                                  std::uint64_t oldConsumed,
                                  std::uint64_t newConsumed);
    void LinkCombatTimingSemanticEvent(CombatInputEdgeKind kind,
                                       std::uint64_t commandSequence,
                                       std::uint64_t eventSequence,
                                       std::uint64_t eventTick);
    bool ConsumeWorldCommand();
    bool ApplyCheckpoint(std::int32_t checkpointId, bool isRetry);
    void ResolvePlayerSupport();
    void ResetPlayerFootsteps() { playerFootsteps_.Reset(); dryFootstepCues_.Reset(); }
    void ResolveMovementCollision(float previousX, float previousZ, bool detectHeadClearance = false);
    void ResetPlayerSupport();
    void UpdateMovement(const InputSnapshot& input, float deltaSeconds,
                        float previousWalkCycleTime);
    void ClearRunIntent();
    void ClearCrouchIntent();
    void UpdatePosture(const InputSnapshot& input,float seconds);
    bool BodyHeightClear(float height) const;
    bool CurrentCombatRules() const;
    bool UsesSkeletonRevival() const;
    bool OpeningEncounterComplete() const;
    bool KeeperOpeningAdmission() const;
    void UpdateSkeletonRevival(const InputSnapshot& input, float deltaSeconds);
    void CancelCombatTransients();
    void BeginKeeperRepel();
    void ApplyKeeperRepel(float deltaSeconds);
    void UpdateEncounters(const InputSnapshot& input, float deltaSeconds);
    void UpdateRewardSequence(float deltaSeconds, bool commandsAvailable);
    void ResolveHeldItems();
    bool UsesRescueExterior() const;
    void StepRescueJourney(bool paused);
    bool TryRescueInteraction();
    void RecoverRescueJourney();
    void ApplyRescuePresentation();
    void RestoreRescueEquipment();
    void PublishRescueSnapshot();
    horde::gameplay::items::HeldItemTransform RescueLanternHinge() const;
    void RecordSuccessfulHitParticles();
    void RecordSwordContactTrace();
    bool SwordDefenseReady() const;
    bool SwordDrawBlocksDefense() const;
    bool RequestSwordDraw(std::int32_t reasonPayload, bool blocksDefenseDuringDraw);
    void ResetSwordEquipment();
    void ClearQueuedDrawAttack();
    void AdvanceSwordEquipment(float fixedDeltaSeconds);
    void UpdateSwordSheathHold(const InputSnapshot& input,float seconds);
    AttackHoldToSheath swordSheathHold_{};
    bool swordIntentionallyStowed_=false;
    void EmitSwordAttachmentChange();
    void ResolvePlayerAnimation(float fixedDeltaSeconds);
    void ResolveFireEmitters(float fixedDeltaSeconds);
    std::uint64_t Emit(GameplayEventType type,
                       EntityId source,
                       EntityId target,
                       float x,
                       float z,
                       float intensity = 1.0f,
                         std::int32_t payload = 0,
                         float worldY = 0.0f);
    void DiscardFlaskRequests();
    bool UsesFlaskUtility() const;
    bool FlaskUtilityBusy() const;
    void CancelFlaskUtility();
    void ResetFlaskUtility();
    void PrepareFlaskUtility(const InputSnapshot&, bool competingIntent);
    void AdvanceFlaskUtility(float gameplaySeconds);
    void DiscardUtilityCombatCommands();
    bool FlaskCompetingIntent(const InputSnapshot& input) const;
    std::optional<campaign::CheckpointId> EligibleFlaskRestAnchor() const;
    std::uint32_t NearbyFlaskRestAnchor() const;
    bool AtEarnedBellwetherRestSite() const;
    void RefreshFlaskGuidance(const InputSnapshot& input);
    healing::FlaskContext FlaskContextFor(const InputSnapshot&, bool cancel, bool acceptedDamage) const;
    void StepHealingFlask(const InputSnapshot& input, float gameplaySeconds,
                          bool competingIntent, int healthBeforeEncounter);
    bool FlaskUpgradeEligible(const InputSnapshot&) const;
    bool TryFlaskUpgradeInteraction();
    void InteractWithClaimedChapter();
    bellwether::LocalReading CurrentLocalReading(const dialogue::Context&, float yaw) const;
    void RefreshSnapshot(const InputSnapshot& input);
    void UpdateBellwetherResidentAttention(const dialogue::Context& context, float seconds);
    void UpdateChapterDialogue(const InputSnapshot& input,float fixedSeconds);
    dialogue::Context ChapterInteractionContext(bool paused,
        std::optional<float> facingYaw = std::nullopt) const;
    std::optional<dialogue::Tuple> HeldRewardLanternSource() const;
    void TryStartShrineReveal(const dialogue::Context&);
    bellwether::ArchiveAction WaysideArchiveAction(const dialogue::Context&) const;
    bellwether::MillAction CurrentMillAction(const dialogue::Context&) const;
    bool CanWorkAtMill(const dialogue::Context&) const;
    bool ChapterTargetInReach(const dialogue::Context&,const std::array<float,3>& mark,
                              float reach,float facingCosine=.75f) const;
    void AdvanceMillDriveTest(float seconds);
    void AdvanceMillLeakTest(float seconds);
    void InteractWithMill(bellwether::MillAction);
    bool CommitMillPreparation(bellwether::MillPreparation);
    bellwether::SalvagerAction CurrentSalvagerAction(const dialogue::Context&) const;
    void InteractWithSalvager(bellwether::SalvagerAction,const dialogue::Context&);
    void AdvanceShorePractice();
    bool CommitShorePractice();
    dialogue::RecordKeeperAction RecordKeeperAction(const dialogue::Context&) const;
    void ClaimRegisterReward(const dialogue::Context&);
    bool CanBuyLanternFitting(const dialogue::Context&) const;
    campaign::OrdinarySilverAction CurrentOrdinarySilverAction(const dialogue::Context&) const;
    void InteractWithOrdinarySilver(campaign::OrdinarySilverAction);
    campaign::MillTallyAction CurrentMillTallyAction(const dialogue::Context&) const;
    void InteractWithMillTally(campaign::MillTallyAction);
    bellwether::PrivyRagAction CurrentPrivyRagAction(const dialogue::Context&) const;
    void InteractWithPrivyRag(bellwether::PrivyRagAction,const dialogue::Context&);
    std::optional<campaign::Checkpoint> PreparePrivyRagDeliveredCheckpoint() const;
    void CommitPrivyRagDeliveredCheckpoint(const campaign::Checkpoint&);
    void BuyLanternFitting(const dialogue::Context&);
    std::optional<campaign::Checkpoint> PrepareTreasureCheckpoint(campaign::TreasurePurse) const;
    void CommitTreasureCheckpoint(const campaign::Checkpoint&);
    void AdvanceWaysideArchive(float seconds);
    bool ArchiveContactClear(float x0,float z0,float x1,float z1,float y0,float y1,float radius) const;
    bellwether::DoorAction TavernDoorAction(const dialogue::Context&) const;
    void AdvanceTavernDoor(float seconds);
    bool TavernDoorContactClear(float x0,float z0,float x1,float z1,float y0,float y1,float radius) const;

    GameSimulationConfig config_{};
    float presentationAspect_ = 1.0f;
    bool presentationPoseDirty_ = false;
    bool motionEvidenceEquipmentSeedActive_ = false;
    bool motionEvidencePreviousSwordStartsStowed_ = false;
    bool motionEvidencePreviousWaterfallSkeletonEncounter_ = false;
    FixedStepRunner fixedStepRunner_{};
    BoundedGameplayEventQueue events_{};
    CombatPresentationTimeline combatPresentation_{};
    CombatTeaching combatTeaching_{};
    std::uint64_t combatTeachingCardToken_ = 0;
    std::uint64_t combatTeachingCardSerial_ = 0;
    std::uint64_t combatTeachingCardGeneration_ = 0;
    std::uint64_t combatTeachingCardResponseFloor_ = 0;
    std::uint8_t acknowledgedTeachingCards_ = 0;
    bool combatTeachingCardAwaitingRelease_ = false;
    SkeletonRevivalBridge skeletonRevival_{};
    std::uint64_t skeletonRevivalResourceGeneration_ = 0;
    float skeletonRevivalDeadDurationSeconds_ = 0.0f;
    float skeletonRevivalStandDurationSeconds_ = 0.0f;
    bool skeletonRevivalPresentationReady_ = false, skeletonRevivalVisualReady_ = false;
    bool skeletonRevivalWorkshopBypass_ = false;
    bool revivedIdlePhaseZero_ = false;
    CombatContactTraceSnapshot combatContactTrace_{};
    horde::gameplay::effects::EnemyHitParticles enemyHitParticles_{};
    std::uint64_t currentCutCommandSequence_ = 0, currentCutConsumedTick_ = 0;
    std::uint64_t queuedUpCutCommandSequence_ = 0, queuedUpCutConsumedTick_ = 0;
    EntityId swordHitTargetThisTick_ = EntityId::Invalid;
    std::uint64_t swordHitEventThisTick_ = 0;
    bool legacyCombatCheckpoint_ = false;
    bool dodgeProtectionAccepted_ = false;
    bool guardReleaseRequired_ = false;
    float gameplayTimeScale_ = 1.0f;
    std::uint64_t acceptedDodgeSequence_ = 0u;
    std::uint64_t acceptedDodgeConsumedTick_ = 0u;
    std::uint64_t dodgeProtectedHitCount_ = 0u;
    float keeperRepelRemainingSeconds_ = 0.0f;
    float keeperRepelDirectionX_ = 0.0f;
    float keeperRepelDirectionZ_ = 0.0f;
    float keeperRepelTravelledMetres_ = 0.0f;
    std::uint64_t latestTutorialSkipSequence_ = 0u;
    std::uint64_t latestTutorialReplaySequence_ = 0u;
    std::uint64_t pendingTutorialSkipCommands_ = 0u;
    std::uint64_t pendingTutorialReplayCommands_ = 0u;
    SimulationSnapshot snapshot_{};
    horde::gameplay::dialogue::Director chapterDialogue_{};
    horde::gameplay::dialogue::TavernKeeperPlacement tavernKeeper_{};
    std::optional<dialogue::RecordKeeperPose> recordKeeper_;
    std::optional<bellwether::ArtificerPose> artificer_;
    std::optional<bellwether::SalvagerPose> salvager_;
    std::optional<bellwether::RelicDealerPose> relicDealer_;
    dialogue::ResidentAttentionState recordKeeperAttention_{};
    dialogue::ResidentAttentionState artificerAttention_{};
    dialogue::ResidentAttentionState salvagerAttention_{};
    dialogue::ResidentAttentionState relicDealerAttention_{};
    std::array<dialogue::HeadNeckAttention, static_cast<std::size_t>(HeadAttentionActor::Count)> headNeckAttention_{};
    bellwether::WaysideArchive waysideArchive_;
    campaign::TreasurePurse treasurePurse_;
    bellwether::MillPreparation millPreparation_{};
    bellwether::MillLeakTestPhase millLeakTestPhase_{};
    float millLeakTestSeconds_{};
    float millWaterwheelAngleRadians_{};
    bellwether::BellwetherStockIdle stockIdle_{};
    std::optional<float> millDriveTurnSeconds_;
    bellwether::ShorePracticeStage shorePracticeStage_{};
    std::uint16_t shorePracticeBreathTicksRemaining_=0;
    bool salvagerShorePracticeCompleted_=false;
    bellwether::TavernDoor tavernDoor_;
    bellwether::PrivyRagState privyRagState_=bellwether::PrivyRagState::Available;
    horde::audio::DialogueDucking dialogueDucking_{};
    ForestBirdAmbience forestBird_{};
    ChapterLocalAmbience localAmbience_{};
    horde::gameplay::dialogue::CompanionRouteFixture chapterCompanion_{};
    std::uint64_t chapterSkipFloor_=0,chapterVisibleRaise_=0;
    bool chapterFirstExterior_=false;
    bool kitCompassOwned_=false;
    float kitCompassHandoffNoticeSeconds_=0.0f;
    bellwether::LocalReading openLocalReading_=bellwether::LocalReading::None;
    InputSnapshot lastInput_{};

    TorchFailureSequence torchFailure_{};
    EnemyDirector enemyDirector_{};
    SwordCombat swordCombat_{};
    LichEncounter lichEncounter_{};
    horde::gameplay::interactions::ChestRewardSequence chestRewardSequence_{};
    horde::gameplay::interactions::FinaleSequence finaleSequence_{};
    horde::gameplay::interactions::InteractionState interactionState_{};
    horde::gameplay::interactions::LanternPendulum lanternPendulum_{};
    PlayerVitals playerVitals_{};
    healing::HealingFlask healingFlask_{};
    items::UtilityEquipmentLease flaskEquipmentLease_{};
    items::UtilityHandReturn flaskHandReturn_{};
    std::uint64_t flaskCompletionTick_=0;
    std::uint64_t flaskInterruptedUntilTick_=0;
    std::uint64_t campaignRetryRequestGeneration_=0,completedRestGeneration_=0;
    TravelFootstepCadence playerFootsteps_{};
    DryFootstepSequence dryFootstepCues_{};
    horde::gameplay::effects::WaterContact waterContact_{};
    std::array<PlayerFootstepCadence, kSkeletonEnemyCapacity> enemyFootsteps_{};
    std::array<double, kSkeletonEnemyCapacity> skeletonIncidentalIdleSeconds_{};
    std::array<double, kSkeletonEnemyCapacity> skeletonIncidentalNextSeconds_{{12.0, 18.0}};
    double skeletonIncidentalSpacingSeconds_ = 0.0;
    CombatSnapshot combatSnapshot_{};
    TorchFailureSnapshot torchFailureSnapshot_{};
    horde::gameplay::items::HeldItemStates heldItems_ =
        horde::gameplay::items::MakeDefaultHeldItemStates();
    horde::gameplay::items::HeldItemFixedStepState heldItemFixedStepState_{};
    horde::gameplay::animation::PlayerAnimationState playerAnimationState_{};
    std::array<horde::gameplay::effects::FireEmitterState,
               horde::gameplay::effects::kFireEmitterCapacity> fireEmitters_{{
        horde::gameplay::effects::MakeOpeningTorchFireEmitter()}};
    std::array<horde::gameplay::effects::FireEmitterState, 18> bellwetherFireEmitters_{};
    std::optional<horde::gameplay::effects::FireEmitterState> nearbyRoomFire_;
    bool bellwetherFireReady_ = false;
    EnemyKind activeEnemyKind_ = EnemyKind::Skeleton;

    PlayerSupportResolution playerSupport_{};
    WorldRouteState worldRoute_{};
    std::shared_ptr<const TriangleSupportSurface> chapterTerrain_;
    std::uint64_t chapterTerrainGeneration_=0;
    std::optional<healing::FlaskUpgradeSite> flaskUpgradeSite_;
    bool flaskUpgradeReady_=false;
    std::uint64_t flaskUpgradeWorldGeneration_=0,flaskUpgradeResourceGeneration_=0;
    horde::gameplay::traversal::RescueTraversal rescueTraversal_{};
    float rescueOpeningSeconds_ = 0.0f;
    bool rescueMovementSuppressedThisTick_ = false;
    bool rescueSavedSwordValid_=false;
    horde::gameplay::items::HeldItemState rescueSavedSword_{};
    bool stagedWorldPreparation_ = false;
    std::uint64_t supportGeneration_ = 1u;
    float playerX_ = 0.0f;
    float playerZ_ = 1.85f;
    float playerYawRadians_ = 0.0f;
    float playerPitchRadians_ = -0.05f;
    float walkTime_ = 0.0f;
    float walkCycleTime_ = 0.0f;
    float walkPhaseOffset_ = 0.0f;
    float walkVisualAmount_ = 0.0f;
    float playerMovementSpeed_ = 0.0f;
    bool runToggleActive_ = false;
    bool runActive_ = false;
    bool runInputBlockedUntilRelease_ = false;
    CharacterPosture posture_{};
    bool crouchToggleActive_=false,crouchInputBlockedUntilRelease_=false;
    bool automaticCrouchRequested_=false;
    std::uint64_t latestCrouchToggleSequence_=0,latestClearCrouchIntentSequence_=0;
    std::uint64_t lastConsumedCrouchToggleSequence_=0,lastConsumedClearCrouchIntentSequence_=0;
    std::uint64_t pendingCrouchToggleCommands_=0,pendingClearCrouchIntentCommands_=0;
    std::int32_t retryCheckpoint_ = 0;
    std::uint32_t retryGeneration_ = 0u;
    std::uint64_t tickIndex_ = 0u;
    std::uint64_t inputPublicationSequence_ = 0u;
    std::uint64_t latestAttackSequence_ = 0u;
    std::uint64_t latestParrySequence_ = 0u;
    std::uint64_t latestDodgeSequence_ = 0u;
    std::uint64_t latestRouteResetSequence_ = 0u;
    std::uint64_t latestRetrySequence_ = 0u;
    std::uint64_t latestInteractSequence_ = 0u;
    std::uint64_t latestToggleHeldLightPoseSequence_ = 0u;
    std::uint64_t latestRunToggleSequence_ = 0u;
    std::uint64_t latestClearRunIntentSequence_ = 0u;
    std::uint64_t lastConsumedAttackSequence_ = 0u;
    std::uint64_t lastConsumedParrySequence_ = 0u;
    std::uint64_t lastConsumedDodgeSequence_ = 0u;
    std::uint64_t lastConsumedRouteResetSequence_ = 0u;
    std::uint64_t lastConsumedRetrySequence_ = 0u;
    std::uint64_t lastConsumedInteractSequence_ = 0u;
    std::uint64_t lastConsumedToggleHeldLightPoseSequence_ = 0u;
    std::uint64_t lastConsumedRunToggleSequence_ = 0u;
    std::uint64_t lastConsumedClearRunIntentSequence_ = 0u;
    std::uint64_t pendingAttackCommands_ = 0u;
    std::uint64_t pendingParryCommands_ = 0u;
    std::uint64_t pendingDodgeCommands_ = 0u;
    std::uint64_t pendingRouteResetCommands_ = 0u;
    std::uint64_t pendingRetryCommands_ = 0u;
    std::uint64_t pendingInteractCommands_ = 0u;
    std::uint64_t pendingToggleHeldLightPoseCommands_ = 0u;
    std::uint64_t pendingRunToggleCommands_ = 0u;
    std::uint64_t pendingClearRunIntentCommands_ = 0u;
    std::uint64_t latestDrinkFlaskSequence_=0,latestRestSequence_=0;
    std::uint64_t lastConsumedDrinkFlaskSequence_=0,lastConsumedRestSequence_=0;
    std::uint64_t pendingDrinkFlaskCommands_=0,pendingRestCommands_=0;
    float pendingDodgeForward_ = 0.0f;
    float pendingDodgeStrafe_ = 0.0f;
    float dodgeDirectionX_ = 0.0f;
    float dodgeDirectionZ_ = -1.0f;
    float dodgeRemainingSeconds_ = 0.0f;
    float dodgeCooldownRemainingSeconds_ = 0.0f;
    bool finaleCompletionEmitted_ = false;
    bool lanternPendulumResetPending_ = true;
    bool skeletonIdlePhasesEnabled_ = true;
    bool waterfallWarningEmitted_ = false;
    bool automaticSwordDrawBlocksDefense_ = false;
    bool lichAttackEligible_ = false;
    std::uint64_t lichRevealAttackSequenceFloor_ = 0u;
    struct ScheduledCombatEdge
    {
        CombatInputEdge edge{};
        std::uint64_t targetTick = 0u;
        std::uint64_t publicationSequence = 0u;
    };
    std::array<ScheduledCombatEdge, kCombatInputEdgeHistoryCapacity> scheduledCombatEdges_{};
    std::uint32_t scheduledCombatEdgeCount_ = 0u;
    std::array<std::uint64_t, 3u> overflowCombatCommandCounts_{};
    std::array<std::uint64_t, 3u> overflowCombatTargetTicks_{};
    float overflowDodgeForward_ = 0.0f;
    float overflowDodgeStrafe_ = 0.0f;
    std::uint64_t previousOwnerAdvanceSteadyNs_ = 0u;
    std::uint64_t parrySourceCommandSequence_ = 0u;
    bool queuedDrawAttack_ = false;
    std::uint64_t queuedDrawAttackCommandSequence_ = 0u;
};

} // namespace horde::gameplay::simulation

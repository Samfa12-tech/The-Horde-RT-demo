#include "gameplay/simulation/GameSimulation.h"
#include "gameplay/campaign/LookoutObjective.h"
#include "gameplay/DevelopmentCheckpointSimulation.h"
#include "gameplay/traversal/ChapterTerrainMovement.h"
#include "gameplay/SpatialAudio.h"
#include "gameplay/items/KitCompass.h"
#include "scene/ChapterTerrainSurface.h"
#include "scene/assets/AssetManifest.h"
#include <cmath>
#include <filesystem>
#include <iostream>
#include <limits>
#include <memory>
#include <string_view>
#include <utility>

using namespace horde::gameplay;
using namespace horde::gameplay::simulation;
namespace cp = horde::gameplay::campaign;
namespace dlg = horde::gameplay::dialogue;
namespace tr = horde::gameplay::traversal;
namespace {
int checks=0, failures=0;
void Check(bool result,const char* message) {
    ++checks;
    if(!result) {++failures;std::cerr<<message<<'\n';}
}
cp::Checkpoint Record(bool upper=false) {
    cp::Checkpoint c;
    c.guards={cp::GuardPose{-4.f,-15.2f,.3f},cp::GuardPose{-6.f,-16.f,-.7f}};
    c.dialogue.grateConsumed=true;c.dialogue.rescueConsumed=true;
    if(upper) {
        c.id=cp::CheckpointId::SafeExit;c.zone=WorldZoneId::TombExterior;
        c.position=tr::kExteriorLanding;c.firstAscentCompleted=true;
        c.dialogue.reunionStarted=true;c.dialogue.waitingForRaise=true;
    }
    return c;
}
cp::Checkpoint Endpoint(const TriangleSupportSurface& terrain) {
    auto c=Record(true);c.contentRevision=2;c.id=cp::CheckpointId::ForestEndpoint;
    c.zone=WorldZoneId::Lookout;const auto p=kWorldRoutePoints.back();
    const auto ground=terrain.Query(p.x,p.z);
    Check(ground.found && ground.walkable,"endpoint fixture uses actual imported lookout support");
    c.position={p.x,ground.worldY,p.z};c.yaw=2.51f;c.pitch=-.15f;
    c.dialogue.waitingForRaise=false;c.dialogue.proofAccepted=true;
    c.dialogue.forestNightConsumed=c.dialogue.forestWaystoneConsumed=true;
    c.dialogue.forestClueConsumed=c.dialogue.forestVillageConsumed=true;
    return c;
}
bool SameProgress(const dlg::Progress& a,const dlg::Progress& b) {
    return a.activeLine==b.activeLine && a.continuations==b.continuations &&
        a.continuationCount==b.continuationCount && a.grateConsumed==b.grateConsumed &&
        a.rescueConsumed==b.rescueConsumed && a.reunionStarted==b.reunionStarted &&
        a.waitingForRaise==b.waitingForRaise && a.proofAccepted==b.proofAccepted &&
        a.reminderConsumed==b.reminderConsumed && a.forestNightConsumed==b.forestNightConsumed &&
        a.forestWaystoneConsumed==b.forestWaystoneConsumed && a.forestClueConsumed==b.forestClueConsumed &&
        a.forestVillageConsumed==b.forestVillageConsumed;
}
bool SameRecord(const cp::Checkpoint& a,const cp::Checkpoint& b) {
    return a.schema==b.schema && a.contentRevision==b.contentRevision && a.id==b.id &&
        a.zone==b.zone && a.position==b.position && a.yaw==b.yaw && a.pitch==b.pitch &&
        a.vitality==b.vitality && a.halfHeart==b.halfHeart && a.defeatedGuards==b.defeatedGuards &&
        a.keeperDefeated==b.keeperDefeated && a.lanternClaimed==b.lanternClaimed &&
        a.lidOpen==b.lidOpen && a.ropeReady==b.ropeReady && a.night==b.night &&
        a.firstAscentCompleted==b.firstAscentCompleted && a.swordStowed==b.swordStowed &&
        a.lanternHigh==b.lanternHigh && a.torchDropX==b.torchDropX &&
        a.torchDropZ==b.torchDropZ && a.torchDropYaw==b.torchDropYaw &&
        a.torchDropPitch==b.torchDropPitch && a.guards==b.guards && a.guardHealth==b.guardHealth &&
        a.kitCompassOwned==b.kitCompassOwned && SameProgress(a.dialogue,b.dialogue);
}
bool SameSession(const SimulationSnapshot& a,const SimulationSnapshot& b) {
    return a.tickIndex==b.tickIndex && a.worldRoute.generation==b.worldRoute.generation &&
        a.worldRoute.current==b.worldRoute.current && a.playerX==b.playerX && a.playerZ==b.playerZ &&
        a.playerSupportWorldY==b.playerSupportWorldY && a.playerVitals.vitality==b.playerVitals.vitality &&
        a.playerVitals.halfHeart==b.playerVitals.halfHeart &&
        a.playerAlive==b.playerAlive && a.rescue.generation==b.rescue.generation &&
        a.rescue.phase==b.rescue.phase && a.chapterDialogue.generation==b.chapterDialogue.generation &&
        a.chapterDialogue.line==b.chapterDialogue.line && a.chapterCompanion.generation==b.chapterCompanion.generation &&
        a.kitCompassOwned==b.kitCompassOwned && a.kitCompassHandoffNotice==b.kitCompassHandoffNotice &&
        a.queuedEventCount==b.queuedEventCount && a.lastConsumedAttackSequence==b.lastConsumedAttackSequence &&
        a.lastConsumedToggleHeldLightPoseSequence==b.lastConsumedToggleHeldLightPoseSequence;
}
bool Restore(GameSimulation& sim,const cp::Checkpoint& c,
             const std::shared_ptr<const TriangleSupportSurface>& terrain,InputSnapshot input={}) {
    const auto before=sim.Snapshot();const auto token=sim.BeginCampaignRestore(c);
    Check(bool(token),"valid logical record begins restore");
    Check(SameSession(before,sim.Snapshot()),"begin restore leaves live session unchanged");
    return token && sim.CommitCampaignRestore(*token,{token->worldGeneration,c.zone},terrain,input);
}
void CheckClean(const SimulationSnapshot& s) {
    Check(s.combatTeaching.stage==TutorialStage::Skipped && !s.combatTeaching.safePractice &&
        !s.combatTeaching.exitPending && !s.combatTeaching.blockLearned &&
        !s.combatTeaching.parryLearned && !s.combatTeaching.dodgeLearned &&
        !s.combatTeaching.attackFromGuardLearned,
        "confirmed earned restore ends practice immediately without inventing learned skills");
    Check(s.playerAlive && s.playerGrounded && s.playerVitals.phase==PlayerLifePhase::Alive &&
        s.playerVitals.invulnerabilityRemaining==0 && s.playerVitals.deathHoldRemaining==0,"restore is alive on grounded support");
    Check(s.playerCombat.action==PlayerCombatAction::Idle && !s.dodgeActive && !s.dodgeInvulnerable &&
        !s.runActive && !s.runToggleActive && s.playerMovementSpeedMetresPerSecond==0 &&
        s.fixedStepAccumulatorSeconds==0 && s.eventsEmittedThisFrame==0 && s.queuedEventCount==0,
        "restore has no combat, run, timing or semantic event debt");
    Check(s.lich.phase==LichPhase::Dead && s.lich.deathAnimationComplete &&
        s.lich.deathDissolveProgress==1 && s.lich.roomMistDensityScale==0 &&
        s.skeletonEnemyCount==2 && s.skeletonEnemies[0].dead && s.skeletonEnemies[1].dead &&
        s.skeletonEnemies[0].health==0 && s.skeletonEnemies[1].health==0,
        "restore retains completed Keeper and both defeated guards");
    Check(s.chestReward.phase==interactions::ChestRewardPhase::LanternClaimed &&
        s.interaction.heldLightKind==interactions::HeldLightKind::RewardLantern &&
        s.rescue.ropeReady && s.rescue.lanternClaimed && !s.rescue.equipmentStowed &&
        s.rescue.claimCount==1 && s.rescue.deploymentCount==1,
        "restore retains owned reward and usable deployed rope");
    Check(s.lich.finaleDawnRevealProgress==0 && s.lich.finaleSkylightOpenProgress==1 &&
        s.finale.dawnRevealProgress==0 && s.EndingPhaseForUi()==interactions::FinaleEndingPhase::Inactive,
        "logical chapter restore does not replay the legacy dawn ending");
}
void RevivalRestoreProfile(const std::shared_ptr<const TriangleSupportSurface>& terrain) {
    // Valid logical earned-record fixtures on actual terrain. This is not a
    // natural combat victory, a stored-record acknowledgement or slot IO proof.
    constexpr float deadSeconds=89.f/30.f, standSeconds=1.5f;
    auto config=ProductionGameSimulationConfig();config.skeletonRevival1_7=true;config.healingFlask1_7=true;
    std::array<cp::Checkpoint,3> records{{Record(),Record(true),Endpoint(*terrain)}};
    records[0].vitality=1;
    records[1].schema=2;records[1].vitality=2;records[1].halfHeart=true;
    records[2].schema=3;records[2].vitality=1;records[2].halfHeart=true;records[2].flask={true,1};
    const auto originals=records;
    const auto noCry=[](const GameSimulation& game) {
        for(const auto& event:game.Events().Events())if(event.type==GameplayEventType::LichRevivalCry)return false;
        return true;
    };
    const auto sameRevival=[](const SimulationSnapshot& a,const SimulationSnapshot& b) {
        return a.skeletonRevival.enabled==b.skeletonRevival.enabled &&
            a.skeletonRevival.consumed==b.skeletonRevival.consumed && a.skeletonRevival.phase==b.skeletonRevival.phase &&
            a.skeletonRevival.phaseSeconds==b.skeletonRevival.phaseSeconds && a.skeletonRevival.generation==b.skeletonRevival.generation &&
            a.skeletonRevival.signalPulse==b.skeletonRevival.signalPulse && a.skeletonRevival.revivePulse==b.skeletonRevival.revivePulse &&
            a.skeletonRevival.waitingForClearance==b.skeletonRevival.waitingForClearance &&
            a.skeletonRevivalPresentationReady==b.skeletonRevivalPresentationReady &&
            a.skeletonRevivalDeadDurationSeconds==b.skeletonRevivalDeadDurationSeconds &&
            a.skeletonRevivalStandDurationSeconds==b.skeletonRevivalStandDurationSeconds;
    };
    const auto terminal=[&](const GameSimulation& game,const cp::Checkpoint& record,bool ready) {
        const auto& s=game.Snapshot();
        Check(s.skeletonRevival.enabled && s.skeletonRevival.phase==SkeletonRevivalPhase::Complete &&
              s.skeletonRevival.consumed && s.skeletonRevival.phaseSeconds==0 &&
              !s.skeletonRevival.signalPulse && !s.skeletonRevival.revivePulse && s.openingEncounterComplete && noCry(game),
              "earned restore is immediately terminal with no cry rising action or fresh revival pulse");
        Check(s.skeletonRevivalPresentationReady==ready && s.skeletonRevivalDeadDurationSeconds==deadSeconds &&
              s.skeletonRevivalStandDurationSeconds==standSeconds,
              "restore retains the current owner's admitted presentation receipt and readiness instead of replaying it");
        Check(s.playerVitals.vitality==record.vitality && s.playerVitals.halfHeart==record.halfHeart &&
              s.healingFlask.resources==record.flask,"revival restoration preserves exact saved half health and flask resources");
        for(std::size_t i=0;i<2;++i) {
            const auto& actor=s.skeletonEnemies[i];const auto& pose=record.guards[i];
            Check(actor.id==(i==0?EntityId::SkeletonA:EntityId::SkeletonB) && actor.dead && actor.health==0 &&
                  actor.action==EnemyCombatAction::Dead && actor.animation==EnemyAnimation::Dead &&
                  actor.animationTime>=deadSeconds && actor.x==pose.x && actor.z==pose.z && actor.facingRadians==pose.yaw,
                  "each stable guard restores its recorded settled corpse rather than standing or a replacement spawn");
        }
    };
    for(const auto& record:records) {
        Check(cp::Validate(record),"legacy or resource-bearing earned fixture validates before revival restore");
        GameSimulation game(config);
        Check(game.ConfigureSkeletonRevivalPresentation(2,deadSeconds,standSeconds),"restore profile registers reviewed native clip durations");
        const bool ready=record.schema!=2;
        if(!ready)Check(game.ConfigureSkeletonRevivalPresentation(2,deadSeconds,standSeconds,false),
                        "one legacy load begins during an explicitly unavailable presentation");
        if(!Restore(game,record,terrain)){Check(false,"earned revival fixture restores on actual chapter support");continue;}
        CheckClean(game.Snapshot());terminal(game,record,ready);
        Check(!game.ConfigureSkeletonRevivalPresentation(1,deadSeconds,standSeconds),
              "a pre-load resource generation cannot replace the copied presentation receipt");
        const auto captured=game.CaptureCampaignCheckpoint(record.id);
        auto expected=record;expected.schema=3;
        Check(captured && SameRecord(*captured,expected) && captured->flask==expected.flask,
              "explicit capture preserves every earned value including old empty-flask interpretation without write-on-read");
        if(captured) {
            GameSimulation another(config);
            const bool configured=another.ConfigureSkeletonRevivalPresentation(2,deadSeconds,standSeconds) &&
                (ready || another.ConfigureSkeletonRevivalPresentation(2,deadSeconds,standSeconds,false));
            Check(configured && Restore(another,*captured,terrain),
                  "a fresh simulation restores the captured value with its own current presentation receipt");
            terminal(another,*captured,ready);
        }
        InputSnapshot neutral;neutral.damageEnabled=false;neutral.yawRadians=record.yaw;neutral.pitchRadians=record.pitch;
        for(std::uint64_t publication=1;publication<=12;++publication)game.StepFixed(neutral,1.f/60.f,publication);
        Check(game.Snapshot().skeletonRevival.phase==SkeletonRevivalPhase::Complete &&
              game.Snapshot().skeletonEnemyCount==2 && game.Snapshot().activeSkeletonCount==0 && noCry(game),
              "fresh neutral input cannot rearm or replay an earned encounter even while presentation is unavailable");
        const auto before=game.Snapshot();game.RetryEncounter();
        Check(game.Snapshot().campaignRetryRequestGeneration==before.campaignRetryRequestGeneration+1 &&
              SameSession(before,game.Snapshot()) && sameRevival(before,game.Snapshot()) &&
              game.Snapshot().healingFlask.resources==before.healingFlask.resources && noCry(game),
              "postclaim Retry only publishes a confirmed-owner request and cannot substitute live health resources or resurrection state");
    }
    {
        GameSimulation game(config);const auto& record=records[2];
        Check(game.ConfigureSkeletonRevivalPresentation(2,deadSeconds,standSeconds) && Restore(game,record,terrain),
              "pending readiness and cancellation fixture starts from an earned terminal encounter");
        const auto before=game.Snapshot();const auto pending=game.BeginCampaignRestore(records[1]);
        Check(pending && !game.CaptureCampaignCheckpoint(record.id) && SameSession(before,game.Snapshot()) && sameRevival(before,game.Snapshot()),
              "preparing another load does not prematurely change the live terminal bridge or publish a new save");
        if(pending) {
            Check(!game.CommitCampaignRestore(*pending,{pending->worldGeneration-1,records[1].zone},terrain,{}) &&
                  SameSession(before,game.Snapshot()) && sameRevival(before,game.Snapshot()) &&
                  game.Snapshot().healingFlask.resources==record.flask && noCry(game),
                  "wrong terrain readiness preserves the exact live resources and terminal bridge");
            game.CancelCampaignRestore();
            Check(!game.CommitCampaignRestore(*pending,{pending->worldGeneration,records[1].zone},terrain,{}) &&
                  SameSession(before,game.Snapshot()) && sameRevival(before,game.Snapshot()) && noCry(game),
                  "cancelled pending load cannot later apply a different corpse or revival state");
        }
        const auto retained=game.CaptureCampaignCheckpoint(record.id);
        Check(retained && SameRecord(*retained,record) && retained->flask==record.flask,
              "failed and cancelled loads retain the exact original earned record values");
    }
    {
        // Negative pre-wave fixture: multiple ordinary eligibility conditions
        // are absent, so rejection alone is not a unique bridge-gate proof.
        GameSimulation fresh(config);Check(fresh.ConfigureSkeletonRevivalPresentation(1,deadSeconds,standSeconds),
                                          "negative pre-wave fixture has real presentation metadata but no earned progression");
        Check(fresh.Snapshot().skeletonRevival.phase==SkeletonRevivalPhase::Practice && !fresh.Snapshot().openingEncounterComplete &&
              !fresh.CaptureCampaignCheckpoint(cp::CheckpointId::LowerClaimed) &&
              !fresh.CaptureCampaignCheckpoint(cp::CheckpointId::SafeExit) &&
              !fresh.CaptureCampaignCheckpoint(cp::CheckpointId::ForestEndpoint) && noCry(fresh),
              "unearned pre-wave fixture cannot manufacture any campaign boundary or cry");
    }
    for(std::size_t i=0;i<records.size();++i)
        Check(SameRecord(records[i],originals[i]) && records[i].flask==originals[i].flask,
              "independent input record values remain untouched by restore cancel and retry requests");
    std::cout<<checks<<" revival restore checks, "<<failures<<" failures\n";
}

int RunCheckpointCases(const std::shared_ptr<const TriangleSupportSurface>& terrain);
}

int main(int argc,char** argv) {
    using cp::PauseObjective;
    {
        using dlg::BellwetherArrivalStage;
        using bellwether::ArchiveStage;
        auto boundary=Record(true);
        boundary.contentRevision=cp::kForestContentRevision;
        SimulationSnapshot state{};
        state.developmentRescueJourney=true;
        state.playerAlive=true;
        state.rescue.exteriorSide=true;
        state.chapterCompanion.bellwetherArrival=BellwetherArrivalStage::OnRoad;
        Check(cp::CurrentPauseObjective(state,boundary)==PauseObjective::BellwetherArrival &&
              cp::CurrentPauseObjective(state,std::nullopt)==PauseObjective::None,
              "the road directions follow Kit's departure from an earned lookout, not an unearned world");
        state.rescue.equipmentStowed=true;
        Check(cp::CurrentPauseObjective(state,boundary)==PauseObjective::None,
              "the Bellwether path stays hidden while rope traversal owns the player");
        state.rescue.equipmentStowed=false;
        state.chapterCompanion.bellwetherArrival=BellwetherArrivalStage::Seated;
        Check(cp::CurrentPauseObjective(state,boundary)==PauseObjective::BellwetherArrival,
              "directions do not promise Talk when the keeper is unavailable");
        state.tavernKeeper.emplace();
        Check(cp::CurrentPauseObjective(state,boundary)==PauseObjective::BellwetherHearth,
              "the first tavern visit points to the hearth before the conversation is earned");
        boundary.contentRevision=cp::kBellwetherContentRevision;
        state.chapterDialogue.tavernConversationLinesResolved=dlg::kTavernConversation.size();
        Check(cp::CurrentPauseObjective(state,boundary)==PauseObjective::BellwetherShrine,
              "finishing Talk advances the page to the shrine");
        const auto firstVisit=cp::PauseObjectiveText(cp::CurrentPauseObjective(state,boundary),
            cp::CurrentBellwetherDirections(state));
        const auto churchTurn=firstVisit.find("CHURCH sign");
        const auto bellTurn=firstVisit.find("bell sign");
        const auto destination=firstVisit.find("south door");
        Check(churchTurn<bellTurn && bellTurn<destination && destination!=firstVisit.npos &&
              firstVisit.find("Show him the road mark")!=firstVisit.npos &&
              firstVisit.find("tankard ramp")!=firstVisit.npos,
              "first-visit directions give the two turns, the keeper's door and the way back before any shrine progress");
        state.waysideArchive.stage=ArchiveStage::Inspected;
        Check(cp::CurrentPauseObjective(state,boundary)==PauseObjective::BellwetherLowerStone,
              "the inspected shrine still calls for opening the lower stone");
        state.waysideArchive.stage=ArchiveStage::Open;
        Check(cp::CurrentPauseObjective(state,boundary)==PauseObjective::BellwetherLantern &&
              std::string_view(cp::PauseObjectiveText(PauseObjective::BellwetherLantern)).find(
                  "Listen to the lantern")!=std::string_view::npos,
              "an open shrine with an unheard claim points to the existing Listen action");
        state.waysideArchive.lanternRevealStarted=true;
        Check(cp::CurrentPauseObjective(state,boundary)==PauseObjective::BellwetherArchive,
              "hearing the lantern advances the page to recovering the register");
        const auto archiveDirections=cp::PauseObjectiveText(cp::CurrentPauseObjective(state,boundary),
            cp::CurrentBellwetherDirections(state));
        Check(archiveDirections.find("southwest corner")==std::string::npos,
              "church return landmarks stay hidden until the register is recovered");
        state.waysideArchive.registerRecovered=true;
        const auto registerObjective=cp::CurrentPauseObjective(state,boundary);
        const auto registerDirections=cp::PauseObjectiveText(registerObjective,cp::CurrentBellwetherDirections(state));
        Check(registerObjective==PauseObjective::BellwetherRegister &&
              registerDirections.find("Show the register to the record keeper at the northern church")!=std::string::npos &&
              registerDirections.find("west side of the church")!=std::string::npos &&
              registerDirections.find("At the bell sign, follow the rail")!=std::string::npos &&
              registerDirections.find("southwest corner")!=std::string::npos &&
              registerDirections.find("lamp above the writing ledge at the south door")!=std::string::npos,
              "recovered-register directions trace the mapped church-side return to its physical service landmark");
        Check(std::string_view(dlg::Spec(dlg::Line::TavernRegisterDirections).text)==
              "Show the road register to the record keeper by the northern church." &&
              std::string_view(dlg::Spec(dlg::Line::LanternRegisterReturn).text)==
              "Take the register back to Bellwether. It will help you find the seals.",
              "the keeper guidance caption and voiced lantern return line remain unchanged");
        state.waysideArchive.registerInterpreted=true;
        const auto afterHandoff=cp::CurrentPauseObjective(state,boundary);
        Check(afterHandoff==PauseObjective::BellwetherExpeditions &&
              std::string_view(cp::PauseObjectiveText(afterHandoff)).find("southwest corner")==std::string::npos,
              "church return guidance ends after the register handoff is interpreted");
    }
    const auto noServices=cp::PauseObjectiveText(PauseObjective::BellwetherShrine,cp::BellwetherDirections{});
    auto directions=[] {
        SimulationSnapshot snapshot{};
        snapshot.millServiceAvailable=true;
        snapshot.shorePracticeServiceAvailable=true;
        return cp::CurrentBellwetherDirections(snapshot);
    }();
    const auto opening=cp::PauseObjectiveText(PauseObjective::BellwetherShrine,directions);
    {
        SimulationSnapshot visitor{};
        visitor.developmentRescueJourney=visitor.rescue.exteriorSide=visitor.playerGrounded=visitor.playerAlive=true;
        constexpr auto junction=horde::gameplay::traversal::kBellwetherTavernRoute[horde::gameplay::traversal::kBellwetherWestJunction];
        visitor.playerX=junction.x;visitor.playerZ=junction.z;
        const auto atPost=cp::CurrentBellwetherDirections(visitor);
        const auto local=cp::CurrentPauseObjective(visitor,std::nullopt);
        const auto sign=cp::PauseObjectiveText(local,atPost);
        Check(local==PauseObjective::BellwetherSquare && atPost.atSquare &&
              sign.find("Tankard")!=sign.npos && sign.find("Scales")!=sign.npos &&
              sign.find("Wheel")!=sign.npos && sign.find("Anvil")!=sign.npos && sign.find("CHURCH")!=sign.npos &&
              sign.find("short stone fork below the CHURCH sign to visit the stock room")!=sign.npos,
              "the square offers the physical routes, church turn and stock-room fork before any service is earned");
        const auto arrival=cp::PauseObjectiveText(PauseObjective::BellwetherArrival,atPost);
        Check(arrival.starts_with("Take the ramp") && arrival.ends_with(sign) &&
              cp::PauseObjectiveText(PauseObjective::BellwetherShrine,atPost).starts_with("Ask the record keeper"),
              "the local fingerpost supplements the player's current objective");
        visitor.playerX+=11.f;
        Check(!cp::CurrentBellwetherDirections(visitor).atSquare && cp::CurrentPauseObjective(visitor,std::nullopt)==PauseObjective::None &&
              cp::PauseObjectiveText(PauseObjective::BellwetherShrine,cp::CurrentBellwetherDirections(visitor))==noServices,
              "leaving the junction removes the local sign without revealing services");
        visitor.playerX=junction.x;visitor.rescue.equipmentStowed=true;
        Check(cp::CurrentPauseObjective(visitor,std::nullopt)==PauseObjective::None,
              "the local sign is unavailable during a traversal");
        visitor.rescue.equipmentStowed=false;
        for (const auto& [x, z] : bellwether::kHouseBStations) {
            visitor.playerX=x;visitor.playerZ=z;
            const auto local=cp::CurrentPauseObjective(visitor,std::nullopt);
            const auto atFork=cp::CurrentBellwetherDirections(visitor);
            const auto page=cp::PauseObjectiveText(local,atFork);
            Check(local==PauseObjective::BellwetherStockRoom && atFork.nearStockRoom &&
                  page.find("ledger is beside the oil lamp")!=page.npos &&
                  page.find("Follow the same ramp back to the road")!=page.npos,
                  "the entire authored stock-room route offers the optional ledger and return directions");
            const auto arrival=cp::PauseObjectiveText(PauseObjective::BellwetherArrival,atFork);
            Check(arrival.starts_with("Follow the road to the covered well") && arrival.ends_with(page),
                  "the optional stock-room directions follow the active tavern guidance");
        }
        visitor.playerGrounded=false;
        Check(cp::CurrentPauseObjective(visitor,std::nullopt)==PauseObjective::None,
              "stock-room hints require grounded village movement");
        visitor.playerGrounded=true;
        constexpr auto church=horde::gameplay::traversal::kBellwetherTavernRoute[
            horde::gameplay::traversal::kBellwetherChurchJunction];
        visitor.playerX=church.x;visitor.playerZ=church.z;
        Check(!cp::CurrentBellwetherDirections(visitor).nearStockRoom &&
              cp::CurrentPauseObjective(visitor,std::nullopt)==PauseObjective::None,
              "the stock-room hint stays on its own fork beyond the main church junction");
    }
    for(const auto objective:{PauseObjective::BellwetherArrival,PauseObjective::BellwetherHearth}) {
        Check(cp::PauseObjectiveText(objective,directions)==cp::PauseObjectiveText(objective),
              "arrival guidance keeps services hidden until after Talk");
    }
    Check(noServices.find("Shore practice:")==std::string::npos &&
          noServices.find("MILL signs")==std::string::npos &&
          opening.find("Shore practice: Meet the salvager at the river fork.")!=std::string::npos &&
          opening.find("For a breathing rig, follow the MILL signs east")!=std::string::npos,
          "a staffed hub advertises both eastern preparations before the first shrine visit");
    const auto shoreOnly=cp::PauseObjectiveText(PauseObjective::BellwetherExpeditions,{.shorePracticeAvailable=true});
    const auto millOnly=cp::PauseObjectiveText(PauseObjective::BellwetherShrine,{.millServiceAvailable=true});
    Check(shoreOnly.find("MILL signs")==std::string::npos &&
          millOnly.find("Shore practice:")==std::string::npos &&
          shoreOnly.find("Meet the salvager")!=std::string::npos && millOnly.find("artificer's workbench")!=std::string::npos,
          "single-specialist builds advertise the service they can complete");
    for(const auto& [stage,expected]:std::array{
            std::pair{bellwether::ShorePracticeStage::FindDryMark,"Follow the causeway to the dry mark"},
            std::pair{bellwether::ShorePracticeStage::EnterShallows,"From the dry mark, wade to the river rail"},
            std::pair{bellwether::ShorePracticeStage::Retreat,"Return from the shallows to the dry mark"},
            std::pair{bellwether::ShorePracticeStage::ReportBack,"Return to the salvager at the river fork"},
            std::pair{bellwether::ShorePracticeStage::RecoverBreath,"Catch your breath on the dry mark"}}) {
        directions.shorePracticeStage=stage;
        const auto text=cp::PauseObjectiveText(PauseObjective::BellwetherShrine,directions);
        Check(text.find(expected)!=std::string::npos,"directions follow the current shore-practice stage");
    }
    directions.shorePracticeStage=bellwether::ShorePracticeStage::Idle;
    directions.shorePracticeCompleted=true;
    const auto completedShore=cp::PauseObjectiveText(PauseObjective::BellwetherShrine,directions);
    Check(completedShore.find("Shore practice: Complete. Breath control learned.")!=std::string::npos,
          "directions report saved shore-practice completion");
    directions.purse.ordinarySilver=cp::OrdinarySilverProgress::Carried;
    for(const auto objective:{PauseObjective::BellwetherLowerStone,PauseObjective::BellwetherLantern,PauseObjective::BellwetherArchive,
                              PauseObjective::BellwetherRegister}) {
        Check(cp::PauseObjectiveText(objective,directions).find("sell it at the stall west of the square")!=std::string::npos,
              "carried silver keeps its sale directions through the church objectives");
    }
    const cp::BellwetherDirections completedWithoutServices{
        .ward=cp::AirWardDirections::Learned,.mill=bellwether::MillPreparation::RigTested,.shorePracticeCompleted=true};
    const auto completed=cp::PauseObjectiveText(PauseObjective::BellwetherExpeditions,completedWithoutServices);
    Check(completed.find("Air ward learned")!=std::string::npos &&
          completed.find("Breathing rig passed")!=std::string::npos &&
          completed.find("Breath control learned")!=std::string::npos &&
          completed.find("Visit the salvager")==std::string::npos &&
          cp::PauseObjectiveText(PauseObjective::Lookout,directions)==cp::kLookoutObjectiveText,
          "earned preparations remain visible without their resident packs and the forest page remains spoiler-free");
    const auto directory=std::filesystem::path(HORDE_RT_SOURCE_DIR)/"assets/models/world/runtime/chapter-terrain-v1";
    horde::scene::assets::AssetManifest manifest;horde::scene::assets::StaticMeshAsset mesh;std::string error;
    if(!horde::scene::assets::AssetManifest::Load(directory/"asset.manifest.json",manifest,error) ||
       !horde::scene::assets::StaticMeshAsset::Load(directory/"chapter-terrain-lod0.runtime.glb",manifest,mesh,error)) {
        std::cerr<<"real chapter asset load failed: "<<error<<'\n';return 1;
    }
    const auto terrain=horde::scene::PrepareChapterTerrainSurface(mesh,error);
    if(!terrain) {std::cerr<<"real chapter support preparation failed: "<<error<<'\n';return 1;}
    if(argc==2 && std::string_view(argv[1])=="--revival-restore") {
        RevivalRestoreProfile(terrain);return failures?1:0;
    }
    return RunCheckpointCases(terrain);
}

namespace {
// Keep ordinary and revival fixtures in separate call frames. Each suite
// constructs full simulations; only the requested suite needs that stack.
void RunOrdinaryRestoreTransactions(const std::shared_ptr<const TriangleSupportSurface>& terrain) {
    std::string error;
    constexpr float pi=3.14159265358979323846f;
    Check(KitCompassFrame(0.0f)==0 && KitCompassFrame(2.0f*pi)==0,
        "compass zero and one full turn keep the north tile");
    Check(KitCompassFrame(pi*.5f)==16 && KitCompassFrame(pi)==32 &&
          KitCompassFrame(-pi*.5f)==48,
        "compass cardinal quarter turns use the surveyed clockwise tile order");
    Check(KitCompassFrame(-.01f)==0 && KitCompassFrame(2.0f*pi-.01f)==0 &&
          KitCompassFrame(.01f)==0 && KitCompassFrame(2.0f*pi+.01f)==0,
        "compass remains continuous on both sides of the north wrap");
    for(int tile=0;tile<64;++tile) {
        const float centre=2.0f*pi*(static_cast<float>(tile)+.5f)/64.0f;
        const int before=KitCompassFrame(centre-.01f), after=KitCompassFrame(centre+.01f);
        const int delta=(after-before+64)%64;
        Check(delta<=1 || delta>=63,"compass neighbouring angles do not jump across unrelated tiles");
    }
    // Logical restoration and subsequent ordinary ticks, not a claim of a
    // naturally earned phone victory. A bypass never invents defeated guards.
    for(int a:{0,1,2})for(int b:{0,1,2}) {
        auto c=Record(true);c.schema=5;c.flaskRecorded=true;c.flask={false,1};
        c.guardHealth={a,b};c.defeatedGuards=(a==0?1u:0u)|(b==0?2u:0u);
        auto config=ProductionGameSimulationConfig();config.healingFlask1_7=true;
        config.skeletonRevival1_7=true;config.sequentialPractice1_7=true;
        GameSimulation game(config);
        Check(game.ConfigureSkeletonRevivalPresentation(2,89.f/30.f,1.5f),"bypass restoration has real admitted clip durations");
        if(!Restore(game,c,terrain)) {Check(false,"safe exterior survivor record restores on imported terrain");continue;}
        const auto& loaded=game.Snapshot();
        Check(loaded.skeletonEnemies[0].health==a && loaded.skeletonEnemies[1].health==b &&
              loaded.skeletonEnemies[0].dead==(a==0) && loaded.skeletonEnemies[1].dead==(b==0),
              "restoration preserves exact guard health and individual deaths");
        Check((a==0 && b==0) ? loaded.openingEncounterComplete:!loaded.openingEncounterComplete,
              "an exterior escape never fabricates opening-combat completion");
        Check(loaded.combatTeaching.stage==TutorialStage::Skipped && !loaded.combatTeaching.safePractice &&
              loaded.lich.phase==LichPhase::Dead && loaded.skeletonRevival.consumed,
              "safe exterior restoration keeps dead Keeper and skipped protection without a new revival");
        InputSnapshot neutral;neutral.damageEnabled=false;neutral.yawRadians=c.yaw;
        for(int tick=0;tick<120;++tick)game.StepFixed(neutral,1.f/60.f,tick+1);
        bool cry=false;for(const auto& event:game.Events().Events())cry|=event.type==GameplayEventType::LichRevivalCry;
        Check(!cry && game.Snapshot().skeletonEnemies[0].health==a && game.Snapshot().skeletonEnemies[1].health==b,
              "ordinary exterior continuation cannot revive a bypassed guard or heal existing injury");
        const auto captured=game.CaptureAuthoredCampaignBoundary(cp::CheckpointId::SafeExit);
        Check(captured && captured->defeatedGuards==c.defeatedGuards &&
              (c.defeatedGuards==3 || (captured->schema==5 && captured->guardHealth==c.guardHealth)),
              "safe exterior checkpoint refresh retains surviving guards rather than blocking all saves");
        Check(!game.CaptureAuthoredCampaignBoundary(cp::CheckpointId::LowerClaimed),
              "exterior capture cannot substitute unsafe lower-room recovery");
    }
    // The initial records are ordinary validated logical values. Neither side
    // of these round trips imports a development/debug capture checkpoint.
    for(bool upper:{false,true}) for(int vitality:{1,2,3}) for(bool half:{false,true}) {
        auto c=Record(upper);c.schema=2;c.vitality=vitality;c.halfHeart=half;
        GameSimulation game(ProductionGameSimulationConfig());
        Check(Restore(game,c,terrain),"schema2 health restores at both earned safe anchors");
        Check(game.Snapshot().playerVitals.vitality==vitality &&
              game.Snapshot().playerVitals.halfHeart==half,"restore preserves exact fractional health");
        const auto captured=game.CaptureCampaignCheckpoint(c.id);
        Check(captured && captured->vitality==vitality && captured->halfHeart==half &&
              captured->schema==(half?2u:1u),"capture preserves half health and uses legacy schema only when lossless");
    }
    for(bool upper:{false,true}) for(int vitality:{1,2,3}) for(bool stowed:{false,true}) for(bool high:{false,true}) {
        auto c=Record(upper);c.vitality=vitality;c.swordStowed=stowed;c.lanternHigh=high;
        c.yaw=.37f;c.pitch=-.12f;
        Check(cp::Validate(c),"authored safe-boundary record validates");
        GameSimulation first(ProductionGameSimulationConfig());
        if(!Restore(first,c,terrain)) {Check(false,"fresh production restore commits on actual terrain");continue;}
        CheckClean(first.Snapshot());
        Check(first.Snapshot().playerVitals.vitality==vitality,"restore preserves one, two or three hearts");
        Check(first.Snapshot().worldRoute.current==c.zone && first.Snapshot().rescue.exteriorSide==upper &&
            first.Snapshot().rescue.firstAscentCompleted==c.firstAscentCompleted,"restore selects the saved safe side");
        Check(first.Snapshot().heldItems[1].parentMode==(stowed?items::HeldItemParentMode::BodyStow:items::HeldItemParentMode::HandSocket) &&
            first.Snapshot().interaction.heldLightPose==(high?interactions::HeldLightPose::High:interactions::HeldLightPose::Low),
            "sword socket and lantern pose preserve saved equipment");
        if(upper) Check(first.Snapshot().chapterCompanion.grounded,"safe-exit Kit is grounded on imported terrain");
        const auto captured=first.CaptureCampaignCheckpoint(c.id);
        Check(captured && SameRecord(*captured,c),"actual restored simulation captures the complete logical record");
        Check(!first.CaptureCampaignCheckpoint(upper?cp::CheckpointId::LowerClaimed:cp::CheckpointId::SafeExit),
            "capture cannot substitute the other safe boundary");
        if(!captured) continue;
        GameSimulation second(ProductionGameSimulationConfig());
        Check(Restore(second,*captured,terrain),"captured record restores into a second fresh production simulation");
        const auto again=second.CaptureCampaignCheckpoint(c.id);
        Check(again && SameRecord(*again,*captured),"fresh simulation capture/restore/capture is lossless");
        CheckClean(second.Snapshot());
    }
    {
        auto config=ProductionGameSimulationConfig();
        config.playerStartX=-1.80f;config.playerStartZ=-15.2f;
        config.playerStartYawRadians=-1.57079632679f;
        GameSimulation walking(config);
        InputSnapshot in;in.damageEnabled=false;in.moveForward=1;
        in.yawRadians=config.playerStartYawRadians;in.pitchRadians=.1f;
        for(int tick=0;tick<90;++tick) walking.StepFixed(in);
        const auto drop=walking.Snapshot().torchFailure;
        Check(drop.phase==TorchFailurePhase::Settled && !drop.heldByPlayer &&
            !IsTorchFailureTriggerPosition(drop.droppedX,drop.droppedZ),
            "ordinary walking releases the torch beyond the drench trigger rectangle");
        for(bool upper:{false,true}) {
            auto c=Record(upper);c.torchDropX=drop.droppedX;c.torchDropZ=drop.droppedZ;
            c.torchDropYaw=drop.droppedYawRadians;c.torchDropPitch=drop.droppedViewPitchRadians;
            Check(cp::Validate(c),"ordinary moving torch release is a valid logical anchor");
            GameSimulation loaded(ProductionGameSimulationConfig());
            if(!Restore(loaded,c,terrain)) {Check(false,"moving-release checkpoint restores");continue;}
            const auto settled=loaded.Snapshot().torchFailure;
            Check(settled.triggered && !settled.heldByPlayer && settled.phase==TorchFailurePhase::Settled &&
                settled.flameStrength==0 && settled.fallProgress==1 && settled.leftArmLowerBlend==1 &&
                settled.droppedX==drop.droppedX && settled.droppedZ==drop.droppedZ &&
                settled.droppedYawRadians==drop.droppedYawRadians && settled.droppedViewPitchRadians==drop.droppedViewPitchRadians,
                "restore reconstructs a settled nonemitting torch at the actual moving release anchor");
            const auto captured=loaded.CaptureCampaignCheckpoint(c.id);
            Check(captured && SameRecord(*captured,c),"moving-release anchor survives actual safe-boundary capture");
        }
    }
    {
        GameSimulation sim(ProductionGameSimulationConfig());const auto c=Record();
        const auto token=sim.BeginCampaignRestore(c);InputSnapshot held;
        held.commands.attack=4;held.moveForward=1;
        Check(token && sim.CommitCampaignRestore(*token,{token->worldGeneration,c.zone},terrain,held,100),
            "replacement checkpoint setup commits behind a live input barrier");
        Check(sim.Snapshot().inputPublicationSequence==100 && sim.Snapshot().lastConsumedAttackSequence==4,
            "restore snapshot identifies the coherent current input whose commands it consumed");
        const auto* replacement=FindDevelopmentCheckpoint("chapter-keeper-death-held");
        Check(replacement!=nullptr,"accepted replacement fixture exists");
        if(replacement) {Check(StageDevelopmentCheckpointForScene(sim,*replacement,[&]{
            const auto generation=sim.Snapshot().worldRoute.generation;
            sim.PublishChapterTerrain({generation,WorldZoneId::TombExterior},terrain);
        }),"explicit authored checkpoint replacement stages successfully");
        Check(!sim.Snapshot().paused && sim.Snapshot().playerX==replacement->cameraX &&
            sim.Snapshot().playerZ==replacement->cameraZ && sim.Snapshot().playerYawRadians==replacement->yaw,
            "explicit authored replacement reaches its requested pose without the prior load input barrier");}
    }
    for(bool upper:{false,true}) {
        GameSimulation sim(ProductionGameSimulationConfig());const auto c=Record(upper);
        Check(Restore(sim,c,terrain),"interrupted traversal setup restores a committed safe side");
        const auto safe=sim.CaptureCampaignCheckpoint(c.id);
        const auto destination=upper?WorldZoneId::Dungeon:WorldZoneId::TombExterior;
        const WorldZoneToken ready{sim.Snapshot().worldRoute.generation,destination};
        Check(upper?sim.PublishWorldZoneReadiness(ready,ZoneReadiness::Ready):sim.PublishChapterTerrain(ready,terrain),
            "traversal destination receives its owner readiness publication");
        InputSnapshot in;in.damageEnabled=false;in.yawRadians=c.yaw;in.pitchRadians=c.pitch;
        ++in.commands.interact;sim.StepFixed(in);
        Check(sim.Snapshot().rescue.equipmentStowed,"context interaction begins real ascent or return descent");
        Check(!sim.CaptureCampaignCheckpoint(cp::CheckpointId::LowerClaimed) &&
            !sim.CaptureCampaignCheckpoint(cp::CheckpointId::SafeExit),"mid-rope state cannot become a safe checkpoint");
        Check(safe && Restore(sim,*safe,terrain,in),"interrupted traversal restores the retained committed side");
        Check(sim.Snapshot().rescue.exteriorSide==upper && sim.Snapshot().rescue.firstAscentCompleted==upper,
            "interrupted first ascent returns lower and interrupted return descent returns exterior");
        const WorldZoneToken nextReady{sim.Snapshot().worldRoute.generation,destination};
        Check(upper?sim.PublishWorldZoneReadiness(nextReady,ZoneReadiness::Ready):sim.PublishChapterTerrain(nextReady,terrain),
            "restored traversal prepares the other side again");
        ++in.commands.interact;sim.StepFixed(in);
        for(int tick=0;tick<1800 && sim.Snapshot().rescue.equipmentStowed;++tick) sim.StepFixed(in);
        Check(!sim.Snapshot().rescue.equipmentStowed && sim.Snapshot().rescue.exteriorSide!=upper &&
            sim.Snapshot().playerGrounded && sim.Snapshot().rescue.firstAscentCompleted &&
            sim.Snapshot().rescue.claimCount==1 && sim.Snapshot().rescue.deploymentCount==1,
            "reconstructed rope completes ordinary ascent or descent without duplicating claim/deployment");
    }
    {
        GameSimulation sim(ProductionGameSimulationConfig());auto c=Record();c.swordStowed=false;
        Check(Restore(sim,c,terrain),"drawn-sword checkpoint loads its saved equipment");
        sim.ResetRoute();
        Check(sim.Snapshot().heldItems[1].parentMode==items::HeldItemParentMode::BodyStow,
            "loading drawn equipment preserves the production new-game stowed policy");
    }
    {
        GameSimulation sim(ProductionGameSimulationConfig());const auto c=Record();
        InputSnapshot old;old.damageEnabled=false;old.moveForward=1;old.moveStrafe=1;old.runHeld=true;
        old.yawRadians=2;old.pitchRadians=.2f;old.hasAuthoritativePlayerPose=true;
        old.authoritativePlayerX=5;old.authoritativePlayerZ=5;old.commands.attack=9;
        const auto token=sim.BeginCampaignRestore(c);
        Check(token && sim.CommitCampaignRestore(*token,{token->worldGeneration,c.zone},terrain,old,100),
            "restore consumes coherent input publication identity");
        sim.StepFixed(old,static_cast<float>(FixedStepRunner::kFixedDeltaSeconds),100);
        sim.AdvanceFrame(old,.05,100);
        Check(sim.Snapshot().paused && sim.Snapshot().playerX==c.position.x && sim.Snapshot().playerZ==c.position.z &&
            sim.Snapshot().playerYawRadians==c.yaw && sim.Snapshot().playerPitchRadians==c.pitch,
            "repeated old publication cannot move, teleport or turn restored player");
        auto neutral=old;neutral.moveForward=neutral.moveStrafe=0;neutral.runHeld=false;
        neutral.hasAuthoritativePlayerPose=false;neutral.yawRadians=c.yaw;neutral.pitchRadians=c.pitch;
        sim.AdvanceFrame(neutral,.02,100);
        Check(sim.Snapshot().paused,"neutral controls cannot borrow the stale publication identity");
        auto heldGuard=neutral;heldGuard.guardHeld=true;
        sim.AdvanceFrame(heldGuard,.02,101);
        Check(sim.Snapshot().paused,"fresh held guard cannot release campaign load or grant a buffered defense");
        sim.AdvanceFrame(neutral,.02,102);
        Check(!sim.Snapshot().paused && sim.Snapshot().playerX==c.position.x && sim.Snapshot().playerZ==c.position.z,
            "fresh neutral rebased publication resumes without movement debt");
        neutral.moveForward=.2f;sim.StepFixed(neutral,static_cast<float>(FixedStepRunner::kFixedDeltaSeconds),103);
        Check(sim.Snapshot().playerMovementSpeedMetresPerSecond>0,"new controls work after the restore input barrier");
    }
    {
        GameSimulation sim(ProductionGameSimulationConfig());const auto c=Record();
        Check(Restore(sim,c,terrain),"capture admission setup restores lower side");
        const auto pending=sim.BeginCampaignRestore(c);
        Check(pending && !sim.CaptureCampaignCheckpoint(c.id),"capture rejects pending restore");
        sim.CancelCampaignRestore();
        const auto generation=sim.Snapshot().worldRoute.generation;
        Check(sim.HoldStaticDetailLease({71,generation,c.position.x-1,c.position.x+1,c.position.z-1,c.position.z+1,false}),
            "capture admission acquires a real lower-side static resource lease");
        Check(!sim.CaptureCampaignCheckpoint(c.id) && !sim.BeginCampaignRestore(c),
            "capture and restore reject a live static resource lease");
        Check(sim.ReleaseStaticDetailLease(71),"capture admission releases its own resource lease");
        InputSnapshot move;move.damageEnabled=false;move.moveForward=.2f;move.yawRadians=c.yaw;
        auto neutral=move;neutral.moveForward=0;sim.StepFixed(neutral);
        sim.StepFixed(move);
        Check(sim.Snapshot().playerMovementSpeedMetresPerSecond>0 && !sim.CaptureCampaignCheckpoint(c.id),
            "capture rejects live movement even near the authored safe landing");
        sim.InvalidateWorldZoneReadiness();
        Check(!sim.CaptureCampaignCheckpoint(c.id),"invalidated terrain readiness cannot capture");
    }
    {
        GameSimulation sim(ProductionGameSimulationConfig());const auto c=Record(true);
        const auto before=sim.Snapshot();auto token=sim.BeginCampaignRestore(c);
        Check(bool(token),"readiness rejection setup begins");
        if(token) {
            const auto reject=[&](cp::RestoreToken request,WorldZoneToken ready,std::shared_ptr<const TriangleSupportSurface> surface) {
                Check(!sim.CommitCampaignRestore(request,ready,std::move(surface),{}),"wrong readiness/load identity or support rejects commit");
                Check(SameSession(before,sim.Snapshot()),"failed preparation preserves the live session");
            };
            auto stale=*token;++stale.request;reject(stale,{token->worldGeneration,c.zone},terrain);
            reject(*token,{token->worldGeneration-1,c.zone},terrain);
            reject(*token,{token->worldGeneration,WorldZoneId::Dungeon},terrain);
            reject(*token,{token->worldGeneration,c.zone},nullptr);
            const std::array<TriangleSupportSurface::Triangle,2> flat{{
                {{{{-100,7,-100},{-100,7,100},{100,7,100}}}},
                {{{{-100,7,-100},{100,7,100},{100,7,-100}}}}
            }};
            const auto wrongHeight=TriangleSupportSurface::Build(flat,error);
            Check(bool(wrongHeight),"wrong-support test surface builds");
            reject(*token,{token->worldGeneration,c.zone},wrongHeight);
            Check(sim.CommitCampaignRestore(*token,{token->worldGeneration,c.zone},terrain,{}),
                "rejected preparation leaves the valid pending restore usable");
            const auto committed=sim.Snapshot();
            Check(!sim.CommitCampaignRestore(*token,{token->worldGeneration,c.zone},terrain,{}) && SameSession(committed,sim.Snapshot()),
                "completed load token cannot apply twice");
        }
        const auto old=sim.BeginCampaignRestore(c),newer=sim.BeginCampaignRestore(Record());
        Check(old && newer && old->request!=newer->request,"replacement restore gets a new load identity");
        if(old&&newer) {
            const auto live=sim.Snapshot();
            Check(!sim.CommitCampaignRestore(*old,{old->worldGeneration,c.zone},terrain,{}) && SameSession(live,sim.Snapshot()),
                "replaced load request cannot mutate the session");
            Check(!sim.CommitCampaignRestore(*newer,{old->worldGeneration,WorldZoneId::Dungeon},terrain,{}) && SameSession(live,sim.Snapshot()),
                "new request cannot borrow a replaced request readiness generation");
            Check(sim.CommitCampaignRestore(*newer,{newer->worldGeneration,WorldZoneId::Dungeon},terrain,{}),
                "replacement lower-side restore remains usable");
        }
        auto resetToken=sim.BeginCampaignRestore(c);sim.ResetRoute();const auto reset=sim.Snapshot();
        Check(resetToken && !sim.CommitCampaignRestore(*resetToken,{resetToken->worldGeneration,c.zone},terrain,{}) && SameSession(reset,sim.Snapshot()),
            "route reset cancels pending restore and stale readiness");
        const auto cancel=sim.BeginCampaignRestore(c);sim.CancelCampaignRestore();
        Check(cancel && !sim.CommitCampaignRestore(*cancel,{cancel->worldGeneration,c.zone},terrain,{}),"explicit cancellation rejects late commit");
    }
    {
        GameSimulation sim(ProductionGameSimulationConfig());const auto good=Record();
        const auto pending=sim.BeginCampaignRestore(good);const auto before=sim.Snapshot();
        auto future=good;future.schema=3;future.halfHeart=true;future.flask={true,2};
        Check(cp::Validate(future),"schema3 is a valid codec value with exact flask resources");
        Check(!sim.BeginCampaignRestore(future) && SameSession(before,sim.Snapshot()),
            "runtime without flask ownership rejects schema3 without losing resources or mutating session");
        const auto reject=[&](const cp::Checkpoint& bad) {
            Check(!cp::Validate(bad) && !sim.BeginCampaignRestore(bad),"malformed record is rejected before preparation");
            Check(SameSession(before,sim.Snapshot()),"malformed record does not mutate live state");
        };
        future.schema=4;future.flaskRecorded=true;future.savedAtUnixSeconds=1767225600;
        Check(cp::Validate(future) && !sim.BeginCampaignRestore(future) && SameSession(before,sim.Snapshot()),
            "dated resource records retain the unadmitted flask boundary");
        auto dated=good;dated.schema=4;dated.savedAtUnixSeconds=1767225600;
        GameSimulation datedGame(ProductionGameSimulationConfig());
        Check(cp::Validate(dated) && Restore(datedGame,dated,terrain),"ordinary dated save restores without gated flask ownership");
        auto bad=good;bad.schema=cp::kKitCompassSchema+1;reject(bad);bad=good;bad.contentRevision=2;reject(bad);
        bad=good;bad.id=static_cast<cp::CheckpointId>(9);reject(bad);
        bad=good;bad.zone=WorldZoneId::ForestApproach;reject(bad);
        for(int vitality:{0,4,-1}) {bad=good;bad.vitality=vitality;reject(bad);}
        bad=good;bad.defeatedGuards=1;reject(bad);bad=good;bad.keeperDefeated=false;reject(bad);
        bad=good;bad.lanternClaimed=false;reject(bad);bad=good;bad.lidOpen=false;reject(bad);
        bad=good;bad.ropeReady=false;reject(bad);bad=good;bad.night=false;reject(bad);
        bad=Record(true);bad.firstAscentCompleted=false;reject(bad);
        bad=good;bad.dialogue=Record(true).dialogue;reject(bad);
        bad=good;bad.position.z+=.2f;reject(bad);bad=good;bad.position.y+=.1f;reject(bad);
        bad=good;bad.pitch=.5f;reject(bad);bad=good;bad.guards[0].x=-100;reject(bad);
        bad=good;bad.torchDropX=100;reject(bad);
        for(float value:{std::numeric_limits<float>::infinity(),std::numeric_limits<float>::quiet_NaN()}) {
            bad=good;bad.position.x=value;reject(bad);bad=good;bad.position.y=value;reject(bad);
            bad=good;bad.position.z=value;reject(bad);bad=good;bad.yaw=value;reject(bad);
            bad=good;bad.pitch=value;reject(bad);bad=good;bad.guards[1].yaw=value;reject(bad);
            bad=good;bad.guards[0].z=value;reject(bad);bad=good;bad.torchDropPitch=value;reject(bad);
        }
        bad=good;bad.dialogue.continuationCount=9;reject(bad);
        Check(pending && sim.CommitCampaignRestore(*pending,{pending->worldGeneration,good.zone},terrain,{}),
            "invalid replacement requests do not cancel a validated pending restore");
    }
}

void RunDialogueForestProgression(const std::shared_ptr<const TriangleSupportSurface>& terrain) {
    std::string error;
    {
        // Interrupted rescue speech must restart and retain the rope response.
        auto c=Record();c.dialogue.activeLine=dlg::Line::RescueFound;
        c.dialogue.continuations[0]=dlg::Line::RescueRope;c.dialogue.continuationCount=1;
        GameSimulation sim(ProductionGameSimulationConfig());
        Check(Restore(sim,c,terrain),"interrupted rescue logical speech restores");
        const auto captured=sim.CaptureCampaignCheckpoint(c.id);
        Check(captured && SameProgress(captured->dialogue,c.dialogue),"unfinished rescue retains its continuation queue");
        InputSnapshot in;in.damageEnabled=false;in.yawRadians=c.yaw;in.pitchRadians=c.pitch;
        ++in.commands.dialogueSkip;sim.StepFixed(in);
        Check(sim.Snapshot().chapterDialogue.line==dlg::Line::RescueRope,"restored rescue speech continues with rope instruction");
    }
    {
        auto c=Record(true);c.dialogue.activeLine=dlg::Line::ReunionQuestion;
        GameSimulation sim(ProductionGameSimulationConfig());
        Check(Restore(sim,c,terrain),"active Kit speech restores with actual imported terrain/actor");
        const auto loaded=sim.Snapshot();
        const auto anchored=[](const SimulationSnapshot& s) {
            const auto& a=s.chapterDialogue;const auto& kit=s.chapterCompanion;
            return kit.grounded && a.source.x==kit.x && a.source.z==kit.z &&
                a.source.y==kit.y+dlg::kCompanionSpeechHeight && a.listener.x==s.playerX &&
                a.listener.z==s.playerZ && a.listenerYaw==s.playerYawRadians;
        };
        Check(loaded.paused&&anchored(loaded),"first paused restore snapshot binds Kit rather than obsolete reunion point");
        const auto gains=[&](dlg::Tuple source) {
            const auto& a=loaded.chapterDialogue;
            return CalculateSpatialAudio({source.x,source.z,.36f,1,14,source.y},
                {a.listener.x,a.listener.z,a.listenerYaw,a.listener.y},SpatialAudioDomain::ExteriorRoute);
        };
        const auto before=gains({-32,3.6f,-10}),after=gains(loaded.chapterDialogue.source);
        Check(std::abs(after.distance-std::hypot(loaded.chapterCompanion.x-loaded.playerX,
            loaded.chapterCompanion.z-loaded.playerZ))<.00001f && !after.obstructed,
            "restored Kit distance comes from the actual actor even when it is farther than the old point");
        std::cout<<"Kit reunion anchor: listener=("<<loaded.playerX<<','<<loaded.playerZ<<") actor=("
            <<loaded.chapterCompanion.x<<','<<loaded.chapterCompanion.z<<") oldDistance="<<before.distance
            <<" newDistance="<<after.distance<<" oldLR="<<before.left<<','<<before.right
            <<" newLR="<<after.left<<','<<after.right<<'\n';
        InputSnapshot in;in.damageEnabled=false;in.yawRadians=c.yaw;in.pitchRadians=c.pitch;
        sim.StepFixed(in); // release restored input barrier through ordinary neutral input
        const auto started=sim.Snapshot();
        in.moveStrafe=.5f;in.yawRadians+=.4f;
        for(int tick=0;tick<15;++tick) {
            sim.StepFixed(in);
            Check(anchored(sim.Snapshot())&&sim.Snapshot().chapterDialogue.generation==started.chapterDialogue.generation,
                "ordinary live movement/turn updates Kit listener and source in the same snapshot without restarting");
        }
        const auto moved=sim.Snapshot();
        Check(moved.playerX!=started.playerX||moved.playerZ!=started.playerZ,"Kit live anchor check includes actual collision-resolved movement");
        Check(moved.chapterDialogue.elapsed>started.chapterDialogue.elapsed,"spatial changes do not reset the line clock");
        in.paused=true;sim.StepFixed(in);
        const auto paused=sim.Snapshot();
        Check(paused.chapterDialogue.elapsed==moved.chapterDialogue.elapsed &&
            paused.chapterDialogue.generation==moved.chapterDialogue.generation,
            "pause preserves active Kit cursor identity after movement");
        const auto captured=sim.CaptureAuthoredCampaignBoundary(c.id);
        Check(captured&&captured->dialogue.activeLine==dlg::Line::ReunionQuestion,
            "Kit spatial anchors do not alter logical checkpoint speech semantics");
        // Continue from the isolated restored landing with collision-resolved
        // input, not a relocation. This is a seeded post-Keeper host fixture,
        // not natural victory/ascent, endpoint playback or owner listening.
        Check(Restore(sim,c,terrain),"nearby speech comparison independently restores the canonical landing");
        // Restore admits only the destination zone. This CPU fixture already
        // loaded the full chapter terrain above; publish that owner's next-zone
        // readiness explicitly, as the scene adapter does. No story flag changes.
        Check(sim.Snapshot().worldRoute.readiness[static_cast<unsigned>(WorldZoneId::ForestApproach)]==ZoneReadiness::Unprepared,
            "safe-exit restore does not fabricate next-zone resource readiness");
        Check(sim.PublishWorldZoneReadiness({sim.Snapshot().worldRoute.generation,WorldZoneId::ForestApproach},ZoneReadiness::Ready),
            "nearby dialogue CPU owner admits its actual already-loaded chapter terrain");
        in={};in.damageEnabled=false;in.yawRadians=c.yaw;in.pitchRadians=c.pitch;
        sim.StepFixed(in);
        const auto reunion=kWorldRoutePoints[3];
        bool reached=false;
        for(int tick=0;tick<600;++tick) {
            const auto& s=sim.Snapshot();
            const float dx=reunion.x-s.playerX,dz=reunion.z-s.playerZ;
            const float distance=std::hypot(dx,dz);
            if(distance<.008f) {reached=true;break;}
            in.yawRadians=std::atan2(dx,-dz);in.moveForward=std::min(1.0f,distance/.055f);
            sim.StepFixed(in);
        }
        Check(reached,"Kit spatial fixture reaches actual reunion with ordinary collision-resolved movement");
        in.moveForward=0;in.runHeld=false;
        for(int tick=0;tick<600&&sim.Snapshot().chapterDialogue.line!=dlg::Line::ReunionHint;++tick)sim.StepFixed(in);
        const auto near=sim.Snapshot();
        Check(near.chapterDialogue.line==dlg::Line::ReunionHint&&anchored(near),
            "actual logical reminder at reunion starts with current Kit/listener positions");
        const auto mix=[&](dlg::Tuple source) {
            const auto& a=near.chapterDialogue;
            return CalculateSpatialAudio({source.x,source.z,.36f,1,14,source.y},
                {a.listener.x,a.listener.z,a.listenerYaw,a.listener.y},SpatialAudioDomain::ExteriorRoute);
        };
        const auto oldNear=mix({-32,3.6f,-10}),newNear=mix(near.chapterDialogue.source);
        Check(newNear.distance<1.01f&&oldNear.distance>5 && newNear.left+newNear.right>oldNear.left+oldNear.right,
            "reunion reminder no longer attenuates a one-metre Kit as an obsolete five-metre point");
        std::cout<<"Kit nearby reminder: listener=("<<near.playerX<<','<<near.playerZ<<") actor=("
            <<near.chapterCompanion.x<<','<<near.chapterCompanion.z<<") oldDistance="<<oldNear.distance
            <<" newDistance="<<newNear.distance<<" oldLR="<<oldNear.left<<','<<oldNear.right
            <<" newLR="<<newNear.left<<','<<newNear.right<<'\n';
    }
    {
        auto c=Record(true);c.lanternHigh=true;
        InputSnapshot in;in.damageEnabled=false;in.commands.attack=41;in.commands.parry=42;
        in.commands.dodge=43;in.commands.interact=44;in.commands.toggleHeldLightPose=45;
        in.commands.runToggle=46;in.commands.dialogueSkip=47;in.commands.routeReset=48;in.commands.retry=49;
        in.moveForward=1;in.moveStrafe=-1;in.runHeld=true;
        RecordCombatInputEdge(in,CombatInputEdgeKind::Attack,100);
        in.hasAuthoritativePlayerPose=true;in.authoritativePlayerX=5;in.authoritativePlayerZ=5;
        GameSimulation sim(ProductionGameSimulationConfig());
        Check(Restore(sim,c,terrain,in),"pending proof restores while consuming published input floors");
        const auto loaded=sim.Snapshot();CheckClean(loaded);
        Check(loaded.inputMoveForward==0 && loaded.inputMoveStrafe==0,"restore clears inherited continuous movement");
        sim.StepFixed(in);
        Check(sim.Snapshot().paused && sim.Snapshot().playerX==c.position.x && sim.Snapshot().playerZ==c.position.z,
            "unrebased direct-step input stays behind the restore barrier");
        Check(!sim.AcknowledgeChapterPresentation(loaded.tickIndex-1,loaded.chapterDialogue.generation),"old presentation tick cannot acknowledge restored proof");
        in.moveForward=in.moveStrafe=0;in.runHeld=false;in.yawRadians=c.yaw;in.pitchRadians=c.pitch;
        in.hasAuthoritativePlayerPose=false;
        sim.StepFixed(in);CheckClean(sim.Snapshot());
        Check(sim.Snapshot().chapterDialogue.waitingForRaise && !sim.Snapshot().chapterDialogue.proofAccepted,
            "old attack, interaction, skip, run, retry and raise edges do not replay after restore");
        auto shown=sim.Snapshot();
        Check(sim.AcknowledgeChapterPresentation(shown.tickIndex,shown.chapterDialogue.generation),"current high pose can be presented");
        sim.StepFixed(in);
        Check(!sim.Snapshot().chapterDialogue.proofAccepted,"presenting a saved raised pose alone cannot accept proof");
        ++in.commands.toggleHeldLightPose;sim.StepFixed(in); // lower
        const int poseTicks=static_cast<int>(std::ceil(interactions::kHeldLightPoseTransitionSeconds*60))+1;
        for(int tick=0;tick<poseTicks;++tick) sim.StepFixed(in);
        Check(sim.Snapshot().interaction.heldLightPose==interactions::HeldLightPose::Low,
            "saved high lantern completes ordinary lowering before a fresh raise");
        ++in.commands.toggleHeldLightPose;sim.StepFixed(in); // fresh manual raise
        for(int tick=0;tick<poseTicks;++tick) sim.StepFixed(in);
        Check(!sim.Snapshot().chapterDialogue.proofAccepted,"fresh manual raise still needs current presentation");
        shown=sim.Snapshot();
        Check(sim.AcknowledgeChapterPresentation(shown.tickIndex,shown.chapterDialogue.generation),"fresh raised pose accepts matching presentation identity");
        sim.StepFixed(in);
        Check(sim.Snapshot().chapterDialogue.proofAccepted && sim.Snapshot().chapterDialogue.line==dlg::Line::ReunionProof,
            "fresh manual raise plus presentation accepts restored pending proof");
    }
    {
        auto c=Record(true);c.dialogue.waitingForRaise=false;c.dialogue.proofAccepted=true;
        c.dialogue.activeLine=dlg::Line::ReunionProof;c.dialogue.continuations[0]=dlg::Line::ReunionFirstPiece;
        c.dialogue.continuations[1]=dlg::Line::ReunionDepart;c.dialogue.continuationCount=2;
        GameSimulation sim(ProductionGameSimulationConfig());Check(Restore(sim,c,terrain),"accepted unfinished proof restores");
        const auto old=sim.Snapshot();
        auto captured=sim.CaptureCampaignCheckpoint(c.id);
        Check(captured && SameProgress(captured->dialogue,c.dialogue),"accepted proof retains both ordered response continuations");
        InputSnapshot in;in.damageEnabled=false;in.commands.dialogueSkip=80;in.yawRadians=c.yaw;in.pitchRadians=c.pitch;
        Check(captured && Restore(sim,*captured,terrain,in),"same-session load refreshes callback and input identities");
        const auto fresh=sim.Snapshot();
        Check(fresh.chapterDialogue.generation>old.chapterDialogue.generation && fresh.tickIndex>old.tickIndex &&
            fresh.rescue.generation>old.rescue.generation && fresh.chapterCompanion.generation>old.chapterCompanion.generation,
            "load creates fresh dialogue, presentation, traversal and companion identities");
        Check(!sim.AcknowledgeChapterPresentation(old.tickIndex,old.chapterDialogue.generation),"pre-load presentation receipt is stale");
        in.dialogueCompletionLine=static_cast<std::uint32_t>(old.chapterDialogue.line);
        in.dialogueCompletionGeneration=old.chapterDialogue.generation;sim.StepFixed(in);
        Check(sim.Snapshot().chapterDialogue.line==dlg::Line::ReunionProof,"pre-load audio callback and skip do not finish restored line");
        in.dialogueCompletionGeneration=0;
        ++in.commands.dialogueSkip;sim.StepFixed(in);
        Check(sim.Snapshot().chapterDialogue.line==dlg::Line::ReunionFirstPiece,"accepted proof continues to first piece exactly once");
        ++in.commands.dialogueSkip;sim.StepFixed(in);
        Check(sim.Snapshot().chapterDialogue.line==dlg::Line::ReunionDepart,"accepted proof continues to departure in order");
        ++in.commands.dialogueSkip;sim.StepFixed(in);
        Check(sim.Snapshot().chapterDialogue.proofAccepted && sim.Snapshot().chapterDialogue.line==dlg::Line::None,
            "completed reunion retains accepted proof without replay");
        captured=sim.CaptureCampaignCheckpoint(c.id);
        GameSimulation completed(ProductionGameSimulationConfig());
        Check(captured && Restore(completed,*captured,terrain),"completed reunion round trips through fresh simulation");
        InputSnapshot neutral;neutral.yawRadians=c.yaw;neutral.pitchRadians=c.pitch;completed.StepFixed(neutral);
        Check(completed.Snapshot().chapterDialogue.proofAccepted && completed.Snapshot().chapterDialogue.line==dlg::Line::None,
            "completed reunion does not replay lesson after reload");
    }
    for(int vitality:{1,2,3}) for(bool stowed:{false,true}) for(bool high:{false,true}) {
        auto c=Endpoint(*terrain);c.vitality=vitality;c.swordStowed=stowed;c.lanternHigh=high;
        GameSimulation sim(ProductionGameSimulationConfig());
        if(!Restore(sim,c,terrain)) {Check(false,"forest endpoint restores into fresh production simulation");continue;}
        const auto loaded=sim.Snapshot();CheckClean(loaded);
        Check(cp::LookoutObjectiveAvailable(loaded,sim.LatestCampaignBoundary()),
            "completed grounded lookout restore permits an explicit objective request");
        auto approach=loaded;approach.playerX=kPrivateChapterDemoEndpoint.x;approach.playerZ=kPrivateChapterDemoEndpoint.z;
        approach.worldRoute.current=WorldZoneId::TombExterior;
        Check(cp::LookoutObjectiveAvailable(approach,sim.LatestCampaignBoundary()),
              "completed objective remains available at temporary approach closure after restore");
        approach.playerX=24.1964f;approach.playerZ=53.1504f;
        Check(cp::LookoutObjectiveAvailable(approach,sim.LatestCampaignBoundary()),
              "temporary endpoint explanation remains reopenable at actual timber stopped position");
        approach.playerX=28.f;approach.playerZ=58.f;
        Check(!cp::LookoutObjectiveAvailable(approach,sim.LatestCampaignBoundary()),
              "endpoint objective does not extend into the unfinished village");
        auto unavailable=loaded;unavailable.playerAlive=false;
        Check(!cp::LookoutObjectiveAvailable(unavailable,sim.LatestCampaignBoundary()) &&
            !cp::LookoutObjectiveAvailable(loaded,std::nullopt),
            "death or an unearned boundary cannot expose a chapter-completion panel");
        unavailable=loaded;unavailable.chapterDialogue.line=dlg::Line::ForestVillage;
        Check(!cp::LookoutObjectiveAvailable(unavailable,sim.LatestCampaignBoundary()),
            "active final speech keeps the optional objective unavailable");
        unavailable=loaded;unavailable.playerX-=3.f;
        Check(!cp::LookoutObjectiveAvailable(unavailable,sim.LatestCampaignBoundary()),
            "the completed objective does not follow the player away from the lookout");
        unavailable=loaded;unavailable.worldRoute.readiness[static_cast<std::size_t>(WorldZoneId::Lookout)]=ZoneReadiness::Preparing;
        Check(!cp::LookoutObjectiveAvailable(unavailable,sim.LatestCampaignBoundary()),
            "unready resources cannot expose the lookout panel");
        const auto playerGround=tr::ChapterExteriorSupport(terrain.get(),c.position.x,c.position.z);
        const auto kitGround=terrain->Query(c.position.x+1.f,c.position.z);
        Check(loaded.worldRoute.current==WorldZoneId::Lookout && loaded.rescue.exteriorSide &&
            loaded.rescue.firstAscentCompleted && loaded.playerSupportWorldY==c.position.y &&
            loaded.playerVitals.vitality==vitality,"forest restore retains actual support, exterior progression and saved hearts");
        Check(playerGround.grounded && loaded.playerSupportId==playerGround.id &&
            loaded.playerSupportId!=static_cast<PlayerSupportId>(130) && loaded.playerSupportSurface==playerGround.surface,
            "restored forest support identity/surface comes from the actual triangle rather than summit id 130");
        Check(kitGround.found && loaded.chapterCompanion.grounded && !loaded.chapterCompanion.walking &&
            loaded.chapterCompanion.waypoint==kWorldRoutePoints.size() &&
            std::abs(loaded.chapterCompanion.x-(c.position.x+1.f))<.001f &&
            std::abs(loaded.chapterCompanion.z-c.position.z)<.001f &&
            std::abs(loaded.chapterCompanion.y-kitGround.worldY)<.001f,
            "forest restore places Kit at its completed grounded endpoint rather than the reunion");
        Check(loaded.heldItems[1].parentMode==(stowed?items::HeldItemParentMode::BodyStow:items::HeldItemParentMode::HandSocket) &&
            (loaded.interaction.heldLightPose==interactions::HeldLightPose::High)==high,
            "endpoint restore preserves sword attachment and lantern pose");
        const auto captured=sim.CaptureCampaignCheckpoint(c.id);
        Check(captured && SameRecord(*captured,c),"forest endpoint capture/restore preserves every logical value");
        InputSnapshot in;in.damageEnabled=false;in.yawRadians=c.yaw;in.pitchRadians=c.pitch;
        for(int tick=0;tick<180;++tick)sim.StepFixed(in);
        const auto after=sim.Snapshot();
        Check(after.chapterDialogue.line==dlg::Line::None && after.chapterDialogue.proofAccepted &&
            after.chapterDialogue.forestNightConsumed && after.chapterDialogue.forestWaystoneConsumed &&
            after.chapterDialogue.forestClueConsumed && after.chapterDialogue.forestVillageConsumed &&
            after.chapterCompanion.waypoint==kWorldRoutePoints.size() && !after.chapterCompanion.walking,
            "loaded endpoint neither replays completed speech nor sends Kit walking from the reunion");
    }
    {
        auto legacy=Record();
        Check(cp::Validate(legacy) && !legacy.kitCompassOwned,
            "pre-compass checkpoints remain valid with ownership absent");
        auto compass=Endpoint(*terrain);
        compass.schema=cp::kKitCompassSchema;compass.kitCompassOwned=true;
        compass.bellwetherAnkleAssessed=true;
        Check(cp::Validate(compass),"schema22 compass ownership is valid after the completed ankle assessment");
        auto invalid=compass;invalid.contentRevision=1;
        Check(!cp::Validate(invalid),"compass ownership cannot appear before the Bellwether campaign facts");
    }
    for(bool upper:{false,true}) {
        auto c=Endpoint(*terrain);c.id=upper?cp::CheckpointId::SafeExit:cp::CheckpointId::LowerClaimed;
        c.zone=upper?WorldZoneId::TombExterior:WorldZoneId::Dungeon;
        c.position=upper?tr::kExteriorLanding:tr::kLowerLanding;c.yaw=upper?0.f:-1.57079632679f;c.pitch=0;
        GameSimulation sim(ProductionGameSimulationConfig());
        Check(Restore(sim,c,terrain),"completed forest content restores at either later rope safe side");
        const auto captured=sim.CaptureCampaignCheckpoint(c.id);
        Check(captured && SameRecord(*captured,c),"returned safe-side capture keeps completed forest content revision 2");
        Check(sim.Snapshot().rescue.exteriorSide==upper && sim.Snapshot().chapterCompanion.grounded &&
            sim.Snapshot().chapterCompanion.waypoint==kWorldRoutePoints.size() &&
            std::abs(sim.Snapshot().chapterCompanion.x-(kWorldRoutePoints.back().x+1.f))<.001f,
            "returned player does not drag completed Kit back from lookout to reunion or dungeon");
        InputSnapshot in;in.damageEnabled=false;in.yawRadians=c.yaw;in.pitchRadians=c.pitch;
        for(int tick=0;tick<180;++tick)sim.StepFixed(in);
        Check(sim.Snapshot().chapterDialogue.line==dlg::Line::None && sim.Snapshot().chapterDialogue.forestVillageConsumed,
            "returned safe-side restore retains completed forest speech without replay");
        auto bad=c;bad.dialogue.forestVillageConsumed=false;
        Check(!cp::Validate(bad),"revision-2 safe side cannot omit the completed forest boundary facts");
    }
    {
        auto c=Endpoint(*terrain);GameSimulation sim(ProductionGameSimulationConfig());
        const auto original=sim.Snapshot();
        const auto reject=[&](const cp::Checkpoint& bad) {
            Check(!cp::Validate(bad) && !sim.BeginCampaignRestore(bad),"incoherent forest record rejects before restore");
            Check(SameSession(original,sim.Snapshot()),"rejected forest record preserves live gameplay");
        };
        auto bad=c;bad.contentRevision=1;reject(bad);
        bad=c;bad.contentRevision=4;reject(bad);
        bad=c;bad.zone=WorldZoneId::TombExterior;reject(bad);
        bad=c;bad.firstAscentCompleted=false;reject(bad);
        bad=c;bad.dialogue.proofAccepted=false;reject(bad);
        bad=c;bad.dialogue.waitingForRaise=true;reject(bad);
        for(unsigned missing=0;missing<4;++missing) {
            bad=c;
            if(missing==0)bad.dialogue.forestNightConsumed=false;
            if(missing==1)bad.dialogue.forestWaystoneConsumed=false;
            if(missing==2)bad.dialogue.forestClueConsumed=false;
            if(missing==3)bad.dialogue.forestVillageConsumed=false;
            reject(bad);
        }
        bad=c;bad.dialogue.activeLine=dlg::Line::ForestVillage;reject(bad);
        bad=c;bad.dialogue.continuationCount=1;bad.dialogue.continuations[0]=dlg::Line::ForestVillage;reject(bad);
        bad=c;bad.position.x+=1.f;reject(bad);
        bad=c;bad.position.y+=.05f;
        const auto wrongHeight=sim.BeginCampaignRestore(bad);
        Check(!wrongHeight || !sim.CommitCampaignRestore(*wrongHeight,{wrongHeight->worldGeneration,bad.zone},terrain,{}),
            "forest restore cannot accept a serialized height above the actual terrain");
        Check(SameSession(original,sim.Snapshot()),"failed forest terrain admission leaves the old session intact");
        sim.CancelCampaignRestore();
        const auto kitGround=terrain->Query(c.position.x+1.f,c.position.z);
        const float x=c.position.x+1.f,z=c.position.z,y=kitGround.worldY+1.5f;
        const std::array<TriangleSupportSurface::Triangle,2> kitRoof{{
            {{{{x-.35f,y,z-.35f},{x+.35f,y,z+.35f},{x-.35f,y,z+.35f}}},SupportSurface::Wood},
            {{{{x-.35f,y,z-.35f},{x+.35f,y,z-.35f},{x+.35f,y,z+.35f}}},SupportSurface::Wood}}};
        const auto unsafeKit=TriangleSupportSurface::WithAdditionalNonWalkableGeometry(*terrain,kitRoof,error);
        const auto blockedKit=sim.BeginCampaignRestore(c);
        Check(unsafeKit && blockedKit &&
            !sim.CommitCampaignRestore(*blockedKit,{blockedKit->worldGeneration,c.zone},unsafeKit,{}) &&
            SameSession(original,sim.Snapshot()),
            "blocked standing clearance at Kit alone rejects the complete endpoint restore atomically");
        sim.CancelCampaignRestore();
        auto playerRoof=kitRoof;
        for(auto& triangle:playerRoof)for(auto& point:triangle.points) {
            point[0]-=1.f;point[1]=c.position.y+1.5f;
        }
        const auto unsafePlayer=TriangleSupportSurface::WithAdditionalNonWalkableGeometry(*terrain,playerRoof,error);
        const auto blockedPlayer=sim.BeginCampaignRestore(c);
        Check(unsafePlayer && blockedPlayer &&
            !sim.CommitCampaignRestore(*blockedPlayer,{blockedPlayer->worldGeneration,c.zone},unsafePlayer,{}) &&
            SameSession(original,sim.Snapshot()),
            "blocked standing clearance at the canonical player alone rejects endpoint restore atomically");
        sim.CancelCampaignRestore();
        Check(Restore(sim,c,terrain),"endpoint admission guard setup restores actual terrain");
        const auto pending=sim.BeginCampaignRestore(c);
        Check(pending && !sim.CaptureAuthoredCampaignBoundary(c.id),"pending restore cannot publish another forest boundary");
        sim.CancelCampaignRestore();
        InputSnapshot in;in.damageEnabled=false;in.yawRadians=c.yaw;in.pitchRadians=c.pitch;
        sim.StepFixed(in);in.crouchHeld=true;
        for(int tick=0;tick<18;++tick)sim.StepFixed(in);
        Check(sim.Snapshot().crouchActive && !sim.CaptureAuthoredCampaignBoundary(c.id),
            "forest boundary requires standing even at its safe anchor");
        in.crouchHeld=false;for(int tick=0;tick<18;++tick)sim.StepFixed(in);
        Check(bool(sim.CaptureAuthoredCampaignBoundary(c.id)),"standing again restores endpoint admission before invalidation");
        const auto generation=sim.Snapshot().worldRoute.generation;
        sim.InvalidateWorldZoneReadiness();
        Check(!sim.CaptureAuthoredCampaignBoundary(c.id) &&
            !sim.PublishChapterTerrain({generation,WorldZoneId::Lookout},terrain),
            "invalidated endpoint resources and stale Lookout readiness cannot publish a checkpoint");
    }
    {
        const auto c=Endpoint(*terrain);GameSimulation sim(ProductionGameSimulationConfig());
        InputSnapshot old;old.moveForward=1;old.runHeld=true;old.yawRadians=1.f;
        old.hasAuthoritativePlayerPose=true;old.authoritativePlayerX=-33.7f;old.authoritativePlayerZ=-12.8f;
        old.commands.attack=17;old.commands.toggleHeldLightPose=18;
        const auto before=sim.Snapshot();old.dialogueCompletionLine=static_cast<std::uint32_t>(dlg::Line::ForestVillage);
        old.dialogueCompletionGeneration=before.chapterDialogue.generation;
        const auto token=sim.BeginCampaignRestore(c);
        Check(token && sim.CommitCampaignRestore(*token,{token->worldGeneration,c.zone},terrain,old,100),
            "forest restore consumes current movement, action and callback floors");
        sim.StepFixed(old,1.f/60.f,100);
        Check(sim.Snapshot().paused && sim.Snapshot().playerX==c.position.x && sim.Snapshot().playerZ==c.position.z,
            "old held or authoritative pose publication cannot move a restored endpoint");
        auto neutral=old;neutral.moveForward=0;neutral.runHeld=false;neutral.hasAuthoritativePlayerPose=false;
        neutral.yawRadians=c.yaw;neutral.pitchRadians=c.pitch;
        sim.StepFixed(neutral,1.f/60.f,100);Check(sim.Snapshot().paused,"stale neutral endpoint publication cannot release load");
        sim.StepFixed(neutral,1.f/60.f,101);
        Check(!sim.Snapshot().paused && sim.Snapshot().chapterDialogue.line==dlg::Line::None &&
            sim.Snapshot().chapterDialogue.proofAccepted && sim.Snapshot().playerCombat.action==PlayerCombatAction::Idle,
            "fresh rebased endpoint input resumes without stale dialogue or combat debt");
        Check(!sim.AcknowledgeChapterPresentation(before.tickIndex,before.chapterDialogue.generation),
            "pre-load presentation cannot acknowledge a restored endpoint");
    }
}

int RunCheckpointCases(const std::shared_ptr<const TriangleSupportSurface>& terrain) {
    RunOrdinaryRestoreTransactions(terrain);
    RunDialogueForestProgression(terrain);
    std::cout<<checks<<" campaign checkpoint checks, "<<failures<<" failures\n";
    return failures?1:0;
}
}

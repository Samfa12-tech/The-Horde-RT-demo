#include "gameplay/CorridorCollision.h"
#include "gameplay/DevelopmentCheckpoints.h"
#include "gameplay/DevelopmentCheckpointSimulation.h"
#include "gameplay/effects/KeeperCastPresentation.h"
#include "gameplay/ShowcaseCheckpoints.h"
#include "vulkan/raytracing/DevelopmentStaticAssetPolicy.h"
#include "platform/windows/WindowsCaptureContracts.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string>
#include <string_view>

namespace
{

int failures = 0;

void Check(bool condition, std::string_view message)
{
    if (!condition)
    {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
}

struct StepFixedObservationCounter
{
    std::uint32_t started = 0u;
    std::uint32_t completed = 0u;
    bool active = false;
    bool invalidPairing = false;
};

void BeginObservedStepFixed(void* user) noexcept
{
    auto& counter = *static_cast<StepFixedObservationCounter*>(user);
    counter.invalidPairing = counter.invalidPairing || counter.active;
    counter.active = true;
    ++counter.started;
}

void CompleteObservedStepFixed(void* user) noexcept
{
    auto& counter = *static_cast<StepFixedObservationCounter*>(user);
    counter.invalidPairing = counter.invalidPairing || !counter.active;
    counter.active = false;
    ++counter.completed;
}

} // namespace

int main()
{
    using namespace horde::gameplay;
    using namespace horde::vulkan::raytracing;

    Check(kShowcaseCheckpoints.size() == 13u,
          "the existing release checkpoint array remains exactly 13 entries");
    Check(FindShowcaseCheckpoint("pbr-sword-closeup") == nullptr,
          "development proof does not enter the release checkpoint lookup");
    Check(FindShowcaseCheckpoint("pbr-torch-fire") == nullptr,
          "torch development proof does not enter the release checkpoint lookup");
    Check(FindShowcaseCheckpoint("player-body-grips") == nullptr,
          "player-body proof does not enter the release checkpoint lookup");
    Check(kDevelopmentCheckpoints.size() == 158u &&
          FindDevelopmentCheckpoint("bellwether-market-customer") != nullptr &&
          FindDevelopmentCheckpoint("bellwether-market-tavern-return") != nullptr &&
          FindShowcaseCheckpoint("bellwether-market-customer") == nullptr &&
          FindShowcaseCheckpoint("bellwether-market-tavern-return") == nullptr &&
          FindDevelopmentCheckpoint("bellwether-provisions-frontage") != nullptr &&
          FindDevelopmentCheckpoint("bellwether-garden-frontage") != nullptr &&
          FindDevelopmentCheckpoint("bellwether-square-waymarker") != nullptr &&
          FindShowcaseCheckpoint("bellwether-square-waymarker") == nullptr &&
          FindDevelopmentCheckpoint("bellwether-square-frontage") != nullptr &&
          FindShowcaseCheckpoint("bellwether-square-frontage") == nullptr &&
          FindDevelopmentCheckpoint("bellwether-tavern-south-windows") != nullptr &&
          FindShowcaseCheckpoint("bellwether-tavern-south-windows") == nullptr &&
          FindShowcaseCheckpoint("bellwether-keeper-reply") == nullptr &&
          FindShowcaseCheckpoint("bellwether-staffed-room") == nullptr &&
          FindShowcaseCheckpoint("bellwether-kit-lantern-glance") == nullptr &&
          FindShowcaseCheckpoint("bellwether-repeat-visit") == nullptr &&
          FindDevelopmentCheckpoint("bellwether-church-bend-lower") != nullptr &&
          FindDevelopmentCheckpoint("bellwether-church-sign-from-square") != nullptr &&
          FindShowcaseCheckpoint("bellwether-church-sign-from-square") == nullptr &&
          FindDevelopmentCheckpoint("bellwether-church-bend-trail") != nullptr &&
          FindShowcaseCheckpoint("bellwether-church-bend-lower") == nullptr &&
          FindShowcaseCheckpoint("bellwether-church-bend-trail") == nullptr &&
          FindShowcaseCheckpoint("bellwether-church-waymarker") == nullptr,
          "Bellwether scene views are restricted to the development registry");
    {
        simulation::GameSimulation staged(simulation::ProductionGameSimulationConfig());
        const auto* hit=FindDevelopmentCheckpoint(238);
        Check(hit && StageDevelopmentCheckpointSimulation(staged,*hit) && staged.Snapshot().enemyHitParticles.Active(),
              "hit feedback capture requires a real successful sword damage burst");
    }
    for(int id=234;id<=237;++id) {
        const auto* view=FindDevelopmentCheckpoint(id);
        simulation::GameSimulation staged(simulation::ProductionGameSimulationConfig());
        Check(view && StageDevelopmentCheckpointSimulation(staged,*view) &&
              staged.Snapshot().attackWarning.source!=simulation::EntityId::Invalid &&
              !staged.Snapshot().combatTeaching.enabled,
              "ring capture reaches a real authoritative attack with lessons disabled");
    }
    for(const auto name : {"chapter-demo-endpoint", "chapter-demo-endpoint-return"}) {
        const auto* view=FindDevelopmentCheckpoint(name);
        Check(view && view->stagesRescueExterior && view->exteriorRouteStation==7u &&
              view->walksBeyondExteriorStation &&
              std::abs(view->cameraX-simulation::kPrivateChapterDemoEndpoint.x)<.00001f &&
              std::abs(view->cameraZ-simulation::kPrivateChapterDemoEndpoint.z)<.00001f,
              "endpoint views walk from F04 to the mapped turnaround through simulation");
    }
    for(const auto name : {"bellwether-south-approach","bellwether-tavern-hearth","bellwether-tavern-window"}) {
        const auto* view=FindDevelopmentCheckpoint(name);
        const auto& route=traversal::kBellwetherTavernRoute;
        Check(view && view->stagesRescueExterior && view->exteriorRouteStation==7u &&
              DevelopmentCheckpointRequiresAuthoredChapter(*view) &&
              view->bellwetherStations>0 && view->bellwetherStations<=route.size() &&
              view->cameraX==route[view->bellwetherStations-1].x &&
              view->cameraZ==route[view->bellwetherStations-1].z &&
              FindShowcaseCheckpoint(name)==nullptr,
              "tavern inspections use the mapped, authored movement route and remain development views");
    }
    for(const auto name : {"bellwether-kit-lowering","bellwether-kit-seated"}) {
        const auto* view=FindDevelopmentCheckpoint(name);
        Check(view && DevelopmentCheckpointRequiresAuthoredChapter(*view) && view->bellwetherSitTicks!=0 &&
              view->bellwetherStations==traversal::kBellwetherTavernRoute.size() && FindShowcaseCheckpoint(name)==nullptr,
              "Kit sit inspections require the full authored player route and explicit fixed-step actor staging");
    }
    constexpr auto ankleView="bellwether-kit-ankle-catch";
    const auto* ankle=FindDevelopmentCheckpoint(ankleView);
    Check(ankle && DevelopmentCheckpointRequiresAuthoredChapter(*ankle) && ankle->bellwetherAnkleTicks==20 &&
          ankle->bellwetherStations==traversal::kBellwetherAnkleStation+1 && !ankle->bellwetherSitTicks &&
          FindShowcaseCheckpoint(ankleView)==nullptr,
          "Kit ankle inspection walks the authored route up to the fixed-step catch");
    for(const auto name : {"chapter-forest-retention-west", "chapter-forest-retention-east"}) {
        const auto* view=FindDevelopmentCheckpoint(name);
        Check(view && view->id>=230 && view->id<=231 &&
            FindDevelopmentCheckpoint(view->id)==view && FindShowcaseCheckpoint(name)==nullptr &&
            DevelopmentCheckpointRequiresAuthoredChapter(*view) &&
            view->cameraX==-22.f && view->cameraZ==-15.2f &&
            view->baseShowcaseCheckpointId==11 && view->rewardPose==DevelopmentRewardPose::HeldHigh &&
            view->keeperDeathFixedTicks==240u && !view->usesProductionRewardProps && !view->stagesRescueExterior,
            "retention views remain authored Debug-only corridor fixtures with the real raised lantern");
        auto retentionConfig=simulation::ProductionGameSimulationConfig();
        retentionConfig.developmentRescueJourney=true;
        simulation::GameSimulation staged(retentionConfig);
        Check(view && StageDevelopmentCheckpointSimulation(staged,*view) &&
            staged.Snapshot().lich.deathDissolveProgress==1.f && staged.Snapshot().lich.staffLightStrength==0.f &&
            staged.Snapshot().interaction.heldLightKind==interactions::HeldLightKind::RewardLantern &&
            staged.Snapshot().chestReward.phase==interactions::ChestRewardPhase::LanternClaimed &&
            staged.Snapshot().playerX==view->cameraX && staged.Snapshot().playerZ==view->cameraZ,
            "composed retention fixture preserves the live post-death clock and frozen reward hand without claiming a natural fight");
    }
    Check(FindDevelopmentCheckpoint("chapter-understory-close") != nullptr &&
          FindShowcaseCheckpoint("chapter-understory-close") == nullptr,
          "understory camera is development-only and cannot alter release checkpoint lookup");
    const std::array<const char*, 4u> stakeViews{{
        "chapter-stake-ascent", "chapter-stake-pullup",
        "chapter-stake-descent", "chapter-stake-repeat-ascent"}};
    for (std::size_t i = 0u; i < stakeViews.size(); ++i)
    {
        const auto* stake = FindDevelopmentCheckpoint(stakeViews[i]);
        Check(stake != nullptr && stake->id == 210 + static_cast<std::int32_t>(i) &&
                  FindDevelopmentCheckpoint(stake->id) == stake &&
                  stake->rescueTraversalCapture == i + 1u &&
                  !stake->primaryArmsMayBeOutsideFrame &&
                  FindShowcaseCheckpoint(stakeViews[i]) == nullptr,
              "stake views have stable unique IDs, real traversal staging and strict primary-arm visibility");
    }
    Check(FindDevelopmentCheckpoint(164) == nullptr,
          "development lookup preserves the unassigned gap before later bounded additions");
    const auto* worldRoute = FindDevelopmentCheckpoint("world-route");
    const auto* stagedWorldRoute = FindDevelopmentCheckpoint("world-route-staged");
    Check(worldRoute != nullptr && worldRoute->id == 190 &&
              FindDevelopmentCheckpoint(190) == worldRoute &&
              worldRoute->developmentWorldRoute && !worldRoute->stagedWorldPreparation &&
              stagedWorldRoute != nullptr && stagedWorldRoute->id == 191 &&
              FindDevelopmentCheckpoint(191) == stagedWorldRoute &&
              stagedWorldRoute->developmentWorldRoute && stagedWorldRoute->stagedWorldPreparation &&
              worldRoute->cameraX == -33.7f && worldRoute->cameraZ == -20.8f &&
              stagedWorldRoute->cameraX == worldRoute->cameraX &&
              stagedWorldRoute->cameraZ == worldRoute->cameraZ &&
              FindShowcaseCheckpoint("world-route") == nullptr &&
              FindShowcaseCheckpoint("world-route-staged") == nullptr,
          "the appended world-route views remain bounded debug-only entries with stable name and ID lookup");
    const auto* rescueJourney = FindDevelopmentCheckpoint("rescue-journey-start");
    Check(rescueJourney != nullptr && rescueJourney->id == 192 &&
              FindDevelopmentCheckpoint(192) == rescueJourney &&
              rescueJourney->baseShowcaseCheckpointId == 0 &&
              rescueJourney->cameraX == 0.0f && rescueJourney->cameraZ == 1.85f &&
              rescueJourney->yaw == 3.14159265359f && rescueJourney->pitch == -0.05f &&
              !rescueJourney->developmentWorldRoute && !rescueJourney->stagedWorldPreparation &&
              !rescueJourney->developmentSupportFixture &&
              FindShowcaseCheckpoint(192) == nullptr &&
              FindShowcaseCheckpoint("rescue-journey-start") == nullptr,
          "rescue entry retains the ordinary lower start and is absent from release checkpoints");
    for (const auto name : {"chapter-stone-portal-front", "chapter-stone-portal-rear", "chapter-stone-wall-corner"})
    {
        const auto* stone = FindDevelopmentCheckpoint(name);
        Check(stone != nullptr && stone->id >= 198 && stone->id <= 200 &&
              FindDevelopmentCheckpoint(stone->id) == stone && FindShowcaseCheckpoint(name) == nullptr &&
              !stone->primaryArmsMayBeOutsideFrame,
              "stone views are development-only and retain strict primary-arm visibility");
    }
    for (const auto name : {"chapter-forest-first-bend", "chapter-forest-second-bend", "chapter-forest-lookout"})
    {
        const auto* forest = FindDevelopmentCheckpoint(name);
        Check(forest != nullptr && forest->id >= 201 && forest->id <= 203 &&
              FindDevelopmentCheckpoint(forest->id) == forest && FindShowcaseCheckpoint(name) == nullptr &&
              forest->stagesRescueExterior && forest->exteriorRouteStation >= 4u &&
              forest->exteriorRouteStation < simulation::kWorldRoutePoints.size() &&
              !forest->primaryArmsMayBeOutsideFrame,
              "woodland views require real rescue/native-route staging and retain strict equipment visibility");
    }
    const auto* lookoutCentre = FindDevelopmentCheckpoint("chapter-forest-lookout");
    for (const auto name : {"chapter-forest-lookout-left", "chapter-forest-lookout-right"})
    {
        const auto* side = FindDevelopmentCheckpoint(name);
        Check(side && lookoutCentre && side->id >= 228 && side->id <= 229 &&
              FindDevelopmentCheckpoint(side->id) == side && FindShowcaseCheckpoint(name) == nullptr &&
              DevelopmentCheckpointRequiresAuthoredChapter(*side) && side->stagesRescueExterior &&
              side->exteriorRouteStation == lookoutCentre->exteriorRouteStation &&
              side->keeperDeathFixedTicks == lookoutCentre->keeperDeathFixedTicks &&
              side->cameraX == lookoutCentre->cameraX && side->cameraZ == lookoutCentre->cameraZ &&
              side->pitch == lookoutCentre->pitch && !side->primaryArmsMayBeOutsideFrame &&
              std::abs(std::abs(side->yaw - lookoutCentre->yaw) - .7853981634f) < .00001f,
              "lookout side views preserve actual route/seed/equipment and only rotate the diagnostic gaze");
    }
    for (const auto name : {"chapter-pine-near", "chapter-pine-mid", "chapter-pine-far"})
    {
        const auto* pine = FindDevelopmentCheckpoint(name);
        Check(pine && pine->id >= 223 && pine->id <= 225 &&
              FindDevelopmentCheckpoint(pine->id) == pine && FindShowcaseCheckpoint(name) == nullptr &&
              pine->stagesRescueExterior && pine->keeperDeathFixedTicks == 240u &&
              pine->exteriorRouteStation >= 3u && pine->exteriorRouteStation <= 5u &&
              std::abs(pine->cameraX - simulation::kWorldRoutePoints[pine->exteriorRouteStation].x) < .00001f &&
              std::abs(pine->cameraZ - simulation::kWorldRoutePoints[pine->exteriorRouteStation].z) < .00001f &&
              !pine->primaryArmsMayBeOutsideFrame,
              "pine comparison views retain accepted route positions, current rules and ordinary equipment");
    }
    for (const auto name : {"chapter-forest-clue-forward", "chapter-forest-clue-reverse"})
    {
        const auto* clue = FindDevelopmentCheckpoint(name);
        Check(clue && clue->id >= 226 && clue->id <= 227 &&
              FindDevelopmentCheckpoint(clue->id) == clue &&
              FindShowcaseCheckpoint(name) == nullptr && FindShowcaseCheckpoint(clue->id) == nullptr &&
              DevelopmentCheckpointRequiresAuthoredChapter(*clue) &&
              clue->stagesRescueExterior && clue->exteriorRouteStation == 6u &&
              clue->keeperDeathFixedTicks == 240u && !clue->primaryArmsMayBeOutsideFrame &&
              std::abs(clue->cameraX - simulation::kWorldRoutePoints[6].x) < .00001f &&
              std::abs(clue->cameraZ - simulation::kWorldRoutePoints[6].z) < .00001f,
              "F03 views remain authored, development-only station-six captures with current staging and ordinary arms");
        if (!clue) continue;
        std::size_t ids = 0u, names = 0u;
        for (const auto& other : kDevelopmentCheckpoints)
        {
            ids += other.id == clue->id;
            names += other.name == clue->name;
        }
        Check(ids == 1u && names == 1u, "F03 capture IDs and names are unique in the shared registry");
        const auto& target = simulation::kWorldRoutePoints[clue->id == 226 ? 7u : 5u];
        const float alongTrail = std::atan2(target.x - clue->cameraX, clue->cameraZ - target.z);
        Check(std::abs(clue->yaw - alongTrail) < .00001f && clue->pitch == -.30f,
              "F03 views face the actual next or previous trail segment with a bounded ground inspection pitch");
    }
    float previousDissolve = -1.0f;
    for (const auto name : {"chapter-keeper-death-held", "chapter-keeper-death-dissolve", "chapter-keeper-death-retired"})
    {
        const auto* death = FindDevelopmentCheckpoint(name);
        auto config = simulation::ProductionGameSimulationConfig();
        config.developmentRescueJourney = true;
        simulation::GameSimulation staged(config);
        Check(death && StageDevelopmentCheckpointSimulation(staged, *death),
              "chapter death capture stages an accepted lethal hit and fixed-step presentation");
        const auto& keeper = staged.Snapshot().lich;
        Check(keeper.phase == LichPhase::Dead && keeper.deathAnimationComplete &&
                  keeper.deathDissolveProgress > previousDissolve && !keeper.damagePulse,
              "matched death stages preserve completed animation and progress without damage");
        Check(staged.Snapshot().finale.lichDefeated &&
                  staged.Snapshot().chestReward.phase == interactions::ChestRewardPhase::ClosedUnlocked,
              "death seed preserves the actual defeat and chest-unlock owners for scene lighting");
        if (death && death->id == 204) Check(keeper.deathDissolveProgress == 0.0f, "held corpse precedes dissolve");
        if (death && death->id == 206) Check(keeper.deathDissolveProgress == 1.0f, "last capture retires corpse");
        previousDissolve = keeper.deathDissolveProgress;
    }
    for (const auto name : {"chapter-keeper-mist-fading", "chapter-keeper-mist-cleared"})
    {
        const auto* checkpoint = FindDevelopmentCheckpoint(name);
        auto config = simulation::ProductionGameSimulationConfig();
        config.developmentRescueJourney = true;
        simulation::GameSimulation staged(config);
        Check(checkpoint && FindShowcaseCheckpoint(name) == nullptr &&
                  FindDevelopmentCheckpoint(checkpoint->id) == checkpoint &&
                  StageDevelopmentCheckpointSimulation(staged, *checkpoint),
              "mist captures remain development-only and use real accepted-hit/death fixed steps");
        const auto& keeper = staged.Snapshot().lich;
        Check(keeper.phase == LichPhase::Dead && keeper.deathAnimationComplete &&
                  keeper.deathDissolveProgress == 1.0f && !keeper.damagePulse,
              "mist-state capture cannot restore the retired Keeper or pending attack");
        const float kind = effects::KeeperShaderPresentationKind(true, keeper);
        if (checkpoint && checkpoint->id == 221)
            Check(std::abs(keeper.roomMistDensityScale - .5f) < .002f && kind > .75f &&
                      std::abs(kind - .875f) < .001f,
                  "268 actual death ticks capture positive half mist, not body dissolve");
        if (checkpoint && checkpoint->id == 222)
            Check(keeper.roomMistDensityScale == 0.0f && kind == .75f,
                  "300 actual death ticks reach the exact-zero mist gate without an epsilon");
    }
    for(const auto name:{"chapter-kit-reunion","chapter-kit-departure"}) {
        const auto* kit=FindDevelopmentCheckpoint(name);
        Check(kit && kit->stagesRescueExterior && kit->keeperDeathFixedTicks==240u &&
              FindShowcaseCheckpoint(name)==nullptr && !kit->primaryArmsMayBeOutsideFrame,
              "Kit captures require the actual retired-Keeper/native-ascent path and remain development-only");
    }
    Check(FindDevelopmentCheckpoint(209) == nullptr &&
              FindDevelopmentCheckpoint("rescue-journey-unknown") == nullptr,
          "development lookup rejects genuinely unknown IDs and names beyond the woodland inspections");
    const auto* torchParry = FindDevelopmentCheckpoint("player-torch-parry-clearance");
    simulation::GameSimulation stagedTorchParry;
    DevelopmentCheckpointStageEvidence torchParryEvidence{};
    Check(torchParry != nullptr && torchParry->id == 160 &&
              FindDevelopmentCheckpoint(160) == torchParry &&
              FindShowcaseCheckpoint("player-torch-parry-clearance") == nullptr &&
              torchParry->baseShowcaseCheckpointId == 2 && !torchParry->stagesWaterfallGuards &&
              !torchParry->usesProductionRewardProps && !torchParry->usesGlassFixture &&
              StageDevelopmentCheckpointSimulation(stagedTorchParry, *torchParry, &torchParryEvidence) &&
              stagedTorchParry.Snapshot().playerCombat.action == PlayerCombatAction::ParryActive &&
              stagedTorchParry.Snapshot().interaction.heldLightKind == interactions::HeldLightKind::Torch &&
              torchParryEvidence.actionTime >= 0.10f && torchParryEvidence.consumedParryEdges == 1u &&
              torchParryEvidence.consumedAttackEdges == 0u &&
              torchParryEvidence.playerDamagedEvents == 0u && stagedTorchParry.Events().Empty(),
          "torch-parry capture consumes one real shared command and freezes ordinary torch carry without encounter/reward overrides");
    for (int index = 0; index < 3; ++index)
    {
        const std::array<std::string_view, 3> names{
            "waterfall-guards-entry", "waterfall-guards-walk-early", "waterfall-guards-walk-later"};
        const auto* guard = FindDevelopmentCheckpoint(153 + index);
        Check(guard != nullptr && FindDevelopmentCheckpoint(names[index]) == guard &&
              guard->baseShowcaseCheckpointId == 2 && guard->stagesWaterfallGuards &&
              guard->waterfallGuardFixedTicks == (index == 0 ? 0u : index == 1 ? 6u : 18u) &&
              IsWaterfallSkeletonRoom(guard->cameraX, guard->cameraZ),
              "guard preview registry resolves bounded room samples without altering release checkpoints");
    }
    for (int id=156;id<=159;++id) {
        const auto* dust=FindDevelopmentCheckpoint(id);
        Check(dust && dust->name.starts_with("dust-") && !dust->usesGlassFixture &&
            !dust->stagesWaterfallGuards && dust->combatPose==DevelopmentCombatPose::Rest,
            "dust cameras remain developer-only framing with ordinary simulation state");
    }
    for (std::size_t first = 0u; first < kDevelopmentCheckpoints.size(); ++first)
    {
        for (std::size_t second = first + 1u; second < kDevelopmentCheckpoints.size(); ++second)
            Check(kDevelopmentCheckpoints[first].id != kDevelopmentCheckpoints[second].id &&
                      kDevelopmentCheckpoints[first].name != kDevelopmentCheckpoints[second].name,
                  "development names and IDs must remain unique across old and new capture requests");
    }
    std::int32_t layoutId = 147;
    for (const auto name : {"layout-c-wall-panel", "layout-d-entry-breach",
                           "layout-a-waterfall-own-hole", "layout-b-large-skylight",
                           "layout-e-finale-opening"})
    {
        const auto* layout = FindDevelopmentCheckpoint(name);
        Check(layout != nullptr && layout->id == layoutId &&
                  FindDevelopmentCheckpoint(layoutId) == layout &&
                  FindShowcaseCheckpoint(name) == nullptr && FindShowcaseCheckpoint(layoutId) == nullptr,
              "layout identity names and IDs belong only to the development registry");
        if (layout != nullptr)
        {
            Check(layout->baseShowcaseCheckpointId == (layoutId == 151 ? 11 : 2) &&
                      layout->combatPose == DevelopmentCombatPose::Rest &&
                      !layout->usesGlassFixture && !layout->usesProductionRewardProps &&
                      !layout->productionLanternGlassOnly && !layout->stagesUnlockedChest &&
                      layout->rewardPose == DevelopmentRewardPose::None &&
                      std::isfinite(layout->pitch) && layout->pitch >= -0.32f && layout->pitch <= 0.28f,
                  "layout proof uses the ordinary rest state and accepted camera pitch without reward/glass overrides");
            simulation::GameSimulation stagedLayout;
            DevelopmentCheckpointStageEvidence layoutEvidence{};
            StepFixedObservationCounter layoutSteps{};
            const DevelopmentCheckpointStepFixedObservation observer{
                &layoutSteps, BeginObservedStepFixed, CompleteObservedStepFixed};
            Check(StageDevelopmentCheckpointSimulation(stagedLayout, *layout, &layoutEvidence, &observer) &&
                      stagedLayout.Snapshot().playerX == layout->cameraX &&
                      stagedLayout.Snapshot().playerZ == layout->cameraZ &&
                      stagedLayout.Snapshot().playerYawRadians == layout->yaw &&
                      stagedLayout.Snapshot().playerPitchRadians == layout->pitch &&
                      layoutSteps.started == 1u && layoutSteps.completed == 1u &&
                      !layoutSteps.active && !layoutSteps.invalidPairing &&
                      layoutEvidence.action == PlayerCombatAction::Idle &&
                      layoutEvidence.consumedAttackEdges == 0u && layoutEvidence.consumedParryEdges == 0u &&
                      stagedLayout.Events().Empty(),
                  "layout capture stages exactly one ordinary zero-delta pose update with coherent player state and no combat edges");
            if (layoutId != 151)
                Check(stagedLayout.Snapshot().torchLightStrength > 0.0f,
                      "C/D/A/B layout views retain the fresh torch instead of inheriting the later torch-loss checkpoint");
        }
        ++layoutId;
    }
    for (const std::string_view name : {"wall-panel-bottom", "wall-panel-bottom-left", "wall-panel-bottom-right"})
    {
        const auto* bottom = FindDevelopmentCheckpoint(name);
        simulation::GameSimulation stagedBottom;
        Check(bottom != nullptr && bottom->baseShowcaseCheckpointId == 2 &&
                  bottom->pitch == -0.32f && bottom->combatPose == DevelopmentCombatPose::Rest &&
                  !bottom->usesGlassFixture && !bottom->usesProductionRewardProps &&
                  !bottom->stagesWaterfallGuards && bottom->primaryArmsMayBeOutsideFrame &&
                  FindShowcaseCheckpoint(bottom->id) == nullptr &&
                  StageDevelopmentCheckpointSimulation(stagedBottom, *bottom) &&
                  stagedBottom.Snapshot().playerX == bottom->cameraX &&
                  stagedBottom.Snapshot().playerZ == bottom->cameraZ &&
                  stagedBottom.Snapshot().torchLightStrength > 0.0f && stagedBottom.Events().Empty(),
              "grate-bottom inspections retain ordinary zero-delta torch state and remain Debug-only");
    }
    const auto* levelPanel = FindDevelopmentCheckpoint("layout-c-wall-panel");
    const auto* upwardPanel = FindDevelopmentCheckpoint("layout-c-wall-panel-upward");
    using horde::platform::windows::HasExpectedPlayerCaptureVisibility;
    for (const std::string_view name : {"water-torch-near", "water-torch-far",
                                       "water-torch-oblique", "water-torch-catchment"})
    {
        const auto* water = FindDevelopmentCheckpoint(name);
        Check(water && water->baseShowcaseCheckpointId == 2 &&
              water->primaryArmsMayBeOutsideFrame && !water->stagesWaterfallGuards &&
              IsShowcasePlayerPositionWalkable(water->cameraX, water->cameraZ),
              "water inspection is a legal ordinary torch checkpoint without encounter seed");
        if (water)
        {
            simulation::GameSimulation staged(simulation::ProductionGameSimulationConfig());
            Check(StageDevelopmentCheckpointSimulation(staged, *water), "water checkpoint stages shared authority");
            Check(staged.Snapshot().walkTime == 0.0f && staged.Snapshot().torchLightStrength == 1.8f,
                  "water camera freezes animation while retaining the actual torch strength");
        }
    }
    for (const auto& capture : kDevelopmentCheckpoints)
        Check(capture.primaryArmsMayBeOutsideFrame == (capture.id == 152 || (capture.id >= 161 && capture.id <= 163) ||
              (capture.id >= 180 && capture.id <= 183) || capture.id == 346 || capture.id == 348),
              "only the designated inspection and close resident views declare cropped primary arms");
    Check(!HasExpectedPlayerCaptureVisibility(true, true, true, 0u, false) &&
              HasExpectedPlayerCaptureVisibility(true, true, true, 1u, false) &&
              HasExpectedPlayerCaptureVisibility(true, true, false, 0u, false) &&
              HasExpectedPlayerCaptureVisibility(true, true, true, 0u, true),
          "declared cropping permits zero arm pixels while ordinary measured captures still require them");
    using horde::gameplay::simulation::PlayerSupportId;
    using horde::gameplay::simulation::SimulationSnapshot;
    using horde::gameplay::items::HeldItemId;
    using horde::gameplay::items::HeldItemParentMode;
    using horde::gameplay::items::HeldHand;
    SimulationSnapshot raisedCapture{};
    raisedCapture.developmentSupportFixture = true;
    raisedCapture.playerGrounded = true;
    raisedCapture.playerSupportId = PlayerSupportId::ProofPlatform;
    raisedCapture.playerSupportWorldY = horde::gameplay::kRouteFloorWorldY +
        horde::gameplay::simulation::kProofSupportHeight;
    raisedCapture.playerHeightDelta = horde::gameplay::simulation::kProofSupportHeight;
    raisedCapture.playerX = 0.0f;
    raisedCapture.playerZ = 0.0f;
    raisedCapture.playerYawRadians = 0.0f;
    raisedCapture.playerPitchRadians = -0.05f;
    raisedCapture.interaction.heldLightKind = horde::gameplay::interactions::HeldLightKind::Torch;
    raisedCapture.heldItems[1] = horde::gameplay::items::MakeHeldItemState(
        HeldItemId::Sword, HeldHand::RightHand, HeldItemParentMode::BodyStow);
    raisedCapture.heldItems[1].visualStowBlend = 1.0f;
    raisedCapture.heldItems[1].visualGripBlend = 0.0f;
    raisedCapture.heldItemKinematics.swordStowBlend = 1.0f;
    raisedCapture.heldItemKinematics.swordHandGripBlend = 0.0f;
    raisedCapture.heldItemKinematics.torchOverheadLowering = 0.333987f;
    raisedCapture.heldItemKinematics.torchOverheadRetraction = 0.200392f;
    using horde::platform::windows::VerticalProofRaisedCaptureEvidence;
    VerticalProofRaisedCaptureEvidence raisedAdmission;
    raisedAdmission.checkpointId = 171u;
    raisedAdmission.checkpointName = "vertical-proof-raised";
    raisedAdmission.simulation = &raisedCapture;
    raisedAdmission.completedRtDispatch = true;
    raisedAdmission.completedRtPresentation = true;
    raisedAdmission.rtStorageImageCopied = true;
    raisedAdmission.dedicatedPlayerOwnership = true;
    raisedAdmission.primaryPlayerVisible = true;
    raisedAdmission.primaryPixelCounterAvailable = true;
    raisedAdmission.viewmodelGeometry = {true, true, 34304u, 11424u};
    raisedAdmission.worldBodyGeometry = {true, true, 34304u, 11424u};
    Check(horde::platform::windows::AdmitsVerticalProofRaisedCeilingRetraction(raisedAdmission) &&
              HasExpectedPlayerCaptureVisibility(true, true, true, 0u, false, &raisedAdmission),
          "the combined exact-pose, RT, ownership and finite-geometry admission permits only its proven zero-arm capture");
    const auto rejectsAdmission = [](const VerticalProofRaisedCaptureEvidence& evidence)
    {
        return !horde::platform::windows::AdmitsVerticalProofRaisedCeilingRetraction(evidence) &&
            !HasExpectedPlayerCaptureVisibility(true, true, true, 0u, false, &evidence);
    };
    auto invalidAdmission = raisedAdmission;
    invalidAdmission.checkpointId = 170u;
    Check(rejectsAdmission(invalidAdmission), "combined capture admission rejects the wrong checkpoint ID");
    invalidAdmission = raisedAdmission;
    invalidAdmission.checkpointName = "vertical-proof-ground";
    Check(rejectsAdmission(invalidAdmission), "combined capture admission rejects a wrong checkpoint name");
    invalidAdmission = raisedAdmission;
    invalidAdmission.checkpointAllowsCroppedArms = true;
    Check(rejectsAdmission(invalidAdmission), "ceiling retraction does not become a cropped-checkpoint declaration");
    invalidAdmission = raisedAdmission;
    invalidAdmission.completedRtDispatch = false;
    Check(rejectsAdmission(invalidAdmission), "combined capture admission rejects missing completed RT dispatch evidence");
    invalidAdmission = raisedAdmission;
    invalidAdmission.completedRtPresentation = false;
    Check(rejectsAdmission(invalidAdmission), "combined capture admission rejects missing successful RT presentation");
    invalidAdmission = raisedAdmission;
    invalidAdmission.rtStorageImageCopied = false;
    Check(rejectsAdmission(invalidAdmission), "combined capture admission rejects missing RT image readback");
    invalidAdmission = raisedAdmission;
    invalidAdmission.dedicatedPlayerOwnership = false;
    Check(rejectsAdmission(invalidAdmission), "combined capture admission rejects missing dedicated ownership masks");
    invalidAdmission = raisedAdmission;
    invalidAdmission.viewmodelGeometry.currentUploadCaptured = false;
    Check(rejectsAdmission(invalidAdmission), "combined capture admission rejects missing viewmodel geometry");
    invalidAdmission = raisedAdmission;
    invalidAdmission.worldBodyGeometry.vertexCount = 0u;
    Check(rejectsAdmission(invalidAdmission), "combined capture admission rejects empty world-body geometry");
    invalidAdmission = raisedAdmission;
    invalidAdmission.viewmodelGeometry.allVertexPositionsFinite = false;
    Check(rejectsAdmission(invalidAdmission), "combined capture admission rejects non-finite viewmodel geometry");
    invalidAdmission = raisedAdmission;
    invalidAdmission.worldBodyGeometry.faceCount = 0u;
    Check(rejectsAdmission(invalidAdmission), "combined capture admission rejects geometry with no faces");
    SimulationSnapshot invalidSnapshot = raisedCapture;
    invalidSnapshot.playerSupportId = PlayerSupportId::RouteFloor;
    invalidAdmission = raisedAdmission;
    invalidAdmission.simulation = &invalidSnapshot;
    Check(rejectsAdmission(invalidAdmission), "combined capture admission rejects a changed support surface");
    invalidSnapshot = raisedCapture;
    invalidSnapshot.interaction.heldLightKind = horde::gameplay::interactions::HeldLightKind::None;
    invalidAdmission = raisedAdmission;
    invalidAdmission.simulation = &invalidSnapshot;
    Check(rejectsAdmission(invalidAdmission), "combined capture admission rejects changed equipment");
    invalidSnapshot = raisedCapture;
    invalidSnapshot.heldItemKinematics.torchOverheadLowering = 0.0f;
    invalidAdmission = raisedAdmission;
    invalidAdmission.simulation = &invalidSnapshot;
    Check(rejectsAdmission(invalidAdmission), "combined capture admission rejects inactive ceiling lowering");
    invalidSnapshot = raisedCapture;
    invalidSnapshot.heldItemKinematics.torchOverheadRetraction = 0.0f;
    invalidAdmission = raisedAdmission;
    invalidAdmission.simulation = &invalidSnapshot;
    Check(rejectsAdmission(invalidAdmission), "combined capture admission rejects inactive ceiling retreat");
    invalidSnapshot = raisedCapture;
    invalidSnapshot.heldItemKinematics.torchOverheadRetraction =
        std::numeric_limits<float>::quiet_NaN();
    invalidAdmission = raisedAdmission;
    invalidAdmission.simulation = &invalidSnapshot;
    Check(rejectsAdmission(invalidAdmission), "combined capture admission rejects non-finite ceiling retreat");
    invalidSnapshot = raisedCapture;
    invalidSnapshot.heldItemKinematics.torchOverheadLowering =
        std::numeric_limits<float>::quiet_NaN();
    invalidAdmission = raisedAdmission;
    invalidAdmission.simulation = &invalidSnapshot;
    Check(rejectsAdmission(invalidAdmission), "combined capture admission rejects non-finite ceiling lowering");
    invalidAdmission = raisedAdmission;
    invalidAdmission.primaryArmPixels = 1u;
    Check(!horde::platform::windows::AdmitsVerticalProofRaisedCeilingRetraction(invalidAdmission) &&
              HasExpectedPlayerCaptureVisibility(true, true, true, 1u, false, &invalidAdmission),
          "a visible arm pixel uses the ordinary capture path without invoking the zero-pixel exception");
    Check(!HasExpectedPlayerCaptureVisibility(false, true, true, 0u, false, &raisedAdmission) &&
              !HasExpectedPlayerCaptureVisibility(true, false, true, 0u, false, &raisedAdmission),
          "combined evidence cannot bypass ownership or primary-instance visibility");
    for (const bool cropped : {false, true})
        Check(!HasExpectedPlayerCaptureVisibility(false, true, true, 1u, cropped) &&
                  !HasExpectedPlayerCaptureVisibility(true, false, true, 1u, cropped) &&
                  !HasExpectedPlayerCaptureVisibility(false, false, false, 0u, cropped),
              "cropping cannot admit legacy ownership or a hidden primary player instance");
    Check(levelPanel != nullptr && levelPanel->id == 147 && levelPanel->pitch == 0.0f &&
              upwardPanel != nullptr && upwardPanel->id == 152 &&
              FindDevelopmentCheckpoint(152) == upwardPanel &&
              FindShowcaseCheckpoint(152) == nullptr &&
              FindShowcaseCheckpoint("layout-c-wall-panel-upward") == nullptr &&
              upwardPanel->baseShowcaseCheckpointId == levelPanel->baseShowcaseCheckpointId &&
              upwardPanel->cameraX == levelPanel->cameraX &&
              levelPanel->cameraZ == -10.60f && upwardPanel->cameraZ == -9.45f &&
              upwardPanel->yaw == levelPanel->yaw &&
              upwardPanel->pitch == 0.28f &&
              upwardPanel->combatPose == DevelopmentCombatPose::Rest &&
              !upwardPanel->usesGlassFixture && !upwardPanel->usesProductionRewardProps &&
              !upwardPanel->productionLanternGlassOnly && !upwardPanel->stagesUnlockedChest &&
              upwardPanel->rewardPose == DevelopmentRewardPose::None,
          "upward C152 changes only approach Z and legal pitch from C147 and cannot enter the shipping route registry");
    if (levelPanel != nullptr && upwardPanel != nullptr)
    {
        float approachX = upwardPanel->cameraX;
        float approachZ = upwardPanel->cameraZ;
        ResolveCorridorPlayerCollision(levelPanel->cameraX, levelPanel->cameraZ, approachX, approachZ);
        Check(IsShowcasePlayerPositionWalkable(levelPanel->cameraX, levelPanel->cameraZ) &&
                  IsShowcasePlayerPositionWalkable(upwardPanel->cameraX, upwardPanel->cameraZ) &&
                  approachX == upwardPanel->cameraX && approachZ == upwardPanel->cameraZ,
              "the production radius-aware swept collision permits C147 to approach C152 without crossing masonry");
        simulation::GameSimulation levelSimulation;
        simulation::GameSimulation upwardSimulation;
        DevelopmentCheckpointStageEvidence stageEvidence{};
        StepFixedObservationCounter stepCount{};
        const DevelopmentCheckpointStepFixedObservation observer{
            &stepCount, BeginObservedStepFixed, CompleteObservedStepFixed};
        const bool levelStaged = StageDevelopmentCheckpointSimulation(levelSimulation, *levelPanel);
        const bool upwardStaged = StageDevelopmentCheckpointSimulation(
            upwardSimulation, *upwardPanel, &stageEvidence, &observer);
        const auto& level = levelSimulation.Snapshot();
        const auto& upward = upwardSimulation.Snapshot();
        Check(levelStaged && upwardStaged && upward.playerX == level.playerX &&
                  upward.playerZ == upwardPanel->cameraZ && level.playerZ == levelPanel->cameraZ &&
                  upward.playerYawRadians == level.playerYawRadians &&
                  upward.playerPitchRadians == 0.28f && stepCount.started == 1u &&
                  stepCount.completed == 1u && !stepCount.active && !stepCount.invalidPairing &&
                  stageEvidence.action == PlayerCombatAction::Idle &&
                  stageEvidence.consumedAttackEdges == 0u && stageEvidence.consumedParryEdges == 0u &&
                  upwardSimulation.Events().Empty(),
              "C152 stages one coherent zero-delta shared pose at the effective legal maximum without combat commands");
        Check(levelStaged && upwardStaged && upward.tickIndex == level.tickIndex &&
                  upward.zone == level.zone && upward.activeEnemyId == level.activeEnemyId &&
                  upward.torchFailure.phase == level.torchFailure.phase &&
                  upward.fireEmitterCount == level.fireEmitterCount && upward.fireEmitterCount == 3u &&
                  upward.fireEmitters[0].stableId == level.fireEmitters[0].stableId &&
                  upward.fireEmitters[0].seed == level.fireEmitters[0].seed &&
                  upward.fireEmitters[0].phase == level.fireEmitters[0].phase &&
                  upward.fireEmitters[0].fuel == level.fireEmitters[0].fuel,
              "C152 keeps C147's authored encounter and actual fire timeline while held transforms respond to the nearer upward pose");
        for (std::size_t index = 1u; index < 3u; ++index)
        {
            const auto& levelFlank = level.fireEmitters[index];
            const auto& upwardFlank = upward.fireEmitters[index];
            Check(levelFlank.stableId == index + 2u && upwardFlank.stableId == levelFlank.stableId &&
                      upwardFlank.parentObject == effects::FireEmitterParentObject::WorldObject &&
                      levelFlank.strength == 0.0f && upwardFlank.strength == 0.0f &&
                      upwardFlank.seed == levelFlank.seed && upwardFlank.phase == levelFlank.phase &&
                      upwardFlank.fuel == levelFlank.fuel &&
                      upwardFlank.worldFromFlame == levelFlank.worldFromFlame &&
                      upwardFlank.worldFromLight == levelFlank.worldFromLight,
                  "C147/C152 retain dark world flank IDs3/4 and identical sockets despite the nearer upward camera");
        }
    }
    int viewmodelId = 136;
    for (const auto name : {"player-viewmodel-grips", "player-viewmodel-forward",
                           "player-viewmodel-downward-cut", "player-viewmodel-upward-slice",
                           "player-viewmodel-look-up", "player-viewmodel-look-down",
                           "player-viewmodel-lantern-high", "player-viewmodel-lantern-low",
                           "player-viewmodel-lantern-low-parry",
                           "player-viewmodel-lantern-low-look-down",
                           "player-viewmodel-lantern-high-look-up"})
    {
        const auto* viewmodel = FindDevelopmentCheckpoint(name);
        Check(viewmodel != nullptr && viewmodel->id == viewmodelId &&
                  FindDevelopmentCheckpoint(viewmodelId) == viewmodel &&
                  FindShowcaseCheckpoint(name) == nullptr,
              "viewmodel pose has a stable development-only name/ID and never enters the release route");
        ++viewmodelId;
    }
    const auto* lowParry = FindDevelopmentCheckpoint(144);
    const auto* lowLookDown = FindDevelopmentCheckpoint(145);
    const auto* highLookUp = FindDevelopmentCheckpoint(146);
    Check(lowParry != nullptr && lowParry->name == "player-viewmodel-lantern-low-parry" &&
              lowParry->baseShowcaseCheckpointId == 5 && lowParry->cameraX == -10.65f &&
              lowParry->cameraZ == -15.20f && lowParry->yaw == -1.57079632679f &&
              lowParry->pitch == -0.30f &&
              lowParry->rewardPose == DevelopmentRewardPose::HeldLow &&
              lowParry->combatPose == DevelopmentCombatPose::ParryActive &&
              FindShowcaseCheckpoint(lowParry->id) == nullptr,
          "low-lantern parry capture appends an isolated combined gameplay/render state");
    Check(lowLookDown != nullptr && lowLookDown->name == "player-viewmodel-lantern-low-look-down" &&
              lowLookDown->baseShowcaseCheckpointId == 5 && lowLookDown->cameraX == -10.65f &&
              lowLookDown->cameraZ == -15.20f && lowLookDown->yaw == -1.57079632679f &&
              lowLookDown->pitch == -0.32f &&
              lowLookDown->rewardPose == DevelopmentRewardPose::HeldLow &&
              lowLookDown->combatPose == DevelopmentCombatPose::Rest &&
              FindShowcaseCheckpoint(lowLookDown->id) == nullptr,
          "low-lantern look-down capture preserves the existing base-five carry state");
    Check(highLookUp != nullptr && highLookUp->name == "player-viewmodel-lantern-high-look-up" &&
              highLookUp->baseShowcaseCheckpointId == 5 && highLookUp->cameraX == -10.65f &&
              highLookUp->cameraZ == -15.20f && highLookUp->yaw == -1.57079632679f &&
              highLookUp->pitch == 0.28f &&
              highLookUp->rewardPose == DevelopmentRewardPose::HeldHigh &&
              highLookUp->combatPose == DevelopmentCombatPose::Rest &&
              FindShowcaseCheckpoint(highLookUp->id) == nullptr,
          "high-lantern look-up capture preserves the existing base-five carry state");
    horde::gameplay::simulation::GameSimulation stagedLowLookDown;
    horde::gameplay::simulation::GameSimulation stagedHighLookUp;
    Check(lowLookDown != nullptr && StageDevelopmentCheckpointSimulation(stagedLowLookDown, *lowLookDown) &&
              stagedLowLookDown.Snapshot().playerPitchRadians == -0.32f &&
              stagedLowLookDown.Snapshot().interaction.heldLightKind ==
                  interactions::HeldLightKind::RewardLantern &&
              stagedLowLookDown.Snapshot().interaction.heldLightPose ==
                  interactions::HeldLightPose::Low,
          "low-look-down viewmodel checkpoint stages both its actual camera pitch and low lantern state");
    Check(highLookUp != nullptr && StageDevelopmentCheckpointSimulation(stagedHighLookUp, *highLookUp) &&
              stagedHighLookUp.Snapshot().playerPitchRadians == 0.28f &&
              stagedHighLookUp.Snapshot().interaction.heldLightKind ==
                  interactions::HeldLightKind::RewardLantern &&
              stagedHighLookUp.Snapshot().interaction.heldLightPose ==
                  interactions::HeldLightPose::High,
          "high-look-up viewmodel checkpoint stages both its actual camera pitch and high lantern state");
    const DevelopmentCheckpoint* checkpoint = FindDevelopmentCheckpoint("pbr-sword-closeup");
    Check(checkpoint != nullptr && checkpoint->id == 100 && checkpoint->baseShowcaseCheckpointId == 0 &&
              checkpoint->name == std::string_view("pbr-sword-closeup") &&
              checkpoint->cameraX == 0.0f && checkpoint->cameraZ == 1.85f,
          "development close-up has a stable identity and imports the opening gameplay state");
    const DevelopmentCheckpoint* torch = FindDevelopmentCheckpoint("pbr-torch-fire");
    Check(torch != nullptr && torch->id == 101 && torch->baseShowcaseCheckpointId == 0 &&
              torch->cameraX == 0.0f && torch->cameraZ == 1.85f,
          "production torch/fire close-up has a stable isolated identity");
    const DevelopmentCheckpoint* player = FindDevelopmentCheckpoint("player-body-grips");
    Check(player != nullptr && player->id == 102 && player->baseShowcaseCheckpointId == 0 &&
              player->cameraX == 0.0f && player->cameraZ == 1.85f &&
              player->pitch < -0.28f,
          "player body/grips proof has a stable downward-view identity");
    const DevelopmentCheckpoint* fallback = FindDevelopmentCheckpoint("player-fallback-grips");
    Check(fallback != nullptr && fallback->baseShowcaseCheckpointId == 0 &&
              fallback->pitch == player->pitch,
          "procedural player A/B checkpoint uses the exact skinned grip view");
    Check(FindDevelopmentCheckpoint(102) == player && FindDevelopmentCheckpoint(105) == fallback,
          "Android debug automation resolves bounded development checkpoints by ID");
    const DevelopmentCheckpoint* ownerFeedback =
        FindDevelopmentCheckpoint("player-body-owner-feedback");
    Check(ownerFeedback != nullptr && ownerFeedback->id == 106 &&
              ownerFeedback->baseShowcaseCheckpointId == 0 && ownerFeedback->pitch < -0.25f,
          "owner arm-root and sword-cant regression has a stable first-person checkpoint");
    const DevelopmentCheckpoint* downward =
        FindDevelopmentCheckpoint("player-body-downward-cut");
    const DevelopmentCheckpoint* upward =
        FindDevelopmentCheckpoint("player-body-upward-slice");
    Check(downward != nullptr && downward->id == 107 &&
              downward->combatPose == DevelopmentCombatPose::DownwardCutActive &&
              upward != nullptr && upward->id == 108 &&
              upward->combatPose == DevelopmentCombatPose::UpwardSliceActive,
          "authoritative downward/upward owner regression poses have stable debug identities");
    const DevelopmentCheckpoint* glass =
        FindDevelopmentCheckpoint("glass-transport");
    Check(glass != nullptr && glass->id == 109 && glass->baseShowcaseCheckpointId == 4 &&
              glass->usesGlassFixture,
          "generic dielectric inspection has a stable debug identity and explicitly enables its fixture");
    const DevelopmentCheckpoint* glassFire =
        FindDevelopmentCheckpoint("glass-fire-transport");
    Check(glassFire != nullptr && glassFire->id == 110 &&
              glassFire->baseShowcaseCheckpointId == 0 && glassFire->usesGlassFixture,
          "fire-on dielectric proof reuses the exact imported fixture and camera");
    const DevelopmentCheckpoint* tintedGlass =
        FindDevelopmentCheckpoint("glass-tinted-transport");
    Check(tintedGlass != nullptr && tintedGlass->id == 111 &&
              tintedGlass->baseShowcaseCheckpointId == 0 && tintedGlass->usesGlassFixture &&
              tintedGlass->glassAttenuationColor[0] < 0.2f &&
              tintedGlass->glassAttenuationColor[1] > 0.7f &&
              tintedGlass->glassAttenuationDistance < 0.5f,
          "tinted dielectric proof has an intentionally channel-separated Beer-Lambert profile");
    const DevelopmentCheckpoint* millimetreGlass =
        FindDevelopmentCheckpoint("glass-millimetre-closed");
    Check(millimetreGlass != nullptr && millimetreGlass->id == 112 &&
              millimetreGlass->baseShowcaseCheckpointId == 4 &&
              millimetreGlass->usesGlassFixture &&
              millimetreGlass->glassDepthScale == 0.005f,
          "millimetre dielectric proof scales the same 0.2 m closed fixture to exactly 1 mm");
    const DevelopmentCheckpoint* edgeGlass =
        FindDevelopmentCheckpoint("glass-edge-fresnel");
    Check(edgeGlass != nullptr && edgeGlass->id == 113 &&
              edgeGlass->baseShowcaseCheckpointId == 4 && edgeGlass->usesGlassFixture &&
              edgeGlass->yaw < -0.50f && edgeGlass->yaw > -0.80f,
          "edge Fresnel proof retains a stable glancing camera and imported fixture route");
    const DevelopmentCheckpoint* chestUnlock =
        FindDevelopmentCheckpoint("lantern-chest-unlock");
    const DevelopmentCheckpoint* productionGlass =
        FindDevelopmentCheckpoint("lantern-glass-production");
    Check(chestUnlock != nullptr && chestUnlock->id == 114 &&
              chestUnlock->usesProductionRewardProps &&
              chestUnlock->stagesUnlockedChest &&
              !chestUnlock->productionLanternGlassOnly &&
              chestUnlock->cameraX == kRewardChestRoutePosition.x + 1.85f &&
              chestUnlock->cameraZ == kRewardChestRoutePosition.z &&
              QueryShowcaseZone(chestUnlock->cameraX, chestUnlock->cameraZ) ==
                  ShowcaseZone::Finale &&
              chestUnlock->pitch == -0.35f,
          "production chest unlock has a stable finale-room interaction framing");
    horde::gameplay::simulation::GameSimulation stagedChestGuidance;
    Check(chestUnlock != nullptr &&
              StageDevelopmentCheckpointSimulation(stagedChestGuidance,
                                                   *chestUnlock) &&
              stagedChestGuidance.Snapshot().chestReward.phase ==
                  interactions::ChestRewardPhase::ClosedUnlocked &&
              !stagedChestGuidance.Snapshot().chestReward.unlockPending &&
              stagedChestGuidance.Snapshot().finale.lichDefeated &&
              !stagedChestGuidance.Snapshot().finale.lanternClaimed,
          "chest-unlock checkpoint must freeze the exact post-delay light-on state before opening or claiming");
    Check(productionGlass != nullptr && productionGlass->id == 115 &&
              productionGlass->usesProductionRewardProps &&
              productionGlass->productionLanternGlassOnly &&
              productionGlass->cameraX == kRewardChestRoutePosition.x + 1.85f &&
              productionGlass->cameraZ == kRewardChestRoutePosition.z &&
              productionGlass->pitch == -0.35f,
          "production lantern glass has a stable full-bounds close inspection route");
    const DevelopmentCheckpoint* heldHigh = FindDevelopmentCheckpoint("lantern-held-high");
    const DevelopmentCheckpoint* heldLow = FindDevelopmentCheckpoint("lantern-held-low");
    const DevelopmentCheckpoint* glassTransmission =
        FindDevelopmentCheckpoint("lantern-glass-transmission");
    const DevelopmentCheckpoint* motionExtreme =
        FindDevelopmentCheckpoint("lantern-motion-extreme");
    Check(heldHigh != nullptr && heldHigh->id == 116 &&
              heldHigh->rewardPose == DevelopmentRewardPose::HeldHigh &&
              heldLow != nullptr && heldLow->id == 117 &&
              heldLow->rewardPose == DevelopmentRewardPose::HeldLow &&
              glassTransmission != nullptr && glassTransmission->id == 118 &&
              glassTransmission->rewardPose == DevelopmentRewardPose::GlassTransmission &&
              motionExtreme != nullptr && motionExtreme->id == 119 &&
              motionExtreme->rewardPose == DevelopmentRewardPose::MotionExtreme,
          "Task 8 held/glass/extreme checkpoints append stable IDs 116 through 119");
    horde::gameplay::simulation::GameSimulation stagedDownward;
    horde::gameplay::simulation::GameSimulation stagedUpward;
    DevelopmentCheckpointStageEvidence downwardEvidence{};
    DevelopmentCheckpointStageEvidence upwardEvidence{};
    StepFixedObservationCounter downwardStepCount{};
    StepFixedObservationCounter upwardStepCount{};
    const DevelopmentCheckpointStepFixedObservation downwardStepObservation{
        &downwardStepCount, BeginObservedStepFixed, CompleteObservedStepFixed};
    const DevelopmentCheckpointStepFixedObservation upwardStepObservation{
        &upwardStepCount, BeginObservedStepFixed, CompleteObservedStepFixed};
    Check(downward != nullptr &&
              StageDevelopmentCheckpointSimulation(stagedDownward, *downward,
                                                   &downwardEvidence,
                                                   &downwardStepObservation) &&
              stagedDownward.Snapshot().playerCombat.action ==
                  PlayerCombatAction::SwingActive &&
              downwardEvidence.actionTime >=
                  SwordCombat::kSwingActiveDuration - 0.025f &&
              downwardEvidence.consumedAttackEdges == 1u &&
              downwardEvidence.playerSwingEvents == 1u && stagedDownward.Events().Empty() &&
              downwardStepCount.started == downwardStepCount.completed &&
              downwardStepCount.completed == stagedDownward.Snapshot().tickIndex &&
              downwardStepCount.completed > 1u && !downwardStepCount.active &&
              !downwardStepCount.invalidPairing,
          "downward capture must stage one exact shared swing and observe every helper-owned fixed step before freezing feedback");
    Check(upward != nullptr &&
              StageDevelopmentCheckpointSimulation(stagedUpward, *upward,
                                                   &upwardEvidence,
                                                   &upwardStepObservation) &&
              stagedUpward.Snapshot().playerCombat.action ==
                  PlayerCombatAction::UpwardSliceActive &&
              upwardEvidence.actionTime >=
                  SwordCombat::kUpwardSliceActiveDuration - 0.025f &&
              upwardEvidence.consumedAttackEdges == 2u &&
              upwardEvidence.playerSwingEvents == 2u && stagedUpward.Events().Empty() &&
              upwardStepCount.started == upwardStepCount.completed &&
              upwardStepCount.completed == stagedUpward.Snapshot().tickIndex &&
              upwardStepCount.completed > downwardStepCount.completed &&
              !upwardStepCount.active && !upwardStepCount.invalidPairing,
          "upward capture must stage two exact shared swings and observe every helper-owned fixed step before freezing feedback");
    horde::gameplay::simulation::GameSimulation stagedHigh;
    horde::gameplay::simulation::GameSimulation stagedLow;
    horde::gameplay::simulation::GameSimulation stagedGlassTransmission;
    horde::gameplay::simulation::GameSimulation stagedMotionExtreme;
    StepFixedObservationCounter restStepCount{};
    const DevelopmentCheckpointStepFixedObservation restStepObservation{
        &restStepCount, BeginObservedStepFixed, CompleteObservedStepFixed};
    Check(heldHigh != nullptr &&
              StageDevelopmentCheckpointSimulation(
                  stagedHigh, *heldHigh, nullptr, &restStepObservation) &&
              stagedHigh.Snapshot().interaction.heldLightPose ==
                  interactions::HeldLightPose::High &&
              stagedHigh.Snapshot().lanternPendulum.forwardAngleRadians == 0.0f &&
              stagedHigh.Snapshot().lanternPendulum.torsionAngleRadians == 0.0f &&
              restStepCount.started == 1u && restStepCount.completed == 1u &&
              restStepCount.completed == stagedHigh.Snapshot().tickIndex &&
              !restStepCount.active && !restStepCount.invalidPairing,
          "held-high checkpoint imports a frozen rest pendulum and observes its one helper-owned fixed step");
    Check(heldLow != nullptr && StageDevelopmentCheckpointSimulation(stagedLow, *heldLow) &&
              stagedLow.Snapshot().interaction.heldLightPose ==
                  interactions::HeldLightPose::Low &&
              stagedLow.Snapshot().lanternPendulum.strafeAngularVelocity == 0.0f &&
              stagedLow.Snapshot().lanternPendulum.torsionAngularVelocity == 0.0f,
          "held-low checkpoint imports a frozen rest pendulum and real low carry state");
    Check(glassTransmission != nullptr &&
              StageDevelopmentCheckpointSimulation(stagedGlassTransmission,
                                                   *glassTransmission) &&
              stagedGlassTransmission.Snapshot().lanternPendulum.forwardAngleRadians == 0.30f &&
              stagedGlassTransmission.Snapshot().lanternPendulum.strafeAngleRadians == -0.16f &&
              stagedGlassTransmission.Snapshot().lanternPendulum.torsionAngleRadians == 0.12f &&
              stagedGlassTransmission.Snapshot().lanternPendulum.torsionAngularVelocity == -0.40f,
          "glass-transmission checkpoint freezes exact swing/torsion shared body state");
    Check(motionExtreme != nullptr &&
              StageDevelopmentCheckpointSimulation(stagedMotionExtreme, *motionExtreme) &&
              stagedMotionExtreme.Snapshot().lanternPendulum.forwardAngleRadians == 0.82f &&
              stagedMotionExtreme.Snapshot().lanternPendulum.strafeAngularVelocity == -1.60f &&
              stagedMotionExtreme.Snapshot().lanternPendulum.torsionAngleRadians == 0.28f &&
              stagedMotionExtreme.Snapshot().lanternPendulum.torsionAngularVelocity == -0.90f &&
              stagedMotionExtreme.Snapshot().lanternPendulum.previousPivotVelocity[0] == 3.8f,
          "motion-extreme checkpoint preserves exact imported swing/torsion and hinge history");
    const DevelopmentCheckpoint* wallHigh =
        FindDevelopmentCheckpoint("lantern-wall-high");
    const DevelopmentCheckpoint* wallLow =
        FindDevelopmentCheckpoint("lantern-wall-low");
    Check(wallHigh != nullptr && wallHigh->id == 132 &&
              wallHigh->baseShowcaseCheckpointId == 2 &&
              wallHigh->cameraX == 0.0f && wallHigh->cameraZ == -9.70f &&
              wallHigh->yaw == 0.0f &&
              wallHigh->rewardPose == DevelopmentRewardPose::HeldHigh &&
              wallHigh->rewardForwardAngleRadians == 0.0f &&
              wallHigh->rewardStrafeAngleRadians == 0.0f &&
              wallHigh->rewardTorsionAngleRadians == 0.0f,
          "near-wall high checkpoint appends stable ID 132 at the real z=-10 fixture");
    Check(wallLow != nullptr && wallLow->id == 133 &&
              wallLow->baseShowcaseCheckpointId == 2 &&
              wallLow->cameraX == 0.0f && wallLow->cameraZ == -9.70f &&
              wallLow->yaw == 0.0f &&
              wallLow->rewardPose == DevelopmentRewardPose::HeldLow &&
              wallLow->rewardForwardAngleRadians == 0.0f &&
              wallLow->rewardStrafeAngleRadians == 0.52359877560f &&
              wallLow->rewardTorsionAngleRadians == 0.34906585040f,
          "near-wall low checkpoint appends stable ID 133 with representative swing and torsion");
    const DevelopmentCheckpoint* lookUp =
        FindDevelopmentCheckpoint("lantern-held-look-up");
    const auto* sideHigh=FindDevelopmentCheckpoint("chapter-lantern-side-wall-high");
    const auto* sideLow=FindDevelopmentCheckpoint("chapter-lantern-side-wall-low");
    Check(sideHigh && sideLow && sideHigh->id==216 && sideLow->id==217 &&
          sideHigh->cameraX==-16.0f && sideHigh->cameraZ==-13.84f &&
          sideHigh->yaw==-1.57079632679f && sideLow->cameraX==sideHigh->cameraX &&
          sideLow->cameraZ==sideHigh->cameraZ && sideLow->yaw==sideHigh->yaw &&
          sideHigh->rewardPose==DevelopmentRewardPose::HeldHigh &&
          sideLow->rewardPose==DevelopmentRewardPose::HeldLow &&
          DevelopmentCheckpointRequiresAuthoredChapter(*sideHigh) &&
          DevelopmentCheckpointRequiresAuthoredChapter(*sideLow),
          "side-wall capture freezes the actual chapter pose beside the coloured passage wall");
    for(const auto& expected : std::array<std::pair<std::string_view, int>,3>{{
        {"chapter-niche-rect",218},{"chapter-niche-arch",219},{"chapter-niche-east",220}}})
    {
        const auto* niche=FindDevelopmentCheckpoint(expected.first);
        Check(niche && niche->id==expected.second &&
              DevelopmentCheckpointRequiresAuthoredChapter(*niche) &&
              !niche->stagesRescueExterior && !niche->primaryArmsMayBeOutsideFrame &&
              niche->baseShowcaseCheckpointId==11 &&
              niche->usesProductionRewardProps &&
              niche->combatPose==DevelopmentCombatPose::Rest &&
              niche->rewardPose==DevelopmentRewardPose::HeldHigh && niche->pitch==-.32f,
              "niche inspection uses authored scene and keeps real primary ownership checks");
    }
    Check(lookUp != nullptr && lookUp->id == 134 &&
              lookUp->rewardPose == DevelopmentRewardPose::HeldHigh &&
              lookUp->pitch == 0.28f,
          "maximum-upward-look lantern checkpoint protects the block forearm cull regression");
    const DevelopmentCheckpoint* chestHeldHigh =
        FindDevelopmentCheckpoint("lantern-chest-held-high");
    Check(chestHeldHigh != nullptr && chestHeldHigh->id == 135 &&
              chestHeldHigh->baseShowcaseCheckpointId == 10 &&
              chestHeldHigh->cameraX == kRewardChestRoutePosition.x + 1.30f &&
              chestHeldHigh->cameraZ == kRewardChestRoutePosition.z &&
              chestHeldHigh->yaw == -1.57079632679f &&
              chestHeldHigh->rewardPose == DevelopmentRewardPose::HeldHigh &&
              QueryShowcaseZone(chestHeldHigh->cameraX, chestHeldHigh->cameraZ) ==
                  ShowcaseZone::Finale,
          "post-claim chest checkpoint freezes the exact finale-room carry pose above the low chest footprint");
    // A real chapter capture must retain the authored pose through BOTH reward
    // imports, including the hand target used to construct the frozen pendulum.
    for (const auto* capture : {heldHigh, heldLow, glassTransmission, motionExtreme,
                                chestHeldHigh, wallHigh, wallLow, lookUp, sideHigh, sideLow})
    {
        simulation::GameSimulationConfig chapterConfig;
        chapterConfig.developmentRescueJourney = true;
        simulation::GameSimulation chapterCapture(chapterConfig);
        simulation::GameSimulation legacyCapture;
        Check(capture != nullptr && StageDevelopmentCheckpointSimulation(chapterCapture, *capture) &&
              StageDevelopmentCheckpointSimulation(legacyCapture, *capture),
              "reward capture stages with rescue enabled");
        if (capture == nullptr) continue;
        const auto chapter = chapterCapture.Snapshot();
        const auto legacy = legacyCapture.Snapshot();
        Check(chapter.playerX == capture->cameraX && chapter.playerZ == capture->cameraZ &&
              chapter.playerYawRadians == capture->yaw && chapter.playerPitchRadians == capture->pitch &&
              chapter.playerSupportWorldY == legacy.playerSupportWorldY,
              "rescue reward capture preserves authored camera and support");
        Check(chapter.rewardLanternWorldFromHinge == legacy.rewardLanternWorldFromHinge &&
              chapter.lanternPendulum.worldFromBody == legacy.lanternPendulum.worldFromBody &&
              chapter.lanternPendulum.previousPivotPosition == legacy.lanternPendulum.previousPivotPosition &&
              chapter.lanternPendulum.previousPivotVelocity == legacy.lanternPendulum.previousPivotVelocity,
              "rescue capture freezes pendulum at the authored hand rather than the recovery landing");
        Check(chapterCapture.Events().Empty() && chapter.tickIndex == legacy.tickIndex,
              "capture placement introduces no extra fixed step or feedback");
        // Ordinary reconstruction must still use the safe lower landing.
        chapterCapture.ImportRewardCheckpoint(chapter.chestReward, chapter.interaction, chapter.finale);
        Check(chapterCapture.Snapshot().playerX == traversal::kLowerLanding.x &&
              chapterCapture.Snapshot().playerZ == traversal::kLowerLanding.z &&
              chapterCapture.Snapshot().playerSupportWorldY == kRouteFloorWorldY,
              "public reward import retains lower-side rescue recovery");
    }
    {
        // Match the Windows chapter-capture launch, rather than the historical
        // default-config reward fixtures above. This checks frozen pose inputs;
        // it neither projects the rig nor admits a zero-arm RT capture.
        const auto* niche = FindDevelopmentCheckpoint("chapter-niche-rect");
        simulation::GameSimulation nicheCapture(simulation::ProductionGameSimulationConfig());
        nicheCapture.SetDevelopmentRescueJourney(true, true);
        nicheCapture.SetPresentationAspect(16.0f / 9.0f);
        const auto before = nicheCapture.Snapshot();
        StepFixedObservationCounter steps{};
        const DevelopmentCheckpointStepFixedObservation observer{
            &steps, BeginObservedStepFixed, CompleteObservedStepFixed};
        const bool staged = niche != nullptr && StageDevelopmentCheckpointSimulation(
            nicheCapture, *niche, nullptr, &observer);
        Check(staged, "production rect-niche pose stages through the Windows generic capture path");
        if (staged)
        {
            const auto pose = nicheCapture.Snapshot();
            const auto torso = traversal::RescueTorsoOffset(pose.rescue);
            Check(pose.playerX == niche->cameraX && pose.playerZ == niche->cameraZ &&
                      pose.playerYawRadians == niche->yaw && pose.playerPitchRadians == niche->pitch &&
                      pose.playerSupportWorldY == kRouteFloorWorldY && pose.playerHeightDelta == 0.0f &&
                      pose.playerGrounded,
                  "production rect-niche retains the authored camera and actual lower-floor support");
            const auto* base = FindShowcaseCheckpoint(niche->baseShowcaseCheckpointId);
            const float expectedStageTravel = base != nullptr
                ? std::hypot(niche->cameraX - base->x, niche->cameraZ - base->z)
                : std::numeric_limits<float>::quiet_NaN();
            const auto movementDiagnosticPrecision = std::cout.precision();
            std::cout << std::setprecision(9) << "rect-niche displacement-components walkTime="
                      << before.walkTime << "->" << pose.walkTime << " walkAmount=" << pose.walkAmount
                      << " speed=" << pose.playerMovementSpeedMetresPerSecond
                      << " authoritativeTravel=" << pose.playerTravelledThisTick
                      << " crouch=" << pose.crouchActive << " crouchDrop=" << pose.playerCrouchDropMetres
                      << " equipmentStowed=" << pose.rescue.equipmentStowed
                      << " ropeHands=" << pose.rescue.ropeHandsActive
                      << " torso=" << torso.x << ',' << torso.y << ',' << torso.z;
            std::cout << " baseToAuthoredDistance=" << expectedStageTravel;
            std::cout << '\n';
            std::cout.precision(movementDiagnosticPrecision);
            Check(pose.walkAmount == 0.0f && pose.walkTime == before.walkTime &&
                      pose.playerMovementSpeedMetresPerSecond == 0.0f && base != nullptr &&
                      std::abs(pose.playerTravelledThisTick - expectedStageTravel) < 0.00001f &&
                      !pose.crouchActive && pose.playerCrouchDropMetres == 0.0f &&
                      !pose.rescue.equipmentStowed && !pose.rescue.ropeHandsActive &&
                      torso.x == 0.0f && torso.y == 0.0f && torso.z == 0.0f,
                  "zero-delta rect-niche records its authored relocation without rendered walking, crouch or rope displacement");
            Check(pose.interaction.heldLightKind == interactions::HeldLightKind::RewardLantern &&
                      pose.interaction.heldLightPose == interactions::HeldLightPose::High &&
                      pose.interaction.heldLightPoseProgress == 1.0f &&
                      pose.chestReward.phase == interactions::ChestRewardPhase::LanternClaimed,
                  "production rect-niche imports the actual fully raised claimed lantern");
            Check(steps.started == 1u && steps.completed == 1u && !steps.active && !steps.invalidPairing &&
                      pose.tickIndex == before.tickIndex + 1u && pose.walkTime == 0.0f &&
                      pose.playerAnimation.locomotionTime == 0.0f && nicheCapture.Events().Empty(),
                  "rect-niche observes one zero-delta publication without elapsed locomotion or feedback");
            const auto& hinge = pose.rewardLanternWorldFromHinge;
            const auto expectedBody = interactions::ComposeLanternPendulumBodyTransform(
                hinge, niche->rewardForwardAngleRadians, niche->rewardStrafeAngleRadians,
                niche->rewardTorsionAngleRadians,
                pose.heldItemKinematics.rewardLanternPresentationYawRadians);
            Check(pose.lanternPendulum.initialized && pose.lanternPendulum.worldFromBody == expectedBody &&
                      pose.lanternPendulum.previousPivotPosition ==
                          std::array<float, 3>{{hinge[12], hinge[13], hinge[14]}} &&
                      pose.lanternPendulum.previousHandForward ==
                          std::array<float, 3>{{hinge[8], hinge[9], hinge[10]}},
                  "rect-niche pendulum is composed from the final authored hand hinge");
            bool finite = true;
            for (float value : hinge) finite = finite && std::isfinite(value);
            for (float value : pose.lanternPendulum.worldFromBody) finite = finite && std::isfinite(value);
            for (float value : pose.heldItemKinematics.leftHandLocal) finite = finite && std::isfinite(value);
            for (float value : pose.heldItemKinematics.rightHandLocal) finite = finite && std::isfinite(value);
            Check(finite, "rect-niche publishes finite projection inputs and rigid carried transforms");
            const bool restaged = StageDevelopmentCheckpointSimulation(nicheCapture, *niche);
            const auto& reimported = nicheCapture.Snapshot();
            const auto restageDiagnosticPrecision = std::cout.precision();
            std::cout << std::setprecision(9) << "rect-niche restage-components staged=" << restaged
                      << " tick=" << pose.tickIndex << "->" << reimported.tickIndex
                      << " walkTime=" << pose.walkTime << "->" << reimported.walkTime
                      << " locomotionTime=" << pose.playerAnimation.locomotionTime << "->"
                      << reimported.playerAnimation.locomotionTime
                      << " camera=" << (reimported.playerX == pose.playerX && reimported.playerZ == pose.playerZ &&
                          reimported.playerYawRadians == pose.playerYawRadians &&
                          reimported.playerPitchRadians == pose.playerPitchRadians)
                      << " support=" << (reimported.playerSupportWorldY == pose.playerSupportWorldY)
                      << " hinge=" << (reimported.rewardLanternWorldFromHinge == hinge)
                      << " pendulum=" << (reimported.lanternPendulum == pose.lanternPendulum)
                      << " eventsEmpty=" << nicheCapture.Events().Empty() << '\n';
            std::cout.precision(restageDiagnosticPrecision);
            Check(restaged && reimported.tickIndex == pose.tickIndex + 1u &&
                      reimported.walkTime == pose.walkTime &&
                      reimported.playerAnimation.locomotionTime == pose.playerAnimation.locomotionTime &&
                      reimported.playerX == pose.playerX && reimported.playerZ == pose.playerZ &&
                      reimported.playerYawRadians == pose.playerYawRadians &&
                      reimported.playerPitchRadians == pose.playerPitchRadians &&
                      reimported.playerSupportWorldY == pose.playerSupportWorldY &&
                      reimported.rewardLanternWorldFromHinge == hinge &&
                      reimported.lanternPendulum == pose.lanternPendulum && nicheCapture.Events().Empty(),
                  "restaging publishes one zero-delta tick with unchanged camera, hinge, pendulum and elapsed time");
            const auto precision = std::cout.precision();
            std::cout << std::setprecision(9) << "rect-niche projection-inputs yaw=" << pose.playerYawRadians
                      << " pitch=" << pose.playerPitchRadians << " supportY=" << pose.playerSupportWorldY
                      << " left=" << pose.heldItemKinematics.leftHandLocal[0] << ','
                      << pose.heldItemKinematics.leftHandLocal[1] << ',' << pose.heldItemKinematics.leftHandLocal[2]
                      << " right=" << pose.heldItemKinematics.rightHandLocal[0] << ','
                      << pose.heldItemKinematics.rightHandLocal[1] << ',' << pose.heldItemKinematics.rightHandLocal[2]
                      << " visibility=NOT_EVALUATED\n";
            std::cout.precision(precision);
        }
    }
    horde::gameplay::simulation::GameSimulation stagedWallHigh;
    horde::gameplay::simulation::GameSimulation stagedWallLow;
    horde::gameplay::simulation::GameSimulation stagedLookUp;
    horde::gameplay::simulation::GameSimulation stagedChestHeldHigh;
    Check(lookUp != nullptr &&
              StageDevelopmentCheckpointSimulation(stagedLookUp, *lookUp) &&
              stagedLookUp.Snapshot().playerPitchRadians == 0.28f &&
              stagedLookUp.Snapshot().interaction.heldLightPose ==
                  interactions::HeldLightPose::High,
          "maximum-upward-look checkpoint freezes the exact claimed-lantern pitch and pose");
    Check(chestHeldHigh != nullptr &&
              StageDevelopmentCheckpointSimulation(stagedChestHeldHigh,
                                                   *chestHeldHigh) &&
              stagedChestHeldHigh.Snapshot().playerX ==
                  kRewardChestRoutePosition.x + 1.30f &&
              stagedChestHeldHigh.Snapshot().playerZ ==
                  kRewardChestRoutePosition.z &&
              stagedChestHeldHigh.Snapshot().interaction.heldLightPose ==
                  interactions::HeldLightPose::High &&
              stagedChestHeldHigh.Snapshot().heldItemKinematics.
                  leftHandLocal[2] >= 1.02f &&
              stagedChestHeldHigh.Snapshot().heldItemKinematics.
                  leftHandLocal[2] <= 1.05f &&
              items::ComputeRewardLanternForwardClearance(
                  stagedChestHeldHigh.Snapshot().playerX,
                  stagedChestHeldHigh.Snapshot().playerZ,
                  std::sin(stagedChestHeldHigh.Snapshot().playerYawRadians),
                  -std::cos(stagedChestHeldHigh.Snapshot().playerYawRadians)) >
                  2.65f &&
              items::ComputeRewardLanternForwardClearance(
                  stagedChestHeldHigh.Snapshot().playerX,
                  stagedChestHeldHigh.Snapshot().playerZ,
                  std::sin(stagedChestHeldHigh.Snapshot().playerYawRadians),
                  -std::cos(stagedChestHeldHigh.Snapshot().playerYawRadians)) <
                  2.67f,
          "post-claim chest checkpoint preserves open held-prop clearance while player movement remains blocked by the floor chest");
    Check(wallHigh != nullptr &&
              StageDevelopmentCheckpointSimulation(stagedWallHigh, *wallHigh) &&
              stagedWallHigh.Snapshot().playerX == 0.0f &&
              stagedWallHigh.Snapshot().playerZ == -9.70f &&
              stagedWallHigh.Snapshot().interaction.heldLightPose ==
                  interactions::HeldLightPose::High &&
              stagedWallHigh.Snapshot().heldItemKinematics.
                  rewardLanternPresentationYawRadians > 1.50f &&
              stagedWallHigh.Snapshot().rewardLanternWorldFromHinge[14] > -9.90f &&
              stagedWallHigh.Snapshot().rewardLanternWorldFromHinge[14] < -9.715f &&
              stagedWallHigh.Snapshot().lanternPendulum.worldFromBody ==
                  interactions::ComposeLanternPendulumBodyTransform(
                      stagedWallHigh.Snapshot().rewardLanternWorldFromHinge,
                      0.0f, 0.0f, 0.0f,
                      stagedWallHigh.Snapshot().heldItemKinematics.
                          rewardLanternPresentationYawRadians),
          "near-wall high checkpoint freezes the shared wall-retracted hinge and authoritative sideways body camera-side of the fixture");
    Check(wallLow != nullptr &&
              StageDevelopmentCheckpointSimulation(stagedWallLow, *wallLow) &&
              stagedWallLow.Snapshot().playerX == 0.0f &&
              stagedWallLow.Snapshot().playerZ == -9.70f &&
              stagedWallLow.Snapshot().interaction.heldLightPose ==
                  interactions::HeldLightPose::Low &&
              stagedWallLow.Snapshot().lanternPendulum.strafeAngleRadians ==
                  wallLow->rewardStrafeAngleRadians &&
              stagedWallLow.Snapshot().lanternPendulum.torsionAngleRadians ==
                  wallLow->rewardTorsionAngleRadians &&
              stagedWallLow.Snapshot().lanternPendulum.worldFromBody ==
                  interactions::ComposeLanternPendulumBodyTransform(
                      stagedWallLow.Snapshot().rewardLanternWorldFromHinge,
                      wallLow->rewardForwardAngleRadians,
                      wallLow->rewardStrafeAngleRadians,
                      wallLow->rewardTorsionAngleRadians,
                      stagedWallLow.Snapshot().heldItemKinematics.
                          rewardLanternPresentationYawRadians),
          "near-wall low checkpoint freezes raw pendulum continuity plus the exact authoritative collision-bounded body transform");
    std::size_t lanternSweepCount = 0u;
    bool sweepHasHigh = false;
    bool sweepHasLow = false;
    bool sweepHasAlternateCamera = false;
    for (const DevelopmentCheckpoint& candidate : kDevelopmentCheckpoints)
    {
        if (!candidate.name.starts_with("lantern-sweep-")) continue;
        ++lanternSweepCount;
        sweepHasHigh = sweepHasHigh ||
            candidate.rewardPose == DevelopmentRewardPose::HeldHigh;
        sweepHasLow = sweepHasLow ||
            candidate.rewardPose == DevelopmentRewardPose::HeldLow;
        sweepHasAlternateCamera = sweepHasAlternateCamera ||
            candidate.name.ends_with("alt-camera");
        const float cone = std::sqrt(
            candidate.rewardForwardAngleRadians * candidate.rewardForwardAngleRadians +
            candidate.rewardStrafeAngleRadians * candidate.rewardStrafeAngleRadians);
        Check(cone <= 0.95994f,
              "every GPU lantern stress import remains inside the 55-degree hard cone");
        horde::gameplay::simulation::GameSimulation stagedSweep;
        Check(StageDevelopmentCheckpointSimulation(stagedSweep, candidate) &&
                  stagedSweep.Snapshot().lanternPendulum.forwardAngleRadians ==
                      candidate.rewardForwardAngleRadians &&
                  stagedSweep.Snapshot().lanternPendulum.strafeAngleRadians ==
                      candidate.rewardStrafeAngleRadians &&
                  stagedSweep.Snapshot().lanternPendulum.torsionAngleRadians ==
                      candidate.rewardTorsionAngleRadians &&
                  stagedSweep.Snapshot().lanternPendulum.torsionAngularVelocity ==
                      candidate.rewardTorsionAngularVelocity,
              "each GPU lantern stress checkpoint imports and freezes its exact authoritative pendulum");
    }
    Check(lanternSweepCount == 12u && sweepHasHigh && sweepHasLow &&
              sweepHasAlternateCamera,
          "reachable-angle GPU stress covers cone cardinals, hard diagonals, both poses, and alternate cameras");
    Check(FindDevelopmentCheckpoint("opening") == nullptr,
          "release checkpoint names cannot resolve through the development lookup");

    const std::filesystem::path sourceRoot{"C:/source/horde"};
    const auto enabled = ResolveDevelopmentStaticAssetDirectory(true, true, sourceRoot);
    Check(enabled == sourceRoot / "assets/models/weapons/meshy/runtime-development",
          "Debug development capture resolves only the audited source-tree derivative");
    Check(ResolveDevelopmentStaticAssetDirectory(true, false, sourceRoot).empty(),
          "ordinary Debug gameplay does not silently activate source-tree assets");
    Check(ResolveDevelopmentStaticAssetDirectory(false, true, sourceRoot).empty(),
          "packaged Release disables source-tree fallback even when a path is supplied");
    Check(UseGenericStaticAssetForCheckpoint("pbr-sword-closeup"),
          "the explicit development checkpoint activates generic static metadata");
    Check(UseGenericStaticAssetForCheckpoint("pbr-torch-fire"),
          "the production torch/fire checkpoint activates the generic static slot");
    Check(!UseGenericStaticAssetForCheckpoint("lantern-drop"),
          "the historical external checkpoint literal does not activate the generic proof");

    if (failures != 0)
    {
        std::cerr << failures << " development static asset assertion(s) failed\n";
        return 1;
    }
    std::cout << "Development static asset policy passed\n";
    return 0;
}

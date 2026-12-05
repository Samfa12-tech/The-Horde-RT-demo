#include "vulkan/raytracing/CharacterRenderSlot.h"
#include "vulkan/raytracing/DynamicBlasSynchronization.h"
#include "vulkan/raytracing/RtSceneRouteConstants.h"
#include "vulkan/raytracing/RtSceneRecordObservation.h"
#include "vulkan/raytracing/RtSceneTuning.h"
#include "vulkan/raytracing/SimulationFrameAdapter.h"
#include "vulkan/raytracing/TlasInstanceRefresh.h"
#include "platform/android/AndroidRtLabState.h"
#include "platform/windows/WindowsCaptureContracts.h"
#include "KeeperLowerBodyWitnesses.h"
#include "scene/TriangleDissolve.h"
#include "scene/TavernKeeperReplyPose.h"
#include "CompiledShaderContracts.h"
#include "gameplay/effects/KeeperCastPresentation.h"

#include <cmath>
#include <atomic>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>

namespace
{

bool Require(const bool condition, const char* message)
{
    if (condition) return true;
    std::cerr << "FAIL: " << message << '\n';
    return false;
}

bool Near(const float actual, const float expected, const float tolerance = 0.00001f)
{
    return std::abs(actual - expected) <= tolerance;
}

bool HasInvertibleLinearTransform(const VkTransformMatrixKHR& transform)
{
    const float determinant =
        transform.matrix[0][0] *
            (transform.matrix[1][1] * transform.matrix[2][2] -
             transform.matrix[1][2] * transform.matrix[2][1]) -
        transform.matrix[0][1] *
            (transform.matrix[1][0] * transform.matrix[2][2] -
             transform.matrix[1][2] * transform.matrix[2][0]) +
        transform.matrix[0][2] *
            (transform.matrix[1][0] * transform.matrix[2][1] -
             transform.matrix[1][1] * transform.matrix[2][0]);
    return std::abs(determinant) > 0.00001f;
}

struct CharacterObservationClock
{
    std::size_t reads = 0u;
};

std::uint64_t ReadCharacterObservationClock(void* user) noexcept
{
    auto& clock = *static_cast<CharacterObservationClock*>(user);
    return clock.reads++ == 0u ? 300u : 335u;
}

std::filesystem::path FindRepoRoot()
{
    std::filesystem::path candidate = std::filesystem::current_path();
    for (int depth = 0; depth < 6; ++depth)
    {
        if (std::filesystem::exists(candidate / "assets/models/enemies/meshy/skeleton_biped_merged_animations_v01.glb"))
        {
            return candidate;
        }
        if (!candidate.has_parent_path()) break;
        candidate = candidate.parent_path();
    }
    return {};
}

std::string ReadTextFile(const std::filesystem::path& path)
{
    std::ifstream input(path, std::ios::binary);
    std::ostringstream text;
    text << input.rdbuf();
    std::string normalized = text.str();
    std::size_t position = 0u;
    while ((position = normalized.find("\r\n", position)) != std::string::npos)
    {
        normalized.replace(position, 2u, "\n");
        ++position;
    }
    return normalized;
}

std::size_t CountOccurrences(const std::string& text, const std::string_view needle)
{
    std::size_t count = 0u;
    std::size_t position = 0u;
    while ((position = text.find(needle, position)) != std::string::npos)
    {
        ++count;
        position += needle.size();
    }
    return count;
}

bool HasCoherentAndroidTuning(const std::string& renderFrame,const std::string& routeReset)
{
    return renderFrame.find(
        "const horde::vulkan::raytracing::RtSceneTuning rtLabTuning = context.environmentSurvey\n"
        "            ? horde::vulkan::raytracing::RtSceneTuning{} : gRtLabState.Snapshot();") != std::string::npos &&
        CountOccurrences(renderFrame,"gRtLabState.Snapshot()") == 1u &&
        renderFrame.find("simulationInput.waterfallWidthScale = rtLabTuning.waterfallWidthScale;") != std::string::npos &&
        renderFrame.find("rtLabTuning, context.graphicsSettings.shadowQuality);") != std::string::npos &&
        renderFrame.find("                    rtLabTuning, std::nullopt, std::nullopt,") != std::string::npos &&
        CountOccurrences(routeReset,"gRtLabState.Reset();") == 1u;
}

} // namespace

int main()
{
    using namespace horde::gameplay;
    using namespace horde::vulkan::raytracing;

    {
        PresentableTinyRtScene normal;
        if(!Require(!normal.ForestSurroundingsSelected(),"woodland is scoped to the authored chapter"))return 1;
        normal.SetDevelopmentRescueJourney(true);
        if(!Require(normal.ForestSurroundingsSelected(),"normal private chapter selects immutable woodland"))return 1;
        if(!Require(normal.SetSharedForestGeometryEnabled(true) && !normal.ForestSurroundingsSelected(),
            "explicit shared64 control excludes480 rather than combining rosters"))return 1;
        if(!Require(normal.SetSharedForestGeometryEnabled(false) && normal.ForestSurroundingsSelected(),
            "returning to normal content restores480 selection before resource creation"))return 1;
    }
#if defined(_DEBUG)
    {
        PresentableTinyRtScene scene;std::string error;
        using Mode=PresentableTinyRtScene::ForestRouteProofMode;
        if(!Require(scene.SetForestRouteProofMode(Mode::BakedF01North68,error) && !scene.SetSharedForestGeometryEnabled(true),
            "prototype-first selection forbids simultaneous shared/older rosters"))return 1;
        PresentableTinyRtScene full;
        if(!Require(full.SetForestRouteProofMode(Mode::BakedSurroundings480,error) && !full.SetSharedForestGeometryEnabled(true),
            "full-route480 is exclusively baked without shared master duplication"))return 1;
        PresentableTinyRtScene shared;
        if(!Require(shared.SetSharedForestGeometryEnabled(true) && !shared.SetForestRouteProofMode(Mode::BakedSurroundings480,error),
            "shared-first cannot combine full-route480 and original64 instances"))return 1;
        PresentableTinyRtScene other;
        if(!Require(other.SetSharedForestGeometryEnabled(true) && !other.SetForestRouteProofMode(Mode::BakedF01North68,error),
            "shared-first selection cannot silently activate overlapping68 prototype"))return 1;
    }
#endif
    static_assert(CharacterRenderSlot::kTlasInstanceIndex == 2u);
    static_assert(CharacterRenderSlot::kSecondSkeletonTlasInstanceIndex == 18u);
    static_assert(CharacterRenderSlot::kMaximumSkeletonPoseBuckets == 2u);
    static_assert(static_cast<std::uint32_t>(WaterQuality::Off) == 0u);
    static_assert(static_cast<std::uint32_t>(WaterQuality::Mobile) == 1u);
    static_assert(static_cast<std::uint32_t>(WaterQuality::High) == 2u);
    static_assert(static_cast<std::uint32_t>(RtWorkloadPreset::Lean) == 0u);
    static_assert(static_cast<std::uint32_t>(RtWorkloadPreset::Authored) == 1u);
    static_assert(static_cast<std::uint32_t>(RtWorkloadPreset::Max) == 2u);

    using horde::platform::android::AndroidRtLabState;
    using horde::platform::android::RtLabUnlockDecisionInputs;
    using horde::platform::android::ShouldPersistRtLabUnlock;

    AndroidRtLabState androidTuning;
    RtSceneTuning androidUnclamped;
    androidUnclamped.waterfallWidthScale = 3.0f;
    androidUnclamped.finaleRoofOpenOverride = -1.0f;
    androidUnclamped.finaleDawnRevealOverride = 2.0f;
    androidUnclamped.fogDensityScale = -1.0f;
    androidUnclamped.fireStrengthScale = 3.0f;
    androidUnclamped.fireTurbulenceScale = -1.0f;
    androidUnclamped.fireSmokeScale = 3.0f;
    androidUnclamped.glassTransmission = 3.0f;
    androidUnclamped.glassIor = -1.0f;
    androidUnclamped.glassRoughness = 3.0f;
    androidUnclamped.glassFixtureVisible = true;
    androidUnclamped.glassAttenuationColor = {-1.0f, 0.5f, 3.0f};
    androidUnclamped.glassAttenuationDistance = -2.0f;
    androidUnclamped.glassDepthScale = 4.0f;
    androidUnclamped.lights[static_cast<std::size_t>(RtLightGroup::Staff)] = {999.0f, 3.0f};
    androidUnclamped.workloadPreset = RtWorkloadPreset::Max;
    androidTuning.Replace(androidUnclamped);
    const RtSceneTuning androidClamped = androidTuning.Snapshot();
    bool ok = true;
    ok &= Require(Near(androidClamped.waterfallWidthScale, 2.0f) &&
                      Near(*androidClamped.finaleRoofOpenOverride, 0.0f) &&
                      Near(*androidClamped.finaleDawnRevealOverride, 1.0f) &&
                      Near(androidClamped.fogDensityScale, 0.0f) &&
                      Near(androidClamped.fireStrengthScale, 2.0f) &&
                      Near(androidClamped.fireTurbulenceScale, 0.0f) &&
                      Near(androidClamped.fireSmokeScale, 2.0f) &&
                      Near(androidClamped.glassTransmission, 1.0f) &&
                      Near(androidClamped.glassIor, 1.0f) &&
                      Near(androidClamped.glassRoughness, 1.0f) &&
                      androidClamped.glassFixtureVisible &&
                      Near(androidClamped.glassAttenuationColor[0], 0.0f) &&
                      Near(androidClamped.glassAttenuationColor[1], 0.5f) &&
                      Near(androidClamped.glassAttenuationColor[2], 1.0f) &&
                      Near(androidClamped.glassAttenuationDistance, 0.0f) &&
                      Near(androidClamped.glassDepthScale, 1.0f) &&
                      Near(androidClamped.lights[static_cast<std::size_t>(RtLightGroup::Staff)].hueDegrees, 180.0f) &&
                      Near(androidClamped.lights[static_cast<std::size_t>(RtLightGroup::Staff)].intensityScale, 2.0f) &&
                      androidClamped.workloadPreset == RtWorkloadPreset::Max,
                  "Android RT Lab publication did not atomically clamp a complete tuning snapshot");
    androidTuning.SetFire(-1.0f, 0.75f, 3.0f);
    const RtSceneTuning androidFire = androidTuning.Snapshot();
    ok &= Require(Near(androidFire.fireStrengthScale, 0.0f) &&
                      Near(androidFire.fireTurbulenceScale, 0.75f) &&
                      Near(androidFire.fireSmokeScale, 2.0f),
                  "Android RT Lab fire controls did not publish one clamped tuning snapshot");
    androidTuning.Reset();
    const RtSceneTuning androidReset = androidTuning.Snapshot();
    ok &= Require(Near(androidReset.waterfallWidthScale, 1.0f) &&
                      !androidReset.finaleRoofOpenOverride.has_value() &&
                      !androidReset.finaleDawnRevealOverride.has_value() &&
                      Near(androidReset.fogDensityScale, 1.0f) &&
                      Near(androidReset.fireStrengthScale, 1.0f) &&
                      Near(androidReset.fireTurbulenceScale, 1.0f) &&
                      Near(androidReset.fireSmokeScale, 1.0f) &&
                      Near(androidReset.glassTransmission, 0.94f) &&
                      Near(androidReset.glassIor, 1.52f) &&
                      Near(androidReset.glassRoughness, 0.12f) &&
                      !androidReset.glassFixtureVisible &&
                      Near(androidReset.glassAttenuationColor[0], 0.72f) &&
                      Near(androidReset.glassAttenuationColor[1], 0.90f) &&
                      Near(androidReset.glassAttenuationColor[2], 1.0f) &&
                      Near(androidReset.glassAttenuationDistance, 2.4f) &&
                      Near(androidReset.glassDepthScale, 1.0f) &&
                      androidReset.workloadPreset == RtWorkloadPreset::Authored,
                  "Android RT Lab route reset did not restore authored tuning");

    RtSceneTuning coherentA;
    coherentA.waterfallWidthScale = 0.25f;
    coherentA.fogDensityScale = 0.0f;
    coherentA.lights[static_cast<std::size_t>(RtLightGroup::Torch)] = {-180.0f, 0.0f};
    coherentA.workloadPreset = RtWorkloadPreset::Lean;
    RtSceneTuning coherentB;
    coherentB.waterfallWidthScale = 2.0f;
    coherentB.fogDensityScale = 2.0f;
    coherentB.lights[static_cast<std::size_t>(RtLightGroup::Torch)] = {180.0f, 2.0f};
    coherentB.workloadPreset = RtWorkloadPreset::Max;
    androidTuning.Replace(coherentA);
    std::atomic<bool> coherentPublication{true};
    std::thread tuningWriter([&]
    {
        for (int iteration = 0; iteration < 2000; ++iteration)
        {
            androidTuning.Replace((iteration & 1) == 0 ? coherentB : coherentA);
        }
    });
    for (int iteration = 0; iteration < 2000; ++iteration)
    {
        const RtSceneTuning sample = androidTuning.Snapshot();
        const bool isA = Near(sample.waterfallWidthScale, 0.25f) &&
            Near(sample.fogDensityScale, 0.0f) &&
            Near(sample.lights[0].hueDegrees, -180.0f) &&
            sample.workloadPreset == RtWorkloadPreset::Lean;
        const bool isB = Near(sample.waterfallWidthScale, 2.0f) &&
            Near(sample.fogDensityScale, 2.0f) &&
            Near(sample.lights[0].hueDegrees, 180.0f) &&
            sample.workloadPreset == RtWorkloadPreset::Max;
        if (!isA && !isB) coherentPublication.store(false, std::memory_order_release);
    }
    tuningWriter.join();
    ok &= Require(coherentPublication.load(std::memory_order_acquire),
                  "Android renderer observed a torn RT Lab tuning publication");

    ok &= Require(ShouldPersistRtLabUnlock({true, false, false, false, false}) &&
                      !ShouldPersistRtLabUnlock({false, false, false, false, false}) &&
                      !ShouldPersistRtLabUnlock({true, true, false, false, false}) &&
                      !ShouldPersistRtLabUnlock({true, false, true, false, false}) &&
                      !ShouldPersistRtLabUnlock({true, false, false, true, false}) &&
                      !ShouldPersistRtLabUnlock({true, false, false, false, true}),
                  "Android RT Lab unlock was not restricted to genuine live finale completion");

    ok &= Require(PresentableTinyRtScene::kOrdinaryBlasCount == 33u &&
                      PresentableTinyRtScene::kBlasCount == 35u &&
                      PresentableTinyRtScene::kOrdinaryTlasInstanceCount == 31u &&
                      PresentableTinyRtScene::kTlasInstanceCount == 122u &&
                      kRtInstanceMetadataCapacity == 43u &&
                      kRtStaticAssetCapacity == 26u &&
                      kRtPrimitiveMetadataCapacity == 59u && kRtMaterialCapacity == 52u &&
                      PresentableTinyRtScene::kKeeperTorchFirstTlasInstance == 23u &&
                      PresentableTinyRtScene::kKeeperTorchInstanceCount == 2u &&
                      PresentableTinyRtScene::kCollapseInstanceIndex == 21u &&
                      PresentableTinyRtScene::kPlayerTorchInstanceIndex == 22u &&
                      kPlayerWorldBodyInstanceIndex == 4u &&
                      kPlayerViewmodelInstanceIndex == 20u &&
                      PresentableTinyRtScene::kPlayerSwordScabbardMetadataIndex == 23u &&
                      PresentableTinyRtScene::kPlayerSwordScabbardInstanceIndex == 25u &&
                      PresentableTinyRtScene::kWaterDropletMetadataIndex == 24u &&
                      PresentableTinyRtScene::kWaterDropletInstanceIndex == 26u &&
                      PresentableTinyRtScene::kKeeperMetadataIndex == 25u &&
                      PresentableTinyRtScene::kKeeperInstanceIndex == 27u &&
                      PresentableTinyRtScene::kAttackWarningMetadataIndex == 28u &&
                      PresentableTinyRtScene::kAttackWarningInstanceIndex == 28u &&
                      PresentableTinyRtScene::kHealingFlaskMetadataIndex == 29u &&
                      PresentableTinyRtScene::kHealingFlaskInstanceIndex == 29u &&
                      PresentableTinyRtScene::kHealingFlaskUpgradeInstanceIndex == 30u &&
                      PresentableTinyRtScene::kRoadStoneMetadataIndex == 30u &&
                      PresentableTinyRtScene::kTavernDoorMetadataIndex == 36u,
                  "the chapter props retain independent metadata and preserve the ordinary prefix");
    ok &= Require(PresentableTinyRtScene::kOrdinaryTlasInstanceCount + 64u == 95u &&
                      PresentableTinyRtScene::kOrdinaryTlasInstanceCount + 76u == 107u &&
                      PresentableTinyRtScene::kOrdinaryTlasInstanceCount + 80u == 111u,
                  "forest placement definitions follow the thirty-one-role physical prefix and fit both bounded populations");
    const DynamicBlasToTlasDependency noDynamicBlasDependency =
        BuildDynamicBlasToTlasDependency({});
    const DynamicBlasToTlasDependency playerOnlyDependency =
        BuildDynamicBlasToTlasDependency({true, false, false, false});
    const DynamicBlasToTlasDependency skeletonOnlyDependency =
        BuildDynamicBlasToTlasDependency({false, true, false, false});
    const DynamicBlasToTlasDependency lichOnlyDependency =
        BuildDynamicBlasToTlasDependency({false, false, false, true});
    ok &= Require(!noDynamicBlasDependency.required &&
                      playerOnlyDependency.required &&
                      skeletonOnlyDependency.required && lichOnlyDependency.required &&
                      playerOnlyDependency.sourceStageMask ==
                          VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR &&
                      playerOnlyDependency.destinationStageMask ==
                          VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR &&
                      playerOnlyDependency.sourceAccessMask ==
                          VK_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT_KHR &&
                      playerOnlyDependency.destinationAccessMask ==
                          VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR,
                  "a player-only BLAS update must record the precise AS-write-to-AS-read dependency before TLAS without overbarriering idle frames");
    const RtSceneTuning authoredTuning;
    ok &= Require(Near(authoredTuning.waterfallWidthScale, 1.0f) &&
                      !authoredTuning.finaleRoofOpenOverride.has_value() &&
                      !authoredTuning.finaleDawnRevealOverride.has_value() &&
                      Near(authoredTuning.fogDensityScale, 1.0f) &&
                      authoredTuning.workloadPreset == RtWorkloadPreset::Authored,
                  "authored RT tuning defaults changed the released scene baseline");
    for (const RtLightTuning& light : authoredTuning.lights)
    {
        ok &= Require(Near(light.hueDegrees, 0.0f) && Near(light.intensityScale, 1.0f),
                      "authored RT light tuning defaults changed the released scene baseline");
    }

    RtSceneTuning unclampedLow = authoredTuning;
    unclampedLow.waterfallWidthScale = 0.0f;
    unclampedLow.finaleRoofOpenOverride = -1.0f;
    unclampedLow.finaleDawnRevealOverride = -1.0f;
    unclampedLow.fogDensityScale = -1.0f;
    unclampedLow.glassTransmission = -1.0f;
    unclampedLow.glassIor = -1.0f;
    unclampedLow.glassRoughness = -1.0f;
    for (RtLightTuning& light : unclampedLow.lights)
    {
        light.hueDegrees = -999.0f;
        light.intensityScale = -1.0f;
    }
    const RtSceneTuning clampedLow = ClampRtSceneTuning(unclampedLow);
    ok &= Require(Near(clampedLow.waterfallWidthScale, 0.25f) &&
                      Near(*clampedLow.finaleRoofOpenOverride, 0.0f) &&
                      Near(*clampedLow.finaleDawnRevealOverride, 0.0f) &&
                      Near(clampedLow.fogDensityScale, 0.0f) &&
                      Near(clampedLow.glassTransmission, 0.0f) &&
                      Near(clampedLow.glassIor, 1.0f) &&
                      Near(clampedLow.glassRoughness, 0.0f),
                  "RT tuning lower bounds did not preserve the approved minimums");
    for (const RtLightTuning& light : clampedLow.lights)
    {
        ok &= Require(Near(light.hueDegrees, -180.0f) && Near(light.intensityScale, 0.0f),
                      "RT light tuning lower bounds did not preserve the approved minimums");
    }

    RtSceneTuning unclampedHigh = authoredTuning;
    unclampedHigh.waterfallWidthScale = 3.0f;
    unclampedHigh.finaleRoofOpenOverride = 2.0f;
    unclampedHigh.finaleDawnRevealOverride = 2.0f;
    unclampedHigh.fogDensityScale = 3.0f;
    unclampedHigh.glassTransmission = 3.0f;
    unclampedHigh.glassIor = 3.0f;
    unclampedHigh.glassRoughness = 3.0f;
    for (RtLightTuning& light : unclampedHigh.lights)
    {
        light.hueDegrees = 999.0f;
        light.intensityScale = 3.0f;
    }
    const RtSceneTuning clampedHigh = ClampRtSceneTuning(unclampedHigh);
    ok &= Require(Near(clampedHigh.waterfallWidthScale, 2.0f) &&
                      Near(*clampedHigh.finaleRoofOpenOverride, 1.0f) &&
                      Near(*clampedHigh.finaleDawnRevealOverride, 1.0f) &&
                      Near(clampedHigh.fogDensityScale, 2.0f) &&
                      Near(clampedHigh.glassTransmission, 1.0f) &&
                      Near(clampedHigh.glassIor, 2.5f) &&
                      Near(clampedHigh.glassRoughness, 1.0f),
                  "RT tuning upper bounds did not preserve the approved maximums");
    for (const RtLightTuning& light : clampedHigh.lights)
    {
        ok &= Require(Near(light.hueDegrees, 180.0f) && Near(light.intensityScale, 2.0f),
                      "RT light tuning upper bounds did not preserve the approved maximums");
    }

    const WaterfallCurtainScale narrowCurtain = ResolveWaterfallCurtainScale(clampedLow);
    const WaterfallCurtainScale wideCurtain = ResolveWaterfallCurtainScale(clampedHigh);
    ok &= Require(Near(narrowCurtain.depth, 1.0f) &&
                      Near(narrowCurtain.vertical, 1.0f) &&
                      Near(narrowCurtain.crossLane, 0.25f) &&
                      Near(wideCurtain.depth, 1.0f) &&
                      Near(wideCurtain.vertical, 1.0f) &&
                      Near(wideCurtain.crossLane, 2.0f),
                  "waterfall width tuning must change the visible cross-lane span without changing depth");

    RtSceneTuning independentLights = authoredTuning;
    independentLights.lights[static_cast<std::size_t>(RtLightGroup::Torch)] = {45.0f, 0.75f};
    independentLights.lights[static_cast<std::size_t>(RtLightGroup::Staff)] = {-90.0f, 1.50f};
    const RtSceneTuning resolvedLights = ClampRtSceneTuning(independentLights);
    ok &= Require(Near(resolvedLights.lights[static_cast<std::size_t>(RtLightGroup::Torch)].hueDegrees, 45.0f) &&
                      Near(resolvedLights.lights[static_cast<std::size_t>(RtLightGroup::Torch)].intensityScale, 0.75f) &&
                      Near(resolvedLights.lights[static_cast<std::size_t>(RtLightGroup::Skylight)].hueDegrees, 0.0f) &&
                      Near(resolvedLights.lights[static_cast<std::size_t>(RtLightGroup::Skylight)].intensityScale, 1.0f) &&
                      Near(resolvedLights.lights[static_cast<std::size_t>(RtLightGroup::Passage)].hueDegrees, 0.0f) &&
                      Near(resolvedLights.lights[static_cast<std::size_t>(RtLightGroup::Passage)].intensityScale, 1.0f) &&
                      Near(resolvedLights.lights[static_cast<std::size_t>(RtLightGroup::Staff)].hueDegrees, -90.0f) &&
                      Near(resolvedLights.lights[static_cast<std::size_t>(RtLightGroup::Staff)].intensityScale, 1.50f),
                  "RT light groups did not remain independently tunable");

    EnemyRosterSnapshot roster;
    roster.selectedEnemy = EnemyKind::Skeleton;
    roster.renderedEnemyCapacity = 1u;
    roster.renderedEnemyCount = 1u;
    roster.renderedEnemies[0] = EnemyKind::Skeleton;
    LichSnapshot lich;
    std::array<simulation::SkeletonEnemySnapshot, simulation::kSkeletonEnemyCapacity> skeletons{};
    skeletons[0].id = simulation::EntityId::SkeletonA;
    skeletons[0].x = -0.75f;
    skeletons[0].z = -4.65f;
    skeletons[0].animation = EnemyAnimation::Walking;
    skeletons[0].animationTime = 2.0f;
    skeletons[0].action = EnemyCombatAction::Locomotion;
    skeletons[1] = skeletons[0];
    skeletons[1].id = simulation::EntityId::SkeletonB;
    skeletons[1].x = 0.75f;

    simulation::SimulationSnapshot simulationSnapshot;
    simulationSnapshot.skeletonEnemies = skeletons;
    simulationSnapshot.skeletonEnemyCount = skeletons.size();
    simulationSnapshot.lich.finaleSkylightOpenProgress = 0.35f;
    simulationSnapshot.lich.finaleDawnRevealProgress = 0.65f;
    simulationSnapshot.interaction.heldLightKind =
        interactions::HeldLightKind::RewardLantern;
    simulationSnapshot.chestReward.phase =
        interactions::ChestRewardPhase::LanternClaimed;
    simulationSnapshot.lanternPendulum.forwardAngleRadians = 0.37f;
    simulationSnapshot.rewardLanternWorldFromHinge[12] = -12.5f;
    simulationSnapshot.waterContact.stepCount = 19u;
    simulationSnapshot.waterContact.droplets[3].active = true;
    simulationSnapshot.waterContact.droplets[3].position = {-2.1f, 0.4f, -15.0f};
    simulationSnapshot.waterContact.ripples[1].active = true;
    simulationSnapshot.waterContact.ripples[1].strength = 0.72f;
    const RtSceneFrameInputs adaptedFrame = BuildRtSceneFrameInputs(simulationSnapshot, 0.75f);
    ok &= Require(std::none_of(adaptedFrame.skeletonPoseBlends.begin(), adaptedFrame.skeletonPoseBlends.end(),
                              [](const auto& blend) { return blend.has_value(); }),
                  "ordinary shared adapter must not enable skeleton clip blending");
    {
        using RevivalPhase = simulation::SkeletonRevivalPhase;
        constexpr float deadDuration = 2.9666666984558105f;
        constexpr float standDuration = 1.5f;
        constexpr auto standClip = static_cast<horde::scene::SkinnedClip>(4u);
        auto source = simulationSnapshot;
        source.enemyRoster.selectedEnemy = EnemyKind::Lich;
        source.enemyRoster.renderedEnemyCount = source.enemyRoster.renderedEnemyCapacity = 1u;
        source.enemyRoster.renderedEnemies[0] = EnemyKind::Lich;
        source.skeletonRevivalDeadDurationSeconds = deadDuration;
        source.skeletonRevivalStandDurationSeconds = standDuration;
        source.skeletonRevival.phase = RevivalPhase::Signal;
        for (auto& actor : source.skeletonEnemies) {
            actor.health = 0; actor.dead = true;
            actor.animation = EnemyAnimation::Dead; actor.action = EnemyCombatAction::Dead;
            actor.animationTime = 7.f; actor.idlePhaseSeconds = .73f;
            actor.forceCurrentCombatPose = true;
        }
        const auto noBlend = [](const RtSceneFrameInputs& frame) {
            return std::none_of(frame.skeletonPoseBlends.begin(), frame.skeletonPoseBlends.end(),
                                [](const auto& request) { return request.has_value(); });
        };
        const auto adapt = [&] {
            std::array<std::byte, sizeof(source)> retained{};
            std::memcpy(retained.data(), &source, sizeof(source));
            const auto frame = BuildRtSceneFrameInputs(source, .75f);
            ok &= Require(std::memcmp(retained.data(), &source, sizeof(source)) == 0,
                          "revival presentation must not mutate the authoritative snapshot");
            ok &= Require(frame.skeletonEnemyCount == source.skeletonEnemyCount &&
                          frame.roster.selectedEnemy == source.enemyRoster.selectedEnemy &&
                          frame.roster.renderedEnemyCount == source.enemyRoster.renderedEnemyCount &&
                          frame.roster.renderedEnemyCapacity == source.enemyRoster.renderedEnemyCapacity &&
                          frame.roster.renderedEnemies == source.enemyRoster.renderedEnemies &&
                          frame.cameraX == source.playerX && frame.cameraZ == source.playerZ &&
                          frame.cameraYaw == source.playerYawRadians && frame.cameraPitch == source.playerPitchRadians &&
                          frame.playerAnimation == source.playerAnimation,
                          "revival presentation must preserve actor count, roster and player ownership");
            for (std::size_t i = 0; i < source.skeletonEnemies.size(); ++i) {
                const auto& a = source.skeletonEnemies[i]; const auto& b = frame.skeletonEnemies[i];
                ok &= Require(a.id == b.id && a.x == b.x && a.z == b.z && a.worldY == b.worldY &&
                              a.facingRadians == b.facingRadians && a.health == b.health && a.dead == b.dead,
                              "revival render copy must retain stable IDs, roots, facing and dead/health authority");
            }
            for (std::size_t i = 0; i < source.heldItems.size(); ++i) {
                const auto& a = source.heldItems[i]; const auto& b = frame.heldItems[i];
                ok &= Require(a.id == b.id && a.hand == b.hand && a.parentMode == b.parentMode &&
                              a.worldFromItem == b.worldFromItem && a.worldFromDetach == b.worldFromDetach &&
                              a.visualStowBlend == b.visualStowBlend && a.visualGripBlend == b.visualGripBlend &&
                              a.detachTick == b.detachTick && a.detached == b.detached,
                              "revival presentation must not change retained player gear");
            }
            return frame;
        };
        const auto disabled = adapt();
        ok &= Require(noBlend(disabled) &&
                      std::memcmp(disabled.skeletonEnemies.data(), source.skeletonEnemies.data(),
                                  sizeof(source.skeletonEnemies)) == 0,
                      "disabled revival must retain the exact original actor render inputs");
        source.skeletonRevival.enabled = true;
        source.skeletonRevival.phase = RevivalPhase::Practice;
        const auto notAdmittedPractice = adapt();
        ok &= Require(noBlend(notAdmittedPractice) &&
                      std::memcmp(notAdmittedPractice.skeletonEnemies.data(), source.skeletonEnemies.data(),
                                  sizeof(source.skeletonEnemies)) == 0,
                      "not-ready practice must remain the ordinary presentation");
        source.skeletonRevival.phase = RevivalPhase::Signal;
        const auto notReady = adapt();
        CharacterRenderSlot admissionGate;
        std::string admissionError;
        ok &= Require(notReady.skeletonPoseBlends[0] &&
                      !std::isfinite(notReady.skeletonPoseBlends[0]->timeSeconds) &&
                      !admissionGate.CacheFramePlan(notReady.skeletonEnemies, notReady.skeletonEnemyCount,
                          notReady.roster, notReady.lich, admissionError, notReady.skeletonPoseBlends) &&
                      admissionError.find("finite") != std::string::npos,
                      "active not-ready revival must reject before upload rather than drop to an ordinary corpse");
        source.skeletonRevivalPresentationReady = true;
        const auto signal = adapt();
        ok &= Require(noBlend(signal) && signal.skeletonEnemies[0].animationTime == deadDuration &&
                      signal.skeletonEnemies[1].animationTime == deadDuration &&
                      !signal.skeletonEnemies[0].forceCurrentCombatPose,
                      "signal must hold the exact settled Dead endpoint without a force-refresh pulse");
        source.skeletonRevival.phase = RevivalPhase::Rising;
        source.skeletonRevival.phaseSeconds = 0.f;
        const auto risingStart = adapt();
        ok &= Require(noBlend(risingStart) && risingStart.skeletonEnemies[0].animationTime == deadDuration,
                      "reverse Dead must begin at its exact authored endpoint");
        auto previous = risingStart;
        unsigned reverseRefreshes = 1u;
        for (unsigned tick = 1u; tick < 178u; ++tick) {
            source.skeletonRevival.phaseSeconds = float(tick) / 60.f;
            const auto current = adapt();
            const float requested = current.skeletonEnemies[0].animationTime;
            const float last = previous.skeletonEnemies[0].animationTime;
            const bool refresh = CharacterPoseNeedsRefresh(
                int(horde::scene::SkinnedClip::Dead), requested,
                int(horde::scene::SkinnedClip::Dead), last, 1.f / 30.f);
            ok &= Require(noBlend(current) && refresh == ((tick % 2u) == 0u),
                          "60 Hz reverse clock must preserve paired 30 Hz render-cache times");
            reverseRefreshes += refresh ? 1u : 0u;
            previous = current;
        }
        ok &= Require(reverseRefreshes == 89u, "reverse Dead unexpectedly doubled pose work to 60 Hz");
        source.skeletonRevival.phaseSeconds = deadDuration;
        const auto standStart = adapt();
        ok &= Require(standStart.skeletonPoseBlends[0] &&
                      standStart.skeletonPoseBlends[0]->clip == standClip &&
                      standStart.skeletonPoseBlends[0]->timeSeconds == 0.f &&
                      standStart.skeletonPoseBlends[0]->weight == 1.f &&
                      standStart.skeletonEnemies[0].animationTime == 0.f,
                      "Dead0 must join the existing explicit stand binding at its exact start");
        previous = standStart;
        unsigned standRefreshes = 1u;
        for (unsigned tick = 1u; tick <= 90u; ++tick) {
            source.skeletonRevival.phaseSeconds = deadDuration + float(tick) / 60.f;
            const auto current = adapt();
            const auto& requested = current.skeletonPoseBlends[0];
            const auto& last = previous.skeletonPoseBlends[0];
            const bool refresh = requested && last && CharacterPoseNeedsRefresh(
                int(horde::scene::SkinnedClip::Dead), 0.f,
                int(horde::scene::SkinnedClip::Dead), 0.f, 1.f / 30.f, false, &*requested, &*last);
            ok &= Require(requested && current.skeletonPoseBlends[1] &&
                          requested->timeSeconds == current.skeletonPoseBlends[1]->timeSeconds &&
                          refresh == ((tick % 2u) == 0u),
                          "60 Hz stand clock must retain shared paired 30 Hz blend identities");
            standRefreshes += refresh ? 1u : 0u;
            previous = current;
        }
        ok &= Require(standRefreshes == 46u && previous.skeletonPoseBlends[0] &&
                      previous.skeletonPoseBlends[0]->timeSeconds == standDuration,
                      "stand rendering must retain its exact endpoint without 60 Hz refresh identities");
        const auto frozen = adapt();
        ok &= Require(frozen.skeletonPoseBlends[0] && previous.skeletonPoseBlends[0] &&
                      frozen.skeletonPoseBlends[0]->timeSeconds == previous.skeletonPoseBlends[0]->timeSeconds,
                      "a frozen source phase must preserve the same render request");
        source.skeletonRevival.phase = RevivalPhase::Rearming;
        source.skeletonRevival.phaseSeconds = .25f;
        const auto rearming = adapt();
        const auto rearmPlan = EvaluateCharacterFramePlan(rearming.skeletonEnemies,
            rearming.skeletonEnemyCount, rearming.roster, rearming.lich, deadDuration,
            rearming.skeletonPoseBlends);
        ok &= Require(noBlend(rearming) && rearmPlan.skeletonCount == 2u && rearmPlan.lichVisible &&
                      rearmPlan.skeletons[0].clip == horde::scene::SkinnedClip::Idle &&
                      rearmPlan.skeletons[1].clip == horde::scene::SkinnedClip::Idle &&
                      rearmPlan.skeletons[0].time == 0.f && rearmPlan.skeletons[1].time == 0.f,
                      "rearming must show both dead actors at Idle0 without B's inherited phase seed, even with Keeper selected");
        for (const float bad : {0.f, -1.f, std::numeric_limits<float>::quiet_NaN(),
                                std::numeric_limits<float>::infinity()}) {
            source.skeletonRevivalStandDurationSeconds = bad;
            const auto malformed = adapt();
            ok &= Require(!admissionGate.CacheFramePlan(malformed.skeletonEnemies, malformed.skeletonEnemyCount,
                              malformed.roster, malformed.lich, admissionError, malformed.skeletonPoseBlends),
                          "malformed admitted timing must reuse finite-blend rejection, not silently render a fallback");
        }
        source.skeletonRevivalStandDurationSeconds = standDuration;
        for (const float bad : {0.f, -1.f, std::numeric_limits<float>::quiet_NaN(),
                                std::numeric_limits<float>::infinity()}) {
            source.skeletonRevivalDeadDurationSeconds = bad;
            const auto malformed = adapt();
            ok &= Require(!admissionGate.CacheFramePlan(malformed.skeletonEnemies, malformed.skeletonEnemyCount,
                              malformed.roster, malformed.lich, admissionError, malformed.skeletonPoseBlends),
                          "malformed Dead duration must reject before any skin/upload");
        }
        source.skeletonRevivalDeadDurationSeconds = deadDuration;
        for (const float bad : {-1.f, std::numeric_limits<float>::quiet_NaN(),
                                std::numeric_limits<float>::infinity()}) {
            source.skeletonRevival.phaseSeconds = bad;
            const auto malformed = adapt();
            ok &= Require(!admissionGate.CacheFramePlan(malformed.skeletonEnemies, malformed.skeletonEnemyCount,
                              malformed.roster, malformed.lich, admissionError, malformed.skeletonPoseBlends),
                          "malformed active phase clock must reject rather than silently clamp");
        }
        source.skeletonRevival.phaseSeconds = 0.f;
        source.skeletonRevival.phase = RevivalPhase::Live;
        const auto live = adapt();
        ok &= Require(noBlend(live) &&
                      std::memcmp(live.skeletonEnemies.data(), source.skeletonEnemies.data(),
                                  sizeof(source.skeletonEnemies)) == 0,
                      "live/default rendering must return to the exact authoritative actor inputs");
    }
    auto rescueExteriorSnapshot = simulationSnapshot;
    rescueExteriorSnapshot.developmentRescueJourney = true;
    rescueExteriorSnapshot.rescue.exteriorSide = true;
    rescueExteriorSnapshot.enemyRoster.selectedEnemy = EnemyKind::Skeleton;
    const RtSceneFrameInputs rescueExteriorFrame =
        BuildRtSceneFrameInputs(rescueExteriorSnapshot, 0.75f);
    ok &= Require(rescueExteriorFrame.skeletonEnemyCount == 2u &&
                  rescueExteriorFrame.skeletonEnemies[0].id == rescueExteriorSnapshot.skeletonEnemies[0].id &&
                  rescueExteriorFrame.skeletonEnemies[0].x == rescueExteriorSnapshot.skeletonEnemies[0].x &&
                  rescueExteriorFrame.skeletonEnemies[1].id == rescueExteriorSnapshot.skeletonEnemies[1].id &&
                  rescueExteriorFrame.skeletonEnemies[1].x == rescueExteriorSnapshot.skeletonEnemies[1].x &&
                  rescueExteriorFrame.roster.selectedEnemy == EnemyKind::Lich,
                  "rescue exterior Keeper selection replaced or dropped the original waterfall skeleton snapshots");
    ok &= Require(Near(adaptedFrame.tuning.fogDensityScale, 1.f) &&
                  Near(rescueExteriorFrame.tuning.fogDensityScale, .004f),
                  "chapter woodland retains distant detail while historical non-chapter tuning remains unchanged");
    auto chapterInterior = rescueExteriorSnapshot;
    chapterInterior.rescue.exteriorSide = false;
    const auto chapterInteriorFrame = BuildRtSceneFrameInputs(chapterInterior, .75f);
    const auto skylight = static_cast<std::size_t>(RtLightGroup::Skylight);
    ok &= Require(Near(chapterInteriorFrame.tuning.lights[skylight].intensityScale, 1.f) &&
                  Near(rescueExteriorFrame.tuning.lights[skylight].intensityScale, 1.45f),
                  "the chapter moon gains strength above the shaft");
    {
        using namespace horde::gameplay::dialogue;
        auto staffed = rescueExteriorSnapshot;
        staffed.tavernKeeper = TavernKeeperPose{TavernKeeperStage::Walking, {85.65f,-8.70955f,111.f},
            .6f, .018f, .8f};
        const auto moving = BuildRtSceneFrameInputs(staffed, .75f).chapterResidents.front();
        staffed.tavernKeeper->travelled = 0.f;
        const auto stopped = BuildRtSceneFrameInputs(staffed, .75f).chapterResidents.front();
        staffed.chapterDialogue.line = Line::TavernHordeArmy;
        staffed.chapterDialogue.elapsed = .62f;
        const auto walkingReply = BuildRtSceneFrameInputs(staffed, .75f).chapterResidents.front();
        staffed.tavernKeeper->stage = TavernKeeperStage::AtHearth;
        const auto speaking = BuildRtSceneFrameInputs(staffed, .75f).chapterResidents.front();
        staffed.chapterDialogue.paused = true;
        const auto paused = BuildRtSceneFrameInputs(staffed, 1.75f).chapterResidents.front();
        staffed.chapterDialogue.line = Line::TavernWelcome;
        const auto welcome = BuildRtSceneFrameInputs(staffed, .75f).chapterResidents.front();
        staffed.chapterDialogue.line = Line::None;
        const auto quiet = BuildRtSceneFrameInputs(staffed, .75f).chapterResidents.front();
        staffed.tavernKeeper.reset();
        const auto vacant = BuildRtSceneFrameInputs(staffed, .75f).chapterResidents.front();
        ok &= Require(moving.stableId == kTavernKeeperActorId && moving.foot == std::array{85.65f,-8.70955f,111.f} &&
                Near(moving.yaw, 3.14159265359f-.6f) && moving.clip == horde::scene::SkinnedClip::Walking &&
                Near(moving.time, .8f) && stopped.stableId == moving.stableId &&
                stopped.clip == horde::scene::SkinnedClip::Idle && stopped.time == 0.f && !vacant.stableId,
            "keeper presentation uses the immutable foot, facing and admitted walk clock");
        ok &= Require(walkingReply.tavernKeeperReplySeconds == 0.f && speaking.foot == stopped.foot &&
                speaking.yaw == stopped.yaw && Near(speaking.tavernKeeperReplySeconds, .62f) &&
                speaking.tavernKeeperReplySeconds == paused.tavernKeeperReplySeconds &&
                welcome.tavernKeeperReplySeconds == 0.f && quiet.tavernKeeperReplySeconds == 0.f,
            "the keeper acknowledgment uses only the spoken hearth reply clock, retains foot contact, and holds on pause");
        const HeadNeckAttentionPose visitor{.31f,-.08f};
        const auto start = horde::scene::SampleTavernKeeperReply(0.f, visitor);
        const auto beat = horde::scene::SampleTavernKeeperReply(.72f, visitor);
        const auto settled = horde::scene::SampleTavernKeeperReply(horde::scene::kTavernKeeperReplyMotionEnd, visitor);
        ok &= Require(start.attention == visitor && settled.attention == visitor &&
                beat.attention.yaw == visitor.yaw && beat.attention.pitch > .12f &&
                beat.rotations[2].nodeName == "RightForeArm" && beat.rotations[2].rotation[3] < .7071f &&
                std::ranges::all_of(settled.rotations, [](const auto& joint) {
                    return joint.rotation == std::array{0.f,0.f,0.f,1.f};
                }), "the authored phrase lifts the forearm, owns the nod, and settles back to the existing attention");
    }
    ok &= Require(Near(chapterInteriorFrame.tuning.fogDensityScale, 0.f) &&
                  chapterInteriorFrame.lich.roomMistDensityScale == chapterInterior.lich.roomMistDensityScale,
                  "chapter tomb removes global distance fog without changing authoritative Keeper mist clearing");
    RtSceneTuning fogOverride;fogOverride.fogDensityScale=2.f;
    ok &= Require(Near(BuildRtSceneFrameInputs(rescueExteriorSnapshot,.75f,fogOverride).tuning.fogDensityScale,.008f),
                  "woodland environment preserves the explicit RT Lab density multiplier");
    auto ropeFog=simulationSnapshot;ropeFog.developmentRescueJourney=true;
    ropeFog.rescue.phase=traversal::Phase::Ascent;
    ropeFog.playerSupportWorldY=-.95f;
    ok &= Require(Near(BuildRtSceneFrameInputs(ropeFog,.75f).tuning.fogDensityScale,0.f),
                  "lower rope approach remains at the indoor atmosphere");
    ropeFog.playerSupportWorldY=.70f;
    const float ascendingFog=BuildRtSceneFrameInputs(ropeFog,.75f).tuning.fogDensityScale;
    ropeFog.rescue.phase=traversal::Phase::Descent;ropeFog.rescue.exteriorSide=true;
    const float descendingFog=BuildRtSceneFrameInputs(ropeFog,.75f).tuning.fogDensityScale;
    ok &= Require(ascendingFog>0.f && ascendingFog<.004f && Near(ascendingFog,descendingFog),
                  "both rope directions blend atmosphere from the same physical eye position");
    ropeFog.playerSupportWorldY=2.05f;
    ok &= Require(Near(BuildRtSceneFrameInputs(ropeFog,.75f).tuning.fogDensityScale,.004f),
                  "upper rope handoff has reached the woodland atmosphere before release");
    ropeFog.playerSupportWorldY=-.95f;ropeFog.rescue.phase=traversal::Phase::LowerSafe;
    ropeFog.rescue.exteriorSide=false;
    ok &= Require(Near(BuildRtSceneFrameInputs(ropeFog,.75f).tuning.fogDensityScale,0.f) &&
                  ropeFog.tickIndex==simulationSnapshot.tickIndex,
                  "return/reconstruction restore indoor atmosphere without renderer state or simulation mutation");
    ok &= Require(adaptedFrame.waterContact.stepCount == simulationSnapshot.waterContact.stepCount &&
                  adaptedFrame.waterContact.droplets[3].active &&
                  adaptedFrame.waterContact.droplets[3].position[0] == -2.1f &&
                  adaptedFrame.waterContact.droplets[3].position[1] == 0.4f &&
                  adaptedFrame.waterContact.droplets[3].position[2] == -15.0f &&
                  adaptedFrame.waterContact.ripples[1].active &&
                  adaptedFrame.waterContact.ripples[1].strength == 0.72f,
                  "frame adapter preserves authoritative water contact snapshot");
    ok &= Require(adaptedFrame.playerAnimation == simulationSnapshot.playerAnimation,
                  "simulation adapter must copy authoritative player animation without platform logic");
    ok &= Require(adaptedFrame.interaction == simulationSnapshot.interaction &&
                      adaptedFrame.chestReward == simulationSnapshot.chestReward &&
                      adaptedFrame.lanternPendulum == simulationSnapshot.lanternPendulum &&
                      adaptedFrame.rewardLanternWorldFromHinge ==
                          simulationSnapshot.rewardLanternWorldFromHinge,
                  "simulation adapter must copy reward and pendulum authority without renderer mutation");
    ok &= Require(adaptedFrame.skeletonEnemyCount == 2u &&
                  adaptedFrame.skeletonEnemies[0].id == simulation::EntityId::SkeletonA &&
                  adaptedFrame.skeletonEnemies[1].id == simulation::EntityId::SkeletonB,
                  "simulation adapter dropped the bounded skeleton entity snapshots");
    ok &= Require(adaptedFrame.waterQuality == WaterQuality::High,
                  "simulation adapter default water quality must remain High on Windows/capture callers");
    ok &= Require(BuildRtSceneFrameInputs(simulationSnapshot, 0.75f, WaterQuality::Off).waterQuality ==
                      WaterQuality::Off &&
                  BuildRtSceneFrameInputs(simulationSnapshot, 0.75f, WaterQuality::Mobile).waterQuality ==
                      WaterQuality::Mobile &&
                  BuildRtSceneFrameInputs(simulationSnapshot, 0.75f, WaterQuality::High).waterQuality ==
                      WaterQuality::High,
                  "simulation adapter did not preserve all three explicit RT water quality modes");
    RtSceneTuning finaleOverrides;
    finaleOverrides.finaleRoofOpenOverride = 0.9f;
    finaleOverrides.finaleDawnRevealOverride = 0.1f;
    const RtSceneFrameInputs overriddenFrame = BuildRtSceneFrameInputs(simulationSnapshot, 0.75f, finaleOverrides);
    ok &= Require(Near(overriddenFrame.lich.finaleSkylightOpenProgress, 0.9f) &&
                      Near(overriddenFrame.lich.finaleDawnRevealProgress, 0.1f) &&
                      Near(simulationSnapshot.lich.finaleSkylightOpenProgress, 0.35f) &&
                      Near(simulationSnapshot.lich.finaleDawnRevealProgress, 0.65f),
                  "RT finale overrides did not resolve into a renderer copy without mutating the simulation snapshot");
    const RtSceneFrameInputs authoredFinaleFrame = BuildRtSceneFrameInputs(simulationSnapshot, 0.75f, authoredTuning);
    ok &= Require(Near(authoredFinaleFrame.lich.finaleSkylightOpenProgress, 0.35f) &&
                      Near(authoredFinaleFrame.lich.finaleDawnRevealProgress, 0.65f),
                  "absent RT finale overrides did not preserve the authored simulation finale state");

    PlayerCombatSnapshot playerCombat;
    const PlayerWeaponRenderPose idleWeapon = EvaluatePlayerWeaponRenderPose(playerCombat, 0.0f, 1.05f);
    ok &= Require(Near(idleWeapon.parryBlend, 0.0f) && Near(idleWeapon.swordRadians, 0.20f) &&
                  Near(idleWeapon.rightHandLocal[0], 0.18f) &&
                  Near(idleWeapon.rightHandLocal[1], -0.44f) &&
                  Near(idleWeapon.rightHandLocal[2], 1.00f),
                  "idle weapon pose must retain the owner-reviewed safe-frame/canted composition");
    playerCombat.action = PlayerCombatAction::ParryActive;
    const PlayerWeaponRenderPose activeParry = EvaluatePlayerWeaponRenderPose(playerCombat, 0.0f, 1.05f);
    ok &= Require(Near(activeParry.parryBlend, 1.0f) && Near(activeParry.swordRadians, -0.42f) &&
                  Near(activeParry.rightHandLocal[0], 0.0f),
                  "active parry must keep the centered shared hand and upright blade clear of the torch");
    playerCombat.reaction = CombatReaction::Parried;
    playerCombat.reactionTime = 0.12f;
    const PlayerWeaponRenderPose successfulParry = EvaluatePlayerWeaponRenderPose(playerCombat, 0.0f, 1.05f);
    ok &= Require(Near(successfulParry.successJolt, 1.0f) &&
                  successfulParry.swordRadians > activeParry.swordRadians &&
                  successfulParry.rightHandLocal[0] > activeParry.rightHandLocal[0],
                  "successful parry did not add the bounded procedural weapon jolt");

    CharacterFramePlan sharedPlan = EvaluateCharacterFramePlan(skeletons, skeletons.size(), roster, lich, 2.967f);
    ok &= Require(sharedPlan.skeletonCount == 2u && sharedPlan.skeletonPoseBucketCount == 1u,
                  "matching skeleton poses did not share one bucket");
    ok &= Require(sharedPlan.skeletons[0].poseBucket == 0u && sharedPlan.skeletons[1].poseBucket == 0u,
                  "matching skeleton poses did not select bucket zero");
    skeletons[1].idlePhaseSeconds = 0.73f;
    const auto walkingWithOffset = EvaluateCharacterFramePlan(skeletons, skeletons.size(), roster, lich, 2.967f);
    ok &= Require(walkingWithOffset.skeletonPoseBucketCount == 1u &&
                  Near(walkingWithOffset.skeletons[1].time, sharedPlan.skeletons[1].time),
                  "incidental idle phase must not alter walking or foot-contact samples");
    skeletons[0].animation = skeletons[1].animation = EnemyAnimation::Idle;
    const auto independentIdle = EvaluateCharacterFramePlan(skeletons, skeletons.size(), roster, lich, 2.967f);
    ok &= Require(independentIdle.skeletonPoseBucketCount == 2u &&
                  Near(independentIdle.skeletons[1].time - independentIdle.skeletons[0].time, 0.73f),
                  "distinct idle phases use the admitted bounded second pose bucket");
    skeletons[0].action = skeletons[1].action = EnemyCombatAction::AttackWindup;
    const auto attackWithOffset = EvaluateCharacterFramePlan(skeletons, skeletons.size(), roster, lich, 2.967f);
    ok &= Require(attackWithOffset.skeletonPoseBucketCount == 1u &&
                  Near(attackWithOffset.skeletons[0].time, attackWithOffset.skeletons[1].time),
                  "idle phase offsets cannot spend an authoritative attack wind-up");
    skeletons[0].action = skeletons[1].action = EnemyCombatAction::Locomotion;
    skeletons[0].animation = skeletons[1].animation = EnemyAnimation::Walking;
    skeletons[1].idlePhaseSeconds = 0.0f;
    ok &= Require(Near(sharedPlan.skeletons[0].transform.matrix[0][3], -0.75f) &&
                  Near(sharedPlan.skeletons[1].transform.matrix[0][3], 0.75f),
                  "two-skeleton transforms were not independent");

    TorchFailureSequence sharedFloorTorch;
    sharedFloorTorch.Update(0.05f, -1.80f, -15.20f);
    for (int frame = 0; frame < 24; ++frame)
    {
        sharedFloorTorch.Update(0.05f, -1.80f, -15.20f);
    }
    ok &= Require(
        sharedFloorTorch.Snapshot().phase == TorchFailurePhase::Settled &&
            Near(sharedFloorTorch.Snapshot().droppedY, horde::gameplay::kRouteFloorWorldY) &&
            Near(sharedPlan.skeletons[0].transform.matrix[1][3],
                 horde::gameplay::kRouteFloorWorldY) &&
            Near(horde::vulkan::raytracing::kProductionRewardChestStageWorldFromBase[13],
                 horde::gameplay::kRouteFloorWorldY),
        "settled torch, active character, and production reward stage must share the route-floor authority");

    skeletons[1].action = EnemyCombatAction::AttackActive;
    skeletons[1].actionTime = 0.08f;
    const CharacterFramePlan splitPlan = EvaluateCharacterFramePlan(skeletons, skeletons.size(), roster, lich, 2.967f);
    ok &= Require(splitPlan.skeletonPoseBucketCount == 2u && splitPlan.skeletons[1].poseBucket == 1u,
                  "divergent skeleton poses did not allocate the bounded second bucket");
    ok &= Require(splitPlan.skeletons[1].clip == horde::scene::SkeletonClip::Attack &&
                  Near(splitPlan.skeletons[1].time, 1.20f),
                  "active phase did not map continuously through the authored Attack clip");
    skeletons[1].action = EnemyCombatAction::Staggered;
    skeletons[1].actionTime = 0.0f;
    const CharacterFramePlan staggerStartPlan = EvaluateCharacterFramePlan(skeletons, skeletons.size(), roster, lich, 2.967f);
    skeletons[1].actionTime = 0.14f;
    const CharacterFramePlan staggerImpactPlan = EvaluateCharacterFramePlan(skeletons, skeletons.size(), roster, lich, 2.967f);
    skeletons[1].actionTime = 0.80f;
    const CharacterFramePlan staggerRecoveryPlan = EvaluateCharacterFramePlan(skeletons, skeletons.size(), roster, lich, 2.967f);
    ok &= Require(Near(staggerStartPlan.skeletons[1].time, 1.20f) &&
                  Near(staggerImpactPlan.skeletons[1].time, 1.48f) &&
                  Near(staggerRecoveryPlan.skeletons[1].time, 2.80f),
                  "stagger did not traverse the bounded authored Attack recovery from contact to rest");
    ok &= Require(!Near(staggerImpactPlan.skeletons[1].transform.matrix[1][1], 1.0f) &&
                  !Near(staggerImpactPlan.skeletons[1].transform.matrix[1][3],
                        horde::gameplay::kRouteFloorWorldY) &&
                  Near(staggerRecoveryPlan.skeletons[1].transform.matrix[1][1], 1.0f) &&
                  Near(staggerRecoveryPlan.skeletons[1].transform.matrix[1][3],
                       horde::gameplay::kRouteFloorWorldY),
                  "stagger did not produce a bounded recoil and settle over its 800 ms action");
    skeletons[0] = skeletons[1];
    skeletons[0].id = simulation::EntityId::SkeletonA;
    skeletons[0].x = -0.75f;
    skeletons[1].x = 0.75f;
    const CharacterFramePlan sharedStaggerPlan =
        EvaluateCharacterFramePlan(skeletons, skeletons.size(), roster, lich, 2.967f);
    ok &= Require(sharedStaggerPlan.skeletonPoseBucketCount == 1u &&
                  sharedStaggerPlan.skeletons[0].poseBucket == 0u &&
                  sharedStaggerPlan.skeletons[1].poseBucket == 0u,
                  "matching stagger skeletons did not reuse the existing pose zero bucket");

    roster.selectedEnemy = EnemyKind::Lich;
    lich.phase = LichPhase::Charging;
    lich.x = -32.2f;
    lich.y = -0.77f;
    lich.z = -13.1f;
    lich.facingRadians = 0.0f;
    lich.hitRecoil = 0.0f;
    lich.animationTime = 3.25f;
    const CharacterFramePlan lichPlan = EvaluateCharacterFramePlan(skeletons, 0u, roster, lich, 2.967f);
    ok &= Require(lichPlan.lichVisible && lichPlan.lichClip == horde::scene::SkinnedClip::Idle,
                  "living lich selection or clip changed");
    ok &= Require(Near(lichPlan.lichTime, 3.25f), "lich animation time changed");
    ok &= Require(Near(lichPlan.lichTransform.matrix[0][3], -32.2f) &&
                  Near(lichPlan.lichTransform.matrix[1][3], -0.77f) &&
                  Near(lichPlan.lichTransform.matrix[2][3], -13.1f),
                  "lich transform changed");
    lich.phase = LichPhase::Dead;
    ok &= Require(EvaluateCharacterFramePlan(skeletons, 0u, roster, lich, 2.967f).lichClip == horde::scene::SkinnedClip::Dead,
                  "lich death clip mapping changed");

    auto keeperSnapshots = skeletons;
    keeperSnapshots[0].dead = true;
    keeperSnapshots[0].animation = EnemyAnimation::Dead;
    keeperSnapshots[1].action = EnemyCombatAction::AttackWindup;
    const CharacterFramePlan concurrentPlan = EvaluateCharacterFramePlan(
        keeperSnapshots, keeperSnapshots.size(), roster, lich, 2.967f);
    ok &= Require(concurrentPlan.lichVisible && concurrentPlan.skeletonCount == 2u &&
                  concurrentPlan.skeletonPoseBucketCount == 2u,
                  "Keeper selection dropped one or both retained skeleton snapshots");
    ok &= Require(concurrentPlan.skeletons[0].clip == horde::scene::SkeletonClip::Dead &&
                  concurrentPlan.skeletons[1].clip != horde::scene::SkeletonClip::Dead,
                  "Keeper overlap did not preserve the waterfall corpse pose independently from the surviving skeleton");
    EnemyRosterSnapshot backtrackRoster = roster;
    backtrackRoster.selectedEnemy = EnemyKind::Skeleton;
    const CharacterFramePlan backtrackPlan = EvaluateCharacterFramePlan(
        keeperSnapshots, keeperSnapshots.size(), backtrackRoster, lich, 2.967f);
    ok &= Require(backtrackPlan.lichVisible && backtrackPlan.skeletonCount == 2u &&
                  backtrackPlan.lichClip == horde::scene::SkinnedClip::Dead,
                  "backtracking to the waterfall hid the Keeper corpse or either skeleton snapshot");
    {
        auto chapterKeeper = lich;
        chapterKeeper.deathAnimationComplete = true;
        chapterKeeper.deathDissolveProgress = .5f;
        const auto dissolving = EvaluateCharacterFramePlan(
            keeperSnapshots, keeperSnapshots.size(), backtrackRoster, chapterKeeper, 2.967f);
        ok &= Require(dissolving.lichVisible && dissolving.lichDissolveProgress == .5f &&
                      dissolving.skeletonCount == 2u,
                      "chapter dissolve must retain the full independent skeleton roster");
        chapterKeeper.deathDissolveProgress = 1.0f;
        const auto retired = EvaluateCharacterFramePlan(
            keeperSnapshots, keeperSnapshots.size(), roster, chapterKeeper, 2.967f);
        ok &= Require(!retired.lichVisible && retired.skeletonCount == 2u &&
                      retired.skeletons[0].clip == horde::scene::SkeletonClip::Dead,
                      "completed chapter death cannot be resurrected by Keeper roster selection");
        chapterKeeper.deathAnimationComplete = false;
        ok &= Require(EvaluateCharacterFramePlan(keeperSnapshots, keeperSnapshots.size(), roster,
                      chapterKeeper, 2.967f).lichVisible,
                      "retirement cannot skip the authoritative death animation");

        std::array<horde::scene::TexturedSkinnedRtVertex, 6> original{};
        for (std::size_t i=0; i<original.size(); ++i) {
            original[i].position[0] = static_cast<float>(i%3);
            original[i].position[1] = i%3 == 1u ? 2.0f : 0.0f;
            original[i].position[2] = static_cast<float>(i/3);
            original[i].normal[2] = 1.0f; original[i].texcoord[0] = static_cast<float>(i);
        }
        auto zero = original;
        ok &= Require(horde::scene::ApplyTriangleDissolve(std::span(zero), 0.0f) &&
                      std::memcmp(zero.data(), original.data(), sizeof(original)) == 0,
                      "zero dissolve must preserve exact legacy skinned bytes");
        auto invalid = original;
        ok &= Require(!horde::scene::ApplyTriangleDissolve(std::span(invalid).first(5), .5f) &&
                      std::memcmp(invalid.data(), original.data(), sizeof(original)) == 0 &&
                      !horde::scene::ApplyTriangleDissolve(std::span(invalid), NAN),
                      "invalid dissolve input must be rejected before modifying geometry");
        float previousExtent = 100.0f;
        for (int step=0; step<=24; ++step) {
            auto sample = original;
            auto repeat = original;
            const float progress = static_cast<float>(step)/24.0f;
            ok &= Require(horde::scene::ApplyTriangleDissolve(std::span(sample), progress) &&
                          horde::scene::ApplyTriangleDissolve(std::span(repeat), progress) &&
                          std::memcmp(sample.data(), repeat.data(), sizeof(sample)) == 0,
                          "bounded dissolve must be deterministic without a render-time clock");
            float extent = 0.0f;
            for (std::size_t i=0; i<sample.size(); ++i) {
                extent += std::abs(sample[i].position[0]-1.0f);
                ok &= Require(sample[i].position[0]>=0 && sample[i].position[0]<=2 &&
                              sample[i].position[1]>=0 && sample[i].position[1]<=2 &&
                              sample[i].position[2]==original[i].position[2] &&
                              std::memcmp(sample[i].normal,original[i].normal,sizeof(sample[i].normal))==0 &&
                              std::memcmp(sample[i].texcoord,original[i].texcoord,sizeof(sample[i].texcoord))==0,
                              "dissolve must remain inside source triangles without changing normals/UVs");
            }
            ok &= Require(extent<=previousExtent,"dissolve cannot re-expand or resurrect geometry");
            previousExtent=extent;
        }
        ok &= Require(previousExtent==0,"completed triangles collapse to their own centres");
    }

    constexpr float interval = 1.0f / 30.0f;
    ok &= Require(CharacterPoseNeedsRefresh(1, 1.0f, -1, -1.0f), "first pose must refresh");
    ok &= Require(!CharacterPoseNeedsRefresh(1, 1.0f + interval * 0.5f, 1, 1.0f),
                  "pose refreshed before the 30 Hz boundary");
    ok &= Require(CharacterPoseNeedsRefresh(1, 1.0f + interval * 1.01f, 1, 1.0f),
                  "pose did not refresh at the 30 Hz boundary");
    ok &= Require(CharacterPoseNeedsRefresh(2, 1.0f, 1, 1.0f), "clip change did not refresh");
    ok &= Require(CharacterPoseNeedsRefresh(1, 0.5f, 1, 1.0f), "time rewind did not refresh");
    ok &= Require(CharacterPoseNeedsRefresh(1, 1.0f + interval * 0.25f, 1, 1.0f,
                                          interval, true),
                  "contact proof must skin the current published combat pose below the ordinary interval");
    ok &= Require(!CharacterPoseNeedsRefresh(1, 1.0f, 1, 1.0f, interval, true),
                  "repeated presentation of the same combat pose must not force another skin/refit");

    {
        CharacterRenderSlot slot;
        RtGpuResources unboundResources;
        std::string diagnostic;
        EnemyRosterSnapshot invalidRoster = roster;
        ok &= Require(!slot.PrepareFrame(skeletons, 3u, invalidRoster, lich, unboundResources, diagnostic),
                      "character slot accepted more than two skeletons");
        ok &= Require(diagnostic.find("at most two") != std::string::npos,
                      "character slot did not explain the two-skeleton limit");

        slot.SkeletonGpu(0u).accelerationStructure.address = 101u;
        slot.SkeletonGpu(1u).accelerationStructure.address = 202u;
        slot.LichGpu().accelerationStructure.address = 303u;
        const auto initialKeeper = slot.BuildActiveInstances()[2];
        ok &= Require(initialKeeper.instanceCustomIndex == 25u && initialKeeper.mask == 0u &&
                      initialKeeper.accelerationStructureReference == 303u &&
                      HasInvertibleLinearTransform(initialKeeper.transform),
                      "initial dormant Keeper owner requires its real BLAS and an invertible transform");
        CharacterRenderSlot dormantSlot;
        dormantSlot.LichGpu().accelerationStructure.address = 303u;
        EnemyRosterSnapshot dormantRoster;
        dormantRoster.selectedEnemy = EnemyKind::Skeleton;
        LichSnapshot dormantLich;
        ok &= Require(dormantSlot.CacheFramePlan({}, 0u, dormantRoster, dormantLich, diagnostic), diagnostic.c_str());
        const auto nextDormantKeeper = dormantSlot.BuildActiveInstances()[2];
        ok &= Require(!RequiresTlasInstanceRebuild(
            std::span(&initialKeeper, 1u), std::span(&nextDormantKeeper, 1u)),
            "first dormant snapshot must not invent a third-lane definition change");
        EnemyRosterSnapshot skeletonRoster = roster;
        skeletonRoster.selectedEnemy = EnemyKind::Skeleton;
        skeletons[1] = skeletons[0];
        skeletons[1].id = simulation::EntityId::SkeletonB;
        skeletons[1].x = 0.75f;
        ok &= Require(slot.CacheFramePlan(skeletons, skeletons.size(), skeletonRoster, lich, diagnostic), diagnostic.c_str());
        const auto sharedInstances = slot.BuildActiveInstances();
        ok &= Require(sharedInstances[0].mask == 0x01u && sharedInstances[1].mask == 0x01u,
                      "two active skeleton TLAS instances were not visible");
        ok &= Require(sharedInstances[0].instanceCustomIndex == 2u &&
                      sharedInstances[1].instanceCustomIndex == 2u &&
                      sharedInstances[0].accelerationStructureReference == 101u &&
                      sharedInstances[1].accelerationStructureReference == 101u,
                      "matching skeleton instances did not share pose zero BLAS and shader route");
        skeletons[1].action = EnemyCombatAction::AttackWindup;
        ok &= Require(slot.CacheFramePlan(skeletons, skeletons.size(), skeletonRoster, lich, diagnostic), diagnostic.c_str());
        const auto splitInstances = slot.BuildActiveInstances();
        ok &= Require(splitInstances[1].instanceCustomIndex == 18u &&
                      splitInstances[1].accelerationStructureReference == 202u,
                      "divergent second skeleton did not select pose one BLAS and shader route");
        invalidRoster.selectedEnemy = EnemyKind::Lich;
        ok &= Require(slot.CacheFramePlan(skeletons, skeletons.size(), invalidRoster, lich, diagnostic), diagnostic.c_str());
        const auto lichInstances = slot.BuildActiveInstances();
        ok &= Require(lichInstances[0].accelerationStructureReference == 101u &&
                      lichInstances[1].accelerationStructureReference == 202u &&
                      lichInstances[2].accelerationStructureReference == 303u &&
                      lichInstances[0].mask == 0x01u && lichInstances[1].mask == 0x01u &&
                      lichInstances[2].mask == 0x01u &&
                      lichInstances[0].instanceCustomIndex == CharacterRenderSlot::kTlasInstanceIndex &&
                      lichInstances[1].instanceCustomIndex == CharacterRenderSlot::kSecondSkeletonTlasInstanceIndex &&
                      lichInstances[2].instanceCustomIndex == 25u,
                      "Keeper selection did not preserve both skeleton BLAS owners and route the Keeper through dedicated identity25");
        ok &= Require(Near(lichInstances[0].transform.matrix[0][3], skeletons[0].x) &&
                      Near(lichInstances[1].transform.matrix[0][3], skeletons[1].x) &&
                      Near(lichInstances[2].transform.matrix[0][3], lich.x),
                      "concurrent character TLAS transforms did not follow each independent snapshot");
        skeletonRoster.selectedEnemy = EnemyKind::Skeleton;
        ok &= Require(slot.CacheFramePlan(skeletons, skeletons.size(), skeletonRoster, lich, diagnostic), diagnostic.c_str());
        const auto backtrackInstances = slot.BuildActiveInstances();
        ok &= Require(backtrackInstances[0].mask == 0x01u && backtrackInstances[1].mask == 0x01u &&
                      backtrackInstances[2].mask == 0x01u &&
                      backtrackInstances[2].instanceCustomIndex == CharacterRenderSlot::kKeeperMetadataIndex,
                      "backtracking to Skeleton selection dropped the active Keeper corpse TLAS owner");
        lich.phase = LichPhase::Dormant;
        ok &= Require(slot.CacheFramePlan(skeletons, 1u, skeletonRoster, lich, diagnostic), diagnostic.c_str());
        const auto oneSkeletonInstances = slot.BuildActiveInstances();
        ok &= Require(oneSkeletonInstances[1].mask == 0u &&
                      HasInvertibleLinearTransform(oneSkeletonInstances[1].transform),
                      "unused second skeleton slot emitted a non-invertible TLAS transform");
        ok &= Require(slot.CacheFramePlan(skeletons, 0u, skeletonRoster, lich, diagnostic), diagnostic.c_str());
        const auto noSkeletonInstances = slot.BuildActiveInstances();
        ok &= Require(noSkeletonInstances[0].mask == 0u && noSkeletonInstances[1].mask == 0u &&
                      noSkeletonInstances[0].instanceCustomIndex == 2u &&
                      noSkeletonInstances[1].instanceCustomIndex == 18u &&
                      noSkeletonInstances[2].mask == 0u && noSkeletonInstances[2].instanceCustomIndex == 25u &&
                      HasInvertibleLinearTransform(noSkeletonInstances[0].transform) &&
                      HasInvertibleLinearTransform(noSkeletonInstances[1].transform) &&
                      HasInvertibleLinearTransform(noSkeletonInstances[2].transform),
                      "empty skeleton route did not preserve masked TLAS transforms and custom indices");
    }

    const std::filesystem::path root = FindRepoRoot();
    ok &= Require(!root.empty(), "repo assets were not found");
    if (!root.empty())
    {
        const std::filesystem::path raygenDirectory = root / "shaders/raytracing";
        const std::string hitDecodeSource =
            ReadTextFile(raygenDirectory / "include/rt_hit_decode.glsl");
        const std::string fireSource =
            ReadTextFile(raygenDirectory / "include/rt_fire.glsl");
        const std::string diagnosticsSource =
            ReadTextFile(raygenDirectory / "include/rt_diagnostics.glsl");
        const std::string variantConfigSource =
            ReadTextFile(raygenDirectory / "include/rt_variant_config.glsl");
        const std::string dielectricTransportSource =
            ReadTextFile(raygenDirectory / "include/rt_dielectric_transport.glsl");
        std::string lightingSource =
            ReadTextFile(raygenDirectory / "include/rt_lighting.glsl");
        const std::string hitDecodeInclude = "#include \"rt_hit_decode.glsl\"";
        const std::size_t hitDecodeIncludeOffset = lightingSource.find(hitDecodeInclude);
        if (hitDecodeIncludeOffset != std::string::npos)
        {
            lightingSource.replace(hitDecodeIncludeOffset, hitDecodeInclude.size(), hitDecodeSource);
        }
        const std::string raygenSource =
            ReadTextFile(raygenDirectory / "minimal.rgen") +
            ReadTextFile(raygenDirectory / "include/rt_frame.glsl") +
            variantConfigSource +
            ReadTextFile(raygenDirectory / "include/rt_scene_abi.glsl") +
            diagnosticsSource +
            lightingSource +
            fireSource +
            ReadTextFile(raygenDirectory / "include/rt_dielectric_common.glsl") +
            dielectricTransportSource +
            ReadTextFile(raygenDirectory / "include/rt_atmosphere.glsl");
        const std::string sceneSource =
            ReadTextFile(root / "src/vulkan/raytracing/PresentableTinyRtScene.cpp");
        ok &= Require(sceneSource.find(
                          "instances[3].transform = heldItemInstanceTransform(renderHeldItems[1]);") != std::string::npos &&
                      sceneSource.find(
                          "instances[kPlayerSwordScabbardInstanceIndex].transform =\n"
                          "        heldTransformToInstanceTransform(worldFromBodyStow);") != std::string::npos &&
                      sceneSource.find(
                          "instances[kPlayerSwordScabbardInstanceIndex].mask =\n"
                          "        !usesSkinnedPlayer || productionVisibility.swordMask == 0u ? 0u : kPlayerScabbardMask;") != std::string::npos,
                      "the single held sword TLAS transform and its animated Hips sheath must share the final render pose, with the sheath contributing standard shadow/reflection masks only when sword visibility is enabled");
        const std::string simulationSource =
            ReadTextFile(root / "src/gameplay/simulation/GameSimulation.cpp");
        const std::string pendulumSource =
            ReadTextFile(root / "src/gameplay/items/LanternPendulum.cpp");
        const std::string windowsSource =
            ReadTextFile(root / "src/platform/windows/DiagnosticWindow.cpp");
        const std::string androidSource = ReadTextFile(
            root / "android/app/src/main/java/com/samfa12/hordelanternrt/MainActivity.java");
        const std::string androidGraphicsPreferencesSource = ReadTextFile(
            root / "android/app/src/main/java/com/samfa12/hordelanternrt/GraphicsPreferences.java");
        const std::string androidBridgeSource =
            ReadTextFile(root / "android/app/src/main/cpp/android_probe_bridge.cpp");
        const std::string androidJavaBridgeSource = ReadTextFile(
            root / "android/app/src/main/java/com/samfa12/hordelanternrt/ProbeBridge.java");
        const std::string androidLayoutSource = ReadTextFile(
            root / "android/app/src/main/res/layout/activity_main.xml");
        const std::string androidLayoutTestSource = ReadTextFile(
            root / "android/app/src/test/java/com/samfa12/hordelanternrt/ContextualControlsLayoutTest.java");
        const std::string androidValidationSource =
            ReadTextFile(root / "tools/run-android-showcase-validation.ps1");
        ok &= Require(sceneSource.find(
                          "geometry.flags = transmissive\n"
                          "            ? VK_GEOMETRY_NO_DUPLICATE_ANY_HIT_INVOCATION_BIT_KHR\n"
                          "            : VK_GEOMETRY_OPAQUE_BIT_KHR;") != std::string::npos,
                      "transmissive BLAS geometry must suppress duplicate candidates without making glass opaque");
        ok &= Require(hitDecodeSource.find("#if HORDE_GENERIC_TRANSMISSION_VARIANT\n") != std::string::npos &&
                      hitDecodeSource.find("if ((h.materialFlags & kRtMaterialFlagTransmission) != 0u)") != std::string::npos &&
                      hitDecodeSource.find("precise vec3 localPosition = v0.position.xyz +") != std::string::npos &&
                      hitDecodeSource.find("precise vec3 surfacePosition = objectToWorld * localPosition +") != std::string::npos &&
                      hitDecodeSource.find("h.position = surfacePosition;") != std::string::npos,
                      "transmitting triangle hits must reconstruct the geometric surface point before spawning dielectric rays");
        ok &= Require(hitDecodeSource.find("const int kKeeperInstanceMetadataIndex = 25;") != std::string::npos &&
                      hitDecodeSource.find("instance == 2 || instance == 18 || instance == kKeeperInstanceMetadataIndex") != std::string::npos &&
                      hitDecodeSource.find("h.instance == 2 || h.instance == 18 || h.instance == kKeeperInstanceMetadataIndex") != std::string::npos &&
                      hitDecodeSource.find("instance == 2 && controls.enemyKind > 0.5") == std::string::npos,
                      "shared pipeline/query hit decode must keep the Keeper identity distinct from both skeleton pose routes");
        ok &= Require(sceneSource.find("instances[CharacterRenderSlot::kTlasInstanceIndex] = characterInstances[0];") != std::string::npos &&
                      sceneSource.find("instances[CharacterRenderSlot::kSecondSkeletonTlasInstanceIndex] = characterInstances[1];") != std::string::npos &&
                      sceneSource.find("instances[kKeeperInstanceIndex] = characterInstances[2];") != std::string::npos,
                      "the fixed RT scene must retain both skeleton owners and append the dedicated Keeper TLAS owner");
        const std::size_t shadowStart = lightingSource.find("vec3 boundedShadowTransmittanceMask(");
        const std::size_t shadowEnd = lightingSource.find("float visibilityMask(", shadowStart);
        const std::string selectedShadow = shadowStart != std::string::npos &&
            shadowEnd != std::string::npos ? lightingSource.substr(shadowStart, shadowEnd - shadowStart) : "";
        ok &= Require(!selectedShadow.empty() &&
                      selectedShadow.find("rayQueryGetIntersectionTEXT(query, false)") != std::string::npos &&
                      selectedShadow.find("distance - volumeEntryDistances[volumeDepth]") != std::string::npos &&
                      selectedShadow.find("maxDistance - volumeEntryDistances[volume]") != std::string::npos &&
                      selectedShadow.find("closedThickness") == std::string::npos &&
                      selectedShadow.find("iorThicknessAttenuationDistance.y") == std::string::npos &&
                      selectedShadow.find("vec3(0.08)") == std::string::npos &&
                      selectedShadow.find("origin, 0.000001, direction, maxDistance") != std::string::npos,
                      "selected glass shadows must measure finite geometric medium segments without authored half-thickness or scalar recovery light");
        const std::size_t binaryVisibilityEnd = lightingSource.find(
            "vec3 sceneShadowTransmittanceMask(", shadowEnd);
        const std::string binaryVisibility = shadowEnd != std::string::npos &&
            binaryVisibilityEnd != std::string::npos
                ? lightingSource.substr(shadowEnd, binaryVisibilityEnd - shadowEnd) : "";
        ok &= Require(!binaryVisibility.empty() &&
                      binaryVisibility.find(
                          "rayQueryInitializeEXT(query, topLevelAS, gl_RayFlagsNoOpaqueEXT, mask,") != std::string::npos &&
                      binaryVisibility.find(
                          "origin, 0.0015, direction, max(maxDistance, 0.004)") != std::string::npos &&
                      binaryVisibility.find("instance == kWaterfallInstance") != std::string::npos &&
                      binaryVisibility.find("if (instance == 0)") != std::string::npos &&
                      binaryVisibility.find("material == kMaterialClearGlass ||") != std::string::npos &&
                      binaryVisibility.find("material == kMaterialWater;") != std::string::npos &&
                      binaryVisibility.find(
                          "if (!transparentWorldPane) rayQueryConfirmIntersectionEXT(query);") != std::string::npos &&
                      binaryVisibility.find(
                          "gl_RayQueryCommittedIntersectionNoneEXT ? 1.0 : 0.0;") != std::string::npos,
                      "binary visibility must preserve measured traversal, transparent admission, masks and ray bounds");
        // The September 30 exact-phone ABBA trial did not admit the first-hit
        // optimisation. Ordered dielectric traversal must also remain intact.
        ok &= Require(lightingSource.find("gl_RayFlagsTerminateOnFirstHitEXT") == std::string::npos,
                      "lighting traversal must not restore the unaccepted first-hit optimisation");
        ok &= Require(raygenSource.find(
                          "layout(std430, set = 0, binding = 10) readonly buffer SecondSkeletonVertices") !=
                          std::string::npos,
                      "raygen no longer declares the bounded second-skeleton pose buffer at binding 10");
        ok &= Require(raygenSource.find("bool secondSkeletonPose = h.instance == 18;") !=
                          std::string::npos &&
                      raygenSource.find("secondSkeleton.vertices[firstVertex].normal") !=
                          std::string::npos &&
                      raygenSource.find(
                          "secondSkeleton.vertices[firstVertex + 1].position.xyz - secondSkeleton.vertices[firstVertex].position.xyz") !=
                          std::string::npos,
                      "custom index 18 no longer selects second-pose shading and geometric-normal vertices");
        ok &= Require(sceneSource.find("secondSkeletonWrite.dstBinding = 10u;") !=
                          std::string::npos &&
                      sceneSource.find("secondSkeletonWrite.pBufferInfo = &secondSkeletonBufferInfo;") !=
                          std::string::npos,
                      "CPU descriptor writes no longer bind the second skeleton GPU vertex buffer at binding 10");
        // Bind the emitted vertices and metadata, not a duplicate normal table.
        // These windings point outside the closed box (-Z,+Z,-X,+X,+Y,-Y).
        const std::size_t worldBoxBegin = sceneSource.find("const auto addWorldBox =");
        const std::size_t worldBoxEnd = sceneSource.find("const auto addBox =", worldBoxBegin);
        ok &= Require(worldBoxBegin != std::string::npos && worldBoxEnd != std::string::npos,
                      "world box authoring seam is missing");
        if (worldBoxBegin != std::string::npos && worldBoxEnd != std::string::npos)
        {
            const std::string boxSource = sceneSource.substr(worldBoxBegin, worldBoxEnd - worldBoxBegin);
            constexpr std::array<const char*, 6u> outwardFaces{{
                "{{minX, minY, minZ}}, {{minX, maxY, minZ}}, {{maxX, maxY, minZ}}, {{maxX, minY, minZ}}, material, SurfaceBack",
                "{{maxX, minY, maxZ}}, {{maxX, maxY, maxZ}}, {{minX, maxY, maxZ}}, {{minX, minY, maxZ}}, material, SurfaceForward",
                "{{minX, minY, maxZ}}, {{minX, maxY, maxZ}}, {{minX, maxY, minZ}}, {{minX, minY, minZ}}, material, SurfaceLeft",
                "{{maxX, minY, minZ}}, {{maxX, maxY, minZ}}, {{maxX, maxY, maxZ}}, {{maxX, minY, maxZ}}, material, SurfaceRight",
                "{{minX, maxY, minZ}}, {{minX, maxY, maxZ}}, {{maxX, maxY, maxZ}}, {{maxX, maxY, minZ}}, material, SurfaceUp",
                "{{minX, minY, maxZ}}, {{minX, minY, minZ}}, {{maxX, minY, minZ}}, {{maxX, minY, maxZ}}, material, SurfaceDown",
            }};
            for (const char* face : outwardFaces)
                ok &= Require(boxSource.find(face) != std::string::npos,
                              "closed world-box normal must agree with outward face winding");
        }
        constexpr std::array<const char*, 6u> cpuNormalAbi{{
            "SurfaceUp = 0u", "SurfaceDown = 1u", "SurfaceRight = 2u",
            "SurfaceLeft = 3u", "SurfaceForward = 4u", "SurfaceBack = 5u",
        }};
        namespace shaderContracts=horde::tests::shader_contracts;
        const auto normalSourceBound=[](const std::string& source) {
            return source.find(shaderContracts::kNormalSource) != std::string::npos;
        };
        ok &= Require(normalSourceBound(hitDecodeSource),
                      "normal ABI fixture must execute the current production shader source, not stale compiled arithmetic");
        auto wrongNormal=std::string(shaderContracts::kNormalSource);
        const auto normalBody=wrongNormal.find('{');
        if(normalBody!=std::string::npos)wrongNormal.insert(normalBody+1,"return vec3(0.0,0.0,0.0);");
        ok &= Require(normalBody!=std::string::npos && !normalSourceBound(wrongNormal),
                      "normal source binding must reject a changed decoder before rebuild");
        constexpr std::array<std::array<float,3>,6u> shaderNormalAbi{{
            {{0,1,0}},{{0,-1,0}},{{1,0,0}},{{-1,0,0}},{{0,0,1}},{{0,0,-1}}
        }};
        for (std::size_t normal = 0u; normal < cpuNormalAbi.size(); ++normal)
        {
            // Material/upper metadata bits must not change the signed-axis ABI.
            const auto decoded=shaderContracts::normalForSurfaceCode(
                0xabc0005au | (static_cast<std::uint32_t>(normal)<<8u));
            ok &= Require(sceneSource.find(cpuNormalAbi[normal]) != std::string::npos &&
                          Near(decoded.x,shaderNormalAbi[normal][0]) &&
                          Near(decoded.y,shaderNormalAbi[normal][1]) &&
                          Near(decoded.z,shaderNormalAbi[normal][2]),
                          "CPU/GLSL world normal codes must retain their signed-axis agreement");
        }
        constexpr std::array<const char*, 11u> cpuMaterialAbi{{
            "SurfaceDryStone = 0u", "SurfaceWetCobble = 1u", "SurfaceMossyStone = 2u",
            "SurfaceDampGround = 3u", "SurfaceAgedMetal = 4u", "SurfaceFlame = 5u",
            "SurfaceDarkFigure = 6u", "SurfaceHiddenShell = 7u", "SurfaceMirror = 8u",
            "SurfaceClearGlass = 9u", "SurfaceWater = 10u",
        }};
        constexpr std::array<const char*, 11u> shaderMaterialAbi{{
            "kMaterialDryStone = 0;", "kMaterialWetCobble = 1;", "kMaterialMossyStone = 2;",
            "kMaterialDampGround = 3;", "kMaterialAgedMetal = 4;", "kMaterialFlame = 5;",
            "kMaterialDarkFigure = 6;", "kMaterialHiddenShell = 7;", "kMaterialMirror = 8;",
            "kMaterialClearGlass = 9;", "kMaterialWater = 10;",
        }};
        for (std::size_t material = 0u; material < cpuMaterialAbi.size(); ++material)
        {
            ok &= Require(sceneSource.find(cpuMaterialAbi[material]) != std::string::npos &&
                          raygenSource.find(shaderMaterialAbi[material]) != std::string::npos,
                          "CPU/shader world material ABI changed while appending RT water");
        }
        ok &= Require(sceneSource.find("SurfaceWater = 10u") != std::string::npos &&
                      sceneSource.find("SurfaceWater, SurfaceUp") != std::string::npos &&
                      sceneSource.find("addWaterfallQuad") != std::string::npos &&
                      sceneSource.find("worldSurfaceCodes.size() != sceneIndexCount / 3u") != std::string::npos &&
                      sceneSource.find("waterStreams.size() == 3u") != std::string::npos &&
                      sceneSource.find("falling water streams must retain real ten-centimetre air gaps") != std::string::npos &&
                      sceneSource.find("waterScale.crossLane") != std::string::npos &&
                      hitDecodeSource.find("-15.26 + (-15.44 + 15.26) * widthScale") != std::string::npos &&
                      hitDecodeSource.find("0.065 * widthScale") != std::string::npos,
                      "world water must use separated metadata-backed geometry and retain the triangle-code contract");
        ok &= Require(sceneSource.find("WaterSurfaceTriangles()") != std::string::npos &&
                      sceneSource.find("addWorldTriangle(Vertex{{triangle[0][0]") != std::string::npos &&
                      sceneSource.find("-5.16f, -1.035f") == std::string::npos,
                      "floor water rendering must use the same contact triangle source and preserve its drain separation");
        ok &= Require(raygenSource.find("rtWaterContactRipple.value") != std::string::npos &&
                      raygenSource.find("bool runoff = abs(n.y) > 0.65;") != std::string::npos &&
                      raygenSource.find("(runoff ? 1.0 : 0.0)") != std::string::npos &&
                      raygenSource.find("angularWarp") == std::string::npos &&
                      sceneSource.find("kRtBindingWaterContactRipple") != std::string::npos &&
                      sceneSource.find("MakeWaterContactRippleGpu(frame.waterContact)") != std::string::npos,
                      "one bounded contact ripple must drive only horizontal water hit normals through the owned binding27 buffer");
        ok &= Require(raygenSource.find("const int kMaterialWater = 10;") != std::string::npos &&
                      raygenSource.find("bool isThinWater") != std::string::npos &&
                      raygenSource.find("material == kMaterialClearGlass") != std::string::npos &&
                      raygenSource.find("material == kMaterialWater") != std::string::npos &&
                      raygenSource.find("vec4 lichGroundMist") != std::string::npos,
                      "raygen must retain the RT water ABI, transparent visibility route, and bounded lich mist path");
        ok &= Require(raygenSource.find(
                          "clamp(0.68 - abs(controls.pitch), 0.34, 0.68)") !=
                          std::string::npos &&
                      raygenSource.find(
                          "clamp(0.68 + controls.pitch, 0.34, 0.82)") ==
                          std::string::npos,
                      "first-person arm traversal must not cull the lantern forearm while looking up");
        ok &= Require(sceneSource.find("sizeof(ScenePushConstants) == 128u") != std::string::npos &&
                      sceneSource.find("sizeof(ScenePushConstants) <= 128u") != std::string::npos &&
                      sceneSource.find("offsetof(ScenePushConstants, waterQuality) == 72u") != std::string::npos &&
                      sceneSource.find("offsetof(ScenePushConstants, waterfallWidthScale) == 76u") != std::string::npos &&
                      sceneSource.find("offsetof(ScenePushConstants, genericTransmissionActive) == 120u") != std::string::npos &&
                      sceneSource.find("offsetof(ScenePushConstants, guidanceLightStrength) == 124u") != std::string::npos &&
                      raygenSource.find("float waterQuality;") != std::string::npos &&
                      raygenSource.find("float waterfallWidthScale;") != std::string::npos &&
                      raygenSource.find("float workloadPreset;") != std::string::npos &&
                      raygenSource.find("float genericTransmissionActive;") != std::string::npos &&
                      raygenSource.find("float guidanceLightStrength;") != std::string::npos &&
                      raygenSource.find("HORDE_GENERIC_TRANSMISSION_VARIANT") != std::string::npos &&
                      raygenSource.find("genericTransmissionEnabled()") != std::string::npos,
                      "RT lab tuning, generic transmission, and chest guidance must append within the 128-byte phone-safe ABI");
        ok &= Require(sceneSource.find("properties.limits.maxPushConstantsSize") !=
                          std::string::npos &&
                      sceneSource.find("BuildRtPipelineBundleResources(pipelineBundle_") !=
                          std::string::npos &&
                      sceneSource.find("pipelineBundle_.Strategy(") != std::string::npos &&
                      sceneSource.find("activeStrategy.pipeline") != std::string::npos &&
                      sceneSource.find("activeStrategy.sbtRegions[0]") != std::string::npos &&
                      sceneSource.find("kMinimalLegacyRayGenShader") == std::string::npos &&
                      sceneSource.find("kMinimalRayGenShader") == std::string::npos,
                      "128-byte push ABI must be runtime-checked and frames must bind one complete selected material-strategy record without compatibility arrays");
        ok &= Require(sceneSource.find("HasActiveGenericTransmission(frameInstanceMetadata") !=
                          std::string::npos &&
                      sceneSource.find("RtInstanceFlag::Transmissive") != std::string::npos &&
                      sceneSource.find("RtMaterialFlag::Transmission") != std::string::npos &&
                      sceneSource.find("clampedTuning.glassFixtureVisible ? 1.0f : 0.0f") ==
                          std::string::npos &&
                      raygenSource.find(
                          "bool genericTransmissionActive = genericTransmissionEnabled();") !=
                          std::string::npos,
                      "no-glass preservation must be selected from active generic instance/material ABI data, not a fixture-name branch");
        ok &= Require(sceneSource.find("waterfallBlas_") != std::string::npos &&
                      sceneSource.find("instances[19].instanceCustomIndex = 19u;") != std::string::npos &&
                      sceneSource.find("instances[19].accelerationStructureReference = waterfallBlas_.address;") != std::string::npos &&
                      sceneSource.find("ResolveWaterfallCurtainScale(clampedTuning)") != std::string::npos &&
                      sceneSource.find("0.0f, 0.0f, waterfallScale.crossLane, -15.26f") != std::string::npos,
                      "falling streams must use a dedicated local-space BLAS and a non-degenerate tuned TLAS transform");
        ok &= Require(raygenSource.find("const int kWaterfallInstance = 19;") != std::string::npos &&
                      raygenSource.find("candidateInstance == kWaterfallInstance") != std::string::npos &&
                      raygenSource.find("instance == kWaterfallInstance") != std::string::npos &&
                      raygenSource.find("radiusZ = 0.065 * widthScale;") != std::string::npos &&
                      raygenSource.find("(-15.44 + 15.26) * widthScale") != std::string::npos &&
                      raygenSource.find("bool isThinWater = h.material == kMaterialWater;") != std::string::npos,
                      "dedicated waterfall hits must remain transparent water with width-matched shader profiles");
        ok &= Require(raygenSource.find("vec3 tunedLightColor(vec3 authoredColor, int group)") != std::string::npos &&
                      raygenSource.find("if (maximum <= 0.0 || intensityScale <= 0.0)") != std::string::npos &&
                      raygenSource.find("controls.fogDensityScale") != std::string::npos &&
                      raygenSource.find("kLightTorch") != std::string::npos &&
                      raygenSource.find("kLightSkylight") != std::string::npos &&
                      raygenSource.find("kLightPassage") != std::string::npos &&
                      raygenSource.find("kLightStaff") != std::string::npos,
                      "RT light groups need centralized zero-preserving hue/intensity tuning and fog scaling");
        ok &= Require(raygenSource.find(
                          "vec3 authoredStaffEmission = mix(albedo * 0.72, vec3(0.72, 0.12, 1.0), glowMask);") !=
                          std::string::npos &&
                      raygenSource.find(
                          "h.base = glowMask > 0.0 ? tunedLightColor(authoredStaffEmission, kLightStaff)") !=
                          std::string::npos &&
                      raygenSource.find(
                          "vec3 violetEmission = tunedLightColor(vec3(0.72, 0.12, 1.0), kLightStaff);") ==
                          std::string::npos,
                      "zero staff intensity must zero the complete partial-glow lich emissive radiance");
        ok &= Require(raygenSource.find("bool leanWorkload = controls.workloadPreset < 0.5;") != std::string::npos &&
                      raygenSource.find("if (!leanWorkload && (wantsPlayerReflection || ambientVisibility || diffuseTransport))") != std::string::npos &&
                      lightingSource.find("int primaryLocalShadowSamples()") != std::string::npos &&
                      lightingSource.find("int primarySkyShadowSamples()") != std::string::npos &&
                      lightingSource.find("return clamp(int(rtQualityControls.value.controls.y), 1, 4);") != std::string::npos &&
                      lightingSource.find("return clamp(int(rtQualityControls.value.controls.z), 1, 2);") != std::string::npos,
                      "Lean must skip the bounded indirect bounce while primary visibility retains independent Graphics quality controls");
        const std::size_t areaLightBegin = lightingSource.find("vec3 areaLightTransmittance(");
        const std::size_t areaLightEnd = lightingSource.find("vec3 fireEmitterDirectLighting(", areaLightBegin);
        const std::string areaLight = areaLightBegin != std::string::npos && areaLightEnd != std::string::npos
            ? lightingSource.substr(areaLightBegin, areaLightEnd - areaLightBegin) : std::string{};
        ok &= Require(!areaLight.empty() &&
                      areaLight.find("int samples = primaryReceiver ? primaryLocalShadowSamples() : 1;") != std::string::npos &&
                      areaLight.find("sampleNumber < 4") != std::string::npos &&
                      areaLight.find("if (sampleNumber >= samples) break;") != std::string::npos &&
                      areaLight.find("result += sceneShadowTransmittanceMask(offsetRayOrigin(h, direction),") != std::string::npos &&
                      areaLight.find("direction, distance - 0.02, 0x35u)") != std::string::npos &&
                      areaLight.find("return result / float(samples);") != std::string::npos &&
                      areaLight.find("controls.workloadPreset") == std::string::npos &&
                      lightingSource.find("return clamp(int(rtQualityControls.value.controls.y), 1, 4);") != std::string::npos &&
                      lightingSource.find("return clamp(int(rtQualityControls.value.controls.y), 1, 2);") != std::string::npos &&
                      lightingSource.find("return clamp(int(rtQualityControls.value.controls.z), 1, 2);") != std::string::npos &&
                      lightingSource.find("rtQualityControls.value.controls.x == 0u") == std::string::npos,
                      "independent shadow controls must retain bounded real RGB visibility, normalized weights, no retired Lower branch and one-ray secondary receivers");
        ok &= Require(raygenSource.find("waterSheetCoverage") == std::string::npos &&
                      raygenSource.find("bool waterStreamExit") != std::string::npos &&
                      raygenSource.find("controls.waterQuality < 0.5") != std::string::npos &&
                      raygenSource.find("controls.waterQuality >= 1.5") != std::string::npos &&
                      raygenSource.find("transmissionDirection, 12.0, 0x23u,") != std::string::npos &&
                      raygenSource.find("0.002, true, false") != std::string::npos &&
                      raygenSource.find("reflectionDirection, 12.0, 0x37u,") != std::string::npos &&
                      raygenSource.find("0.002, false, false") != std::string::npos,
                      "water quality must retain real ellipse refraction and bounded High/Mobile/Off query routes");
        ok &= Require(raygenSource.find("void activeLocalLight(") != std::string::npos &&
                      raygenSource.find("controls.guidanceLightStrength > 0.001") != std::string::npos &&
                      raygenSource.find("vec3(1.0, 0.48, 0.12)") != std::string::npos &&
                      raygenSource.find("bool activeSkyLight(") != std::string::npos &&
                      raygenSource.find("vec3 shadeOpaqueDirect(") != std::string::npos &&
                      raygenSource.find("vec3 shadeOpaqueSecondary(") != std::string::npos,
                      "opaque and water paths must share active local/sky light selection and direct RT shading");
        ok &= Require(raygenSource.find(
                          "direction = sunlight ? morningSunDirection(day) : kMoonDirection;") != std::string::npos &&
                      raygenSource.find("direction = toSky / max(distance, 0.001);") != std::string::npos &&
                      raygenSource.find("bool physicalAperture = inSkylightChamber") == std::string::npos &&
                      sceneSource.find("constexpr float waterSlotMinX = -2.90f;") != std::string::npos &&
                      sceneSource.find("constexpr float waterSlotMinZ = -16.10f;") != std::string::npos,
                      "ordinary moon lighting must traverse real roof geometry and reach the water-slot footprint");
        ok &= Require(raygenSource.find("probeSky ? skyProbeDirection : skyDirection") != std::string::npos &&
                      raygenSource.find("probeSky || (dualSkyVisibility && skyContributes)") != std::string::npos &&
                      raygenSource.find("environmentRadiance(skySample,false)*diffuseSkyVisibility") != std::string::npos,
                      "diffuse daylight must test its sampled sky direction even while the direct emitter is dark");
        ok &= Require(raygenSource.find("return visibilityMask(origin, direction, maxDistance, 0x35u);") !=
                          std::string::npos &&
                      raygenSource.find("gl_LaunchIDEXT.y * 100u") == std::string::npos,
                      "direct RT visibility must include player/world shadow casters independent of screen position");
        ok &= Require(raygenSource.find("kPlayerViewmodelPrimaryMask | kPlayerBodyRemainderPrimaryMask;") !=
                          std::string::npos &&
                      raygenSource.find("RtInstanceMetadata playerMetadata = rtInstances.values[candidateInstance];") !=
                          std::string::npos &&
                      raygenSource.find("(playerMetadata.flags & kRtInstanceFlagBodyRemainderOnlyPrimary) != 0u") !=
                          std::string::npos &&
                      raygenSource.find("(playerFlags & kRtMaterialFlagBodyRemainderPrimaryVisible) == 0u") !=
                          std::string::npos &&
                      sceneSource.find("RtInstanceFlag::BodyRemainderOnlyPrimary") != std::string::npos,
                      "explicit body remainder must traverse full-view primary rays with named nonduplicating primitive ownership");
        ok &= Require(raygenSource.find(
                          "uint rayFlags = (ignoreWater || ignorePlayerNearFace)") !=
                          std::string::npos &&
                      raygenSource.find(
                          "rayQueryInitializeEXT(query, topLevelAS, gl_RayFlagsNoOpaqueEXT, mask") !=
                          std::string::npos,
                      "water/glass filtering must force opaque BLAS triangles through candidate handling");
        ok &= Require(raygenSource.find("vec3 waterTransmissionSample") == std::string::npos &&
                      raygenSource.find("float waterMoonVisibility") == std::string::npos &&
                      raygenSource.find("torchTransport") == std::string::npos &&
                      raygenSource.find("skyTransport") == std::string::npos &&
                      raygenSource.find("transmitted = shadeOpaqueSecondary(transmittedHit, transmissionDirection);") !=
                          std::string::npos &&
                      raygenSource.find("transmitted = shadeOpaquePrimary(transmittedHit, transmissionDirection);") ==
                          std::string::npos,
                      "refracted ground must share terminal opaque RT lighting without a second glossy bounce");
        const std::size_t waterPrimaryBegin = raygenSource.find("vec3 shadeThinWater");
        const std::size_t waterPrimaryEnd =
            raygenSource.find("vec3 shadeOpaquePrimary(HitInfo h, vec3 rayDirection)\n{",
                              waterPrimaryBegin);
        const std::string waterPrimary =
            waterPrimaryBegin != std::string::npos && waterPrimaryEnd != std::string::npos
                ? raygenSource.substr(waterPrimaryBegin, waterPrimaryEnd - waterPrimaryBegin)
                : std::string{};
        ok &= Require(!waterPrimary.empty() &&
                      waterPrimary.find("float runoffLocalHighlight = runoff") != std::string::npos &&
                      waterPrimary.find("pow(max(dot(surfaceNormal, localHalf), 0.0), 14.0)") !=
                          std::string::npos &&
                      waterPrimary.find("localHighlight * 3.2 + runoffLocalHighlight * 1.15") !=
                          std::string::npos &&
                      waterPrimary.find("vec3 localInterfaceTransmittance = localStrength > 0.001") !=
                          std::string::npos &&
                      waterPrimary.find("vec3 skyInterfaceTransmittance = sceneShadowTransmittanceMask(") != std::string::npos &&
                      waterPrimary.find("vec3(-5.50, 2.62, -15.20)") == std::string::npos &&
                      waterPrimary.find("tunedLightColor(vec3(1.0, 0.28, 0.055), kLightTorch)") ==
                          std::string::npos,
                      "water interface lighting must retain the broad runoff lobe while using real shared lights and visibility");
        ok &= Require(raygenSource.find("vec3 waterSecondarySample") == std::string::npos &&
                      waterPrimary.find("reflected = shadeOpaqueSecondary(reflectedHit, reflectionDirection);") !=
                          std::string::npos,
                      "reflected water must use bounded shared opaque direct lighting without the waterfall-only secondary shader");
        ok &= Require(raygenSource.find("vec3 shadeBoundedDielectric(") != std::string::npos &&
                      raygenSource.find("const int kMobileDielectricInterfaces = 4;") != std::string::npos &&
                      raygenSource.find("const int kHighDielectricInterfaces = 8;") != std::string::npos &&
                      raygenSource.find("const int kMobileDielectricVolumes = 2;") != std::string::npos &&
                      raygenSource.find("const int kHighDielectricVolumes = 4;") != std::string::npos &&
                      raygenSource.find("kRtVariantDielectricInterfaceBudget") != std::string::npos &&
                      raygenSource.find("kRtVariantDielectricVolumeBudget") != std::string::npos &&
                      dielectricTransportSource.find("HORDE_RT_DIELECTRIC_INTERFACE_CEILING") !=
                          std::string::npos &&
                      dielectricTransportSource.find("HORDE_RT_DIELECTRIC_VOLUME_CAPACITY") !=
                          std::string::npos &&
                      raygenSource.find("segmentLength = currentHit.t;") != std::string::npos &&
                      raygenSource.find("RT_DIAG_ADD(transportOverflowCount, 1u);") != std::string::npos &&
                      raygenSource.find("RT_DIAG_ADD(secondaryDielectricTerminalCount, 1u);") != std::string::npos &&
                      raygenSource.find("RT_DIAG_ADD(unclosedVolumeCount, 1u);") != std::string::npos &&
                      dielectricTransportSource.find(
                          "atomicAdd(rtDielectricDiagnostics.value.primaryClosedVolumeAbsorptionCount") ==
                          std::string::npos &&
                      dielectricTransportSource.find(
                          "RT_DIAG_ADD(primaryCertifiedClosedVolumeRecoveryCount") !=
                          std::string::npos &&
                      dielectricTransportSource.find("kRtMaterialFlagCertifiedClosedVolume") !=
                          std::string::npos &&
                      dielectricTransportSource.find("primaryUnclosedVolumeCount") != std::string::npos &&
                      dielectricTransportSource.find("shadowUnclosedVolumeCount") == std::string::npos &&
                      raygenSource.find("dielectricEffectiveFresnel(") != std::string::npos &&
                      raygenSource.find("dielectricRayEpsilon(") != std::string::npos &&
                      raygenSource.find("float minimumDistance") != std::string::npos &&
                      raygenSource.find("shadeTerminalOpaqueEmissive") != std::string::npos &&
                      raygenSource.find("kRtMaterialFlagThinWall") != std::string::npos &&
                      raygenSource.find("shadeBoundedDielectric(nextHit") == std::string::npos,
                      "generic dielectric transport must use actual hit distance, explicit phone/high budgets, thin-wall ABI intent, and one terminal non-recursive evaluator");
        ok &= Require(dielectricTransportSource.find("(!thinWall && entering)") != std::string::npos &&
                      dielectricTransportSource.find("paired exit geometrically") != std::string::npos &&
                      dielectricTransportSource.find("productionPaneSecondaryOriginCount") != std::string::npos &&
                      dielectricTransportSource.find("productionPaneSecondaryTerminalCount") != std::string::npos &&
                      dielectricTransportSource.find(
                          "firstHit.instance == 8u && reflectedHit.instance == 8u") !=
                          std::string::npos &&
                      dielectricTransportSource.find("if (isGenericDielectric(reflectedHit) ||") != std::string::npos,
                      "thin/thick rough transmission remains physical and the production-pane same-medium counter is instance-8 scoped");
        ok &= Require(raygenSource.find("vec3 shadowTransmittanceMask(") != std::string::npos &&
                      raygenSource.find("struct ShadowHit") != std::string::npos &&
                      raygenSource.find("ShadowHit traceNearestShadowHit(") != std::string::npos &&
                      raygenSource.find("mat4 transparentTransmittanceBatch(") != std::string::npos &&
                      raygenSource.find("const int kShadowSampleCapacity = 4;") != std::string::npos &&
                      raygenSource.find("const int kMobileShadowInterfaces = 4;") != std::string::npos &&
                      raygenSource.find("const int kHighShadowInterfaces = 8;") != std::string::npos &&
                      raygenSource.find("kRtVariantShadowInterfaceBudget") != std::string::npos &&
                      raygenSource.find("kRtVariantShadowVolumeBudget") != std::string::npos &&
                      lightingSource.find("HORDE_RT_SHADOW_INTERFACE_CEILING") != std::string::npos &&
                      lightingSource.find("HORDE_RT_SHADOW_VOLUME_CAPACITY") != std::string::npos &&
                      raygenSource.find("material.metallicRoughnessOcclusionTransmission.x") != std::string::npos &&
                      raygenSource.find("dielectricBeerLambert(") != std::string::npos &&
                      raygenSource.find("RT_DIAG_ADD(shadowOverflowCount, 1u);") != std::string::npos &&
                      lightingSource.find("RT_DIAG_ADD(shadowUnclosedVolumeCount, 1u);") != std::string::npos &&
                      lightingSource.find(
                          "RT_DIAG_ADD(shadowCertifiedClosedVolumeRecoveryCount") !=
                          std::string::npos &&
                      lightingSource.find("primaryUnclosedVolumeCount") == std::string::npos &&
                      raygenSource.find("if (interfaceCount >= interfaceBudget)") != std::string::npos &&
                      lightingSource.find("result += sceneShadowTransmittanceMask(offsetRayOrigin(h, direction),") != std::string::npos &&
                      lightingSource.find("vec3 lightTransmittance = areaLightTransmittance(h, lightPosition, primaryReceiver);") != std::string::npos,
                      "nearest committed shadow traversal must retain RGB through local, sky, and fire lighting while keeping metallic blockers and mobile/high ceilings");
        ok &= Require(raygenSource.find("if (!genericTransmissionActive)") !=
                          std::string::npos &&
                      raygenSource.find("float lightVisibility = lightTransmittance.x;") !=
                          std::string::npos &&
                      lightingSource.find("vec3 lightTransmittance = areaLightTransmittance(h, lightPosition, primaryReceiver);") !=
                          std::string::npos &&
                      lightingSource.find("h.base * lightColor * lightTransmittance * diffuse * attenuation") != std::string::npos &&
                      lightingSource.find("lightColor * lightTransmittance * specular * attenuation") != std::string::npos,
                      "fixture-hidden lighting must retain released scalar arithmetic from the shared ordered query while active generic transmission uses RGB traversal");
        ok &= Require(sceneSource.find("dielectricSecondaryRejectCount_") != std::string::npos &&
                      sceneSource.find("dielectricUnclosedVolumeCount_") != std::string::npos &&
                      sceneSource.find("dielectricPrimaryUnclosedVolumeCount_") != std::string::npos &&
                      sceneSource.find("dielectricShadowUnclosedVolumeCount_") != std::string::npos &&
                      sceneSource.find("productionPaneStackFailureCount") != std::string::npos &&
                      sceneSource.find("productionPaneSecondaryOriginCount") != std::string::npos &&
                      sceneSource.find("productionPaneSecondaryTerminalCount") != std::string::npos &&
                      sceneSource.find("productionPaneSecondarySameMediumCount") != std::string::npos &&
                      sceneSource.find("productionPaneSecondaryDifferentMediumCount") != std::string::npos &&
                      sceneSource.find("primaryCertifiedClosedVolumeRecoveryCount") != std::string::npos &&
                      sceneSource.find("shadowCertifiedClosedVolumeRecoveryCount") != std::string::npos &&
                      sceneSource.find("certifiedClosedVolumeRecoveryReasonMask") != std::string::npos &&
                      windowsSource.find("secondaryDielectricRejectCount") != std::string::npos &&
                      windowsSource.find("unclosedVolumeCount") != std::string::npos &&
                      windowsSource.find("primaryUnclosedVolumeCount") != std::string::npos &&
                      windowsSource.find("shadowUnclosedVolumeCount") != std::string::npos &&
                      windowsSource.find("productionPaneStackFailureCount") != std::string::npos &&
                      windowsSource.find("productionPaneSecondaryOriginCount") != std::string::npos &&
                      windowsSource.find("productionPaneSecondaryTerminalCount") != std::string::npos &&
                      windowsSource.find("secondaryNearSelfHitCount") != std::string::npos &&
                      windowsSource.find("primaryOpenMissCount") != std::string::npos &&
                      windowsSource.find("primaryOpenOpaqueCount") != std::string::npos &&
                      windowsSource.find("primaryMismatchedExitCount") != std::string::npos &&
                      windowsSource.find("primaryInterfaceBudgetCount") != std::string::npos &&
                      windowsSource.find("primaryVolumeBudgetCount") != std::string::npos &&
                      windowsSource.find("shadowOpenMissCount") != std::string::npos &&
                      windowsSource.find("shadowMismatchedExitCount") != std::string::npos &&
                      windowsSource.find("primaryTirCount") != std::string::npos &&
                      windowsSource.find("primaryInterfaceBudgetOpenVolumeCount") != std::string::npos &&
                      windowsSource.find("primaryInterfaceBudgetClosedVolumeCount") != std::string::npos &&
                      windowsSource.find("shadowMismatchEmptyCount") != std::string::npos &&
                      windowsSource.find("shadowImplicitOriginExitCount") != std::string::npos &&
                      windowsSource.find("secondaryDielectricTerminalCount") != std::string::npos &&
                      windowsSource.find("primaryTirTerminationCount") != std::string::npos &&
                      windowsSource.find("shadowFiniteEndpointVolumeCount") != std::string::npos &&
                      windowsSource.find("primaryOpenOpaqueSameInstanceDifferentMaterialCount") != std::string::npos &&
                      windowsSource.find("primaryOpenOpaqueAfterTirCount") != std::string::npos &&
                      windowsSource.find("primaryOpenOpaqueTerminalInstanceMask") != std::string::npos &&
                      windowsSource.find("primaryOpenOpaqueVolumeInstanceMask") != std::string::npos &&
                      windowsSource.find("primaryOpenOpaqueTerminalMaterialMask") != std::string::npos &&
                      windowsSource.find("primaryClosedVolumeAbsorptionCount") != std::string::npos &&
                      windowsSource.find("primaryCertifiedClosedVolumeRecoveryCount") != std::string::npos &&
                      windowsSource.find("shadowCertifiedClosedVolumeRecoveryCount") != std::string::npos &&
                      windowsSource.find("certifiedClosedVolumeRecoveryReasonMask") != std::string::npos &&
                      androidBridgeSource.find("dielectricSecondaryRejectCount") != std::string::npos &&
                      androidBridgeSource.find("dielectricUnclosedVolumeCount") != std::string::npos &&
                      androidBridgeSource.find("dielectricPrimaryUnclosedVolumeCount") != std::string::npos &&
                      androidBridgeSource.find("dielectricShadowUnclosedVolumeCount") != std::string::npos &&
                      androidBridgeSource.find("productionPaneSecondaryOriginCount") != std::string::npos &&
                      androidBridgeSource.find("productionPaneSecondaryTerminalCount") != std::string::npos &&
                      androidBridgeSource.find("secondaryNearSelfHitCount") != std::string::npos &&
                      androidBridgeSource.find("primaryOpenMissCount") != std::string::npos &&
                      androidBridgeSource.find("primaryOpenOpaqueCount") != std::string::npos &&
                      androidBridgeSource.find("primaryMismatchedExitCount") != std::string::npos &&
                      androidBridgeSource.find("primaryInterfaceBudgetCount") != std::string::npos &&
                      androidBridgeSource.find("primaryVolumeBudgetCount") != std::string::npos &&
                      androidBridgeSource.find("shadowOpenMissCount") != std::string::npos &&
                      androidBridgeSource.find("shadowMismatchedExitCount") != std::string::npos &&
                      androidBridgeSource.find("primaryTirCount") != std::string::npos &&
                      androidBridgeSource.find("primaryInterfaceBudgetOpenVolumeCount") != std::string::npos &&
                      androidBridgeSource.find("primaryInterfaceBudgetClosedVolumeCount") != std::string::npos &&
                      androidBridgeSource.find("shadowMismatchEmptyCount") != std::string::npos &&
                      androidBridgeSource.find("shadowImplicitOriginExitCount") != std::string::npos &&
                      androidBridgeSource.find("secondaryDielectricTerminalCount") != std::string::npos &&
                      androidBridgeSource.find("primaryTirTerminationCount") != std::string::npos &&
                      androidBridgeSource.find("shadowFiniteEndpointVolumeCount") != std::string::npos &&
                      androidBridgeSource.find("primaryOpenOpaqueSameInstanceDifferentMaterialCount") != std::string::npos &&
                      androidBridgeSource.find("primaryOpenOpaqueAfterTirCount") != std::string::npos &&
                      androidBridgeSource.find("primaryOpenOpaqueTerminalInstanceMask") != std::string::npos &&
                      androidBridgeSource.find("primaryOpenOpaqueVolumeInstanceMask") != std::string::npos &&
                      androidBridgeSource.find("primaryOpenOpaqueTerminalMaterialMask") != std::string::npos &&
                      androidBridgeSource.find("primaryClosedVolumeAbsorptionCount") != std::string::npos &&
                      androidBridgeSource.find("primaryCertifiedClosedVolumeRecoveryCount") != std::string::npos &&
                      androidBridgeSource.find("shadowCertifiedClosedVolumeRecoveryCount") != std::string::npos &&
                      androidBridgeSource.find("certifiedClosedVolumeRecoveryReasonMask") != std::string::npos,
                      "CPU and platform diagnostics must retain route and production-pane failure attribution");
        ok &= Require(waterPrimary.find(shaderContracts::kWaterDistanceStatement) !=
                          std::string::npos &&
                      Near(shaderContracts::WaterCameraPath(2.0f,4.0f,.006f,false),6.006f) &&
                      Near(shaderContracts::WaterCameraPath(2.0f,4.0f,5.0f,false),11.0f) &&
                      Near(shaderContracts::WaterCameraPath(5.0f,4.0f,5.0f,true),9.0f) &&
                      Near(shaderContracts::WaterCameraPath(5.0f,0.0f,5.0f,true),5.0f) &&
                      waterPrimary.find("float reflectedLocalDistance = reflectedHit.hit ? reflectedHit.t : 12.0;") !=
                          std::string::npos &&
                      waterPrimary.find("reflectedHit.t += h.t;") != std::string::npos &&
                      waterPrimary.find("min(reflectedLocalDistance, 12.0)") != std::string::npos &&
                      waterPrimary.find("min(reflectedHit.hit ? reflectedHit.t : 12.0, 12.0)") ==
                          std::string::npos,
                      "secondary water hits must preserve accumulated camera-path distance for fog and distance lighting");
        auto doubleWater=waterPrimary;
        const auto distanceStatement=doubleWater.find(shaderContracts::kWaterDistanceStatement);
        if(distanceStatement!=std::string::npos)
            doubleWater.replace(distanceStatement,shaderContracts::kWaterDistanceStatement.size(),
                "transmittedHit.t += h.t + waterPathLength;");
        ok &= Require(distanceStatement!=std::string::npos &&
                      doubleWater.find(shaderContracts::kWaterDistanceStatement)==std::string::npos,
                      "water source binding must reject restoring regional bed-distance double counting");
        const std::size_t opaqueSecondaryBegin = raygenSource.find("vec3 shadeOpaqueSecondary(");
        const std::size_t opaqueSecondaryEnd =
            raygenSource.find("vec3 shadeThinWater", opaqueSecondaryBegin);
        const std::string opaqueSecondary =
            opaqueSecondaryBegin != std::string::npos && opaqueSecondaryEnd != std::string::npos
                ? raygenSource.substr(opaqueSecondaryBegin,
                                      opaqueSecondaryEnd - opaqueSecondaryBegin)
                : std::string{};
        ok &= Require(!opaqueSecondary.empty() &&
                      opaqueSecondary.find("traceScene(") == std::string::npos &&
                      opaqueSecondary.find("shadePrimary(") == std::string::npos &&
                      opaqueSecondary.find("shadeOpaqueDirect(") != std::string::npos &&
                      opaqueSecondary.find("h.material == kMaterialWater") != std::string::npos,
                      "reflected secondary shading may cast bounded direct visibility rays but must not recurse or trace another bounce");
        const std::size_t opaquePrimaryBegin = waterPrimaryEnd;
        const std::size_t opaquePrimaryEnd =
            raygenSource.find("vec3 shadePrimary(HitInfo h, vec3 rayDirection)",
                              opaquePrimaryBegin);
        const std::string opaquePrimary =
            opaquePrimaryBegin != std::string::npos && opaquePrimaryEnd != std::string::npos
                ? raygenSource.substr(opaquePrimaryBegin,
                                      opaquePrimaryEnd - opaquePrimaryBegin)
                : std::string{};
        const std::string primaryDispatch =
            opaquePrimaryEnd != std::string::npos
                ? raygenSource.substr(opaquePrimaryEnd,
                                      raygenSource.find("float raySegmentGlow", opaquePrimaryEnd) -
                                          opaquePrimaryEnd)
                : std::string{};
        const std::size_t opaqueDirectBegin = raygenSource.find("vec3 shadeOpaqueDirect(");
        const std::size_t opaqueDirectEnd =
            raygenSource.find("vec3 shadeOpaqueSecondary(", opaqueDirectBegin);
        const std::string opaqueDirect =
            opaqueDirectBegin != std::string::npos && opaqueDirectEnd != std::string::npos
                ? raygenSource.substr(opaqueDirectBegin, opaqueDirectEnd - opaqueDirectBegin)
                : std::string{};
        ok &= Require(!opaqueDirect.empty() &&
                      opaqueDirect.find("bool localContributes = localStrength > 0.001") !=
                          std::string::npos &&
                      opaqueDirect.find("bvec4(localContributes") !=
                          std::string::npos &&
                      opaqueDirect.find("mat4 transmittanceSamples = transparentTransmittanceBatch(") != std::string::npos &&
                      opaqueDirect.find("mix(0x35u, kDiffuseIrradianceMask, probeSky)") != std::string::npos &&
                      !opaquePrimary.empty() &&
                      opaqueDirect.find("bool dualVisibility = primaryReceiver && primaryLocalShadowSamples() > 1;") != std::string::npos &&
                      opaqueDirect.find("bool dualSkyVisibility = primaryReceiver && primarySkyShadowSamples() > 1;") != std::string::npos &&
                      opaqueSecondary.find("shadeOpaqueDirect(h, incoming, false, false") != std::string::npos &&
                      opaquePrimary.find("shadeOpaqueDirect(h, rayDirection, true, !fireRayReflectionOwned") !=
                          std::string::npos &&
                      opaquePrimary.find("HitInfo bounceHit = traceScene(") != std::string::npos &&
                      opaquePrimary.find("mix(kDiffuseIrradianceMask, 0x37u, wantsPlayerReflection)") != std::string::npos &&
                      !primaryDispatch.empty() &&
                      primaryDispatch.find("return shadeThinWater(h, rayDirection);") !=
                          std::string::npos &&
                      primaryDispatch.find("return shadeOpaquePrimary(h, rayDirection);") !=
                          std::string::npos,
                      "primary and refracted opaque hits must share real direct visibility and bounded bounce shading");
        const auto hasUnoccludedPostFogColour = [](const std::string& shader) {
            const auto fog = shader.find("color = mix(color, fogColor, fog);");
            const auto end = shader.find("return color;", fog);
            return fog == std::string::npos || end == std::string::npos ||
                shader.substr(fog, end - fog).find("color +=") != std::string::npos;
        };
        ok &= Require(!hasUnoccludedPostFogColour(opaquePrimary) &&
                      !hasUnoccludedPostFogColour(opaqueSecondary),
                      "opaque receivers must not regain unoccluded local-emitter colour after visibility and fog");
        ok &= Require(raygenSource.find("rayBoxInterval(rayOrigin, rayDirection") != std::string::npos &&
                      raygenSource.find("const float sampleCount = 6.0") != std::string::npos &&
                      raygenSource.find("color = color * lichMist.a + lichMist.rgb") != std::string::npos &&
                      raygenSource.find("vec3(-36.65, -0.95, -18.15)") != std::string::npos,
                      "lich mist must retain bounded fixed-step front-to-back integration");
        ok &= Require(raygenSource.find("vec4 integrateFireEmitters(") != std::string::npos &&
                      raygenSource.find("primary.hit ? primary.t : 10000.0, false") !=
                          std::string::npos &&
                      raygenSource.find("kRtActiveFireEmitterCapacity") != std::string::npos &&
                      raygenSource.find("for (int stepIndex = 0; stepIndex < 10; ++stepIndex)") !=
                          std::string::npos &&
                      raygenSource.find("emberDistance < maximumDistance") != std::string::npos,
                      "fire must be a bounded world-space volume and depth-clip analytic embers at the physical hit");
        const std::size_t fireDirectBegin = raygenSource.find(
            "vec3 fireEmitterDirectLighting(HitInfo h, vec3 rayDirection, bool primaryReceiver,\n"
            "                               bool allowAnalyticSpecular)\n{");
        const std::size_t fireDirectEnd =
            raygenSource.find("bool activeSkyLight(", fireDirectBegin);
        const std::string fireDirect =
            fireDirectBegin != std::string::npos && fireDirectEnd != std::string::npos
                ? raygenSource.substr(fireDirectBegin, fireDirectEnd - fireDirectBegin)
                : std::string{};
        ok &= Require(!fireDirect.empty() &&
                      fireDirect.find("emitterIndex < kRtActiveFireEmitterCapacity") != std::string::npos &&
                      fireDirect.find("rtFireEmitters.values[emitterIndex]") != std::string::npos &&
                      fireDirect.find("emitter.lightPositionStrength.xyz") != std::string::npos &&
                      fireDirect.find("emitter.colourIntensity.rgb") != std::string::npos &&
                      fireDirect.find("areaLightTransmittance(h, lightPosition, primaryReceiver)") != std::string::npos &&
                      raygenSource.find("findFireEmitter(1u") == std::string::npos &&
                      raygenSource.find("currentTorchLightPosition") == std::string::npos &&
                      raygenSource.find("sin(controls.time * 15.0)") == std::string::npos &&
                      raygenSource.find("sin(controls.time * 17.0") == std::string::npos,
                      "every selected emitter must use its own Light socket, correlated colour/strength, and real visibility without stable-ID-1 assumptions");
        ok &= Require(waterPrimary.find("h.base = vec3(entrainedAir);") != std::string::npos &&
                      waterPrimary.find("transmitted = shadeOpaqueSecondary(transmittedHit, transmissionDirection)") != std::string::npos &&
                      waterPrimary.find("reflected = shadeOpaqueSecondary(reflectedHit, reflectionDirection)") != std::string::npos &&
                      waterPrimary.find("vec3 surfaceRadiance = mix(transmitted, reflected, fresnel) + interfaceLight") != std::string::npos &&
                      waterPrimary.find("localHighlight * 3.2 + runoffLocalHighlight * 1.15") != std::string::npos,
                      "water confines fire diffuse to its existing entrained-air fraction while retaining opaque receivers, transmitted scenery, Fresnel reflection and warm interface highlights");
        ok &= Require(waterPrimary.find("bool fireRayReflectionOwned = controls.waterQuality >= 1.5;") !=
                          std::string::npos &&
                      waterPrimary.find("fireEmitterDirectLighting(\n        h, rayDirection, true, !fireRayReflectionOwned)") !=
                          std::string::npos &&
                      opaquePrimary.find("bool fireRayReflectionOwned = !leanWorkload && wantsPlayerReflection;") !=
                          std::string::npos &&
                      opaquePrimary.find("shadeOpaqueDirect(h, rayDirection, true, !fireRayReflectionOwned") !=
                          std::string::npos &&
                      fireDirect.find("if (allowAnalyticSpecular)") != std::string::npos,
                      "ray-integrated fire reflection exclusively owns emitter specular; opaque fire diffuse and real visibility remain active");
        ok &= Require(raygenSource.find("bool reflectionPath") != std::string::npos &&
                      raygenSource.find("reflected = reflected * reflectedFire.a + reflectedFire.rgb") !=
                          std::string::npos &&
                      raygenSource.find("bounce = bounce * reflectedFire.a + reflectedFire.rgb") !=
                          std::string::npos,
                      "approved water and general RT bounce routes must see the same bounded fire volume");
        ok &= Require(sceneSource.find("constexpr std::uint32_t engineFlamePrimitiveCount = 8u;") !=
                          std::string::npos &&
                      sceneSource.find("addFacetedFlame(0.030f, -0.025f, 0.010f, 0.095f)") !=
                          std::string::npos &&
                      sceneSource.find("outputRedBlueSwap") != std::string::npos,
                      "the static core must stay tiny and BGRA presentation compensation must remain live");
        ok &= Require(sceneSource.find("closed-glass-lod0.runtime.glb") != std::string::npos &&
                      sceneSource.find("dielectricFixtureBlas_") != std::string::npos &&
                      sceneSource.find("instances[5].accelerationStructureReference = dielectricFixtureBlas_.address;") != std::string::npos &&
                      sceneSource.find("instances[5].instanceCustomIndex = 9u;") != std::string::npos &&
                      sceneSource.find("frameInstanceMetadata[8u].flags = 0u;") != std::string::npos &&
                      sceneSource.find("frameInstanceMetadata[9u].flags = 0u;") != std::string::npos &&
                      sceneSource.find("glassFixtureVisible") != std::string::npos,
                      "closed dielectric fixture must use the imported static-PBR/BLAS route and stay absent from authored captures");
        ok &= Require(sceneSource.find("gothic-chest-base-lod0.runtime.glb") != std::string::npos &&
                      sceneSource.find("reward-lantern-body-lod0.runtime.glb") != std::string::npos &&
                      sceneSource.find("gothicChestBaseBlas_") != std::string::npos &&
                      sceneSource.find("rewardLanternBodyBlas_") != std::string::npos &&
                      sceneSource.find("productionRewardWorldVisible") != std::string::npos &&
                      sceneSource.find("productionVisibility.torchMask") != std::string::npos &&
                      sceneSource.find("productionVisibility.swordMask") != std::string::npos &&
                      sceneSource.find("productionVisibility.playerMask") != std::string::npos &&
                      sceneSource.find("instances[6].instanceCustomIndex = 6u;") != std::string::npos &&
                      sceneSource.find("instances[8].instanceCustomIndex = 8u;") != std::string::npos &&
                      sceneSource.find("horde::gameplay::items::kClaimedRewardLanternScale") != std::string::npos &&
                      sceneSource.find(
                          "gothicChestBaseAsset_.sockets, \"RewardLanternHingeSocket\"") !=
                          std::string::npos &&
                      sceneSource.find("rewardLanternRingAsset_.sockets, \"Hinge\"") != std::string::npos &&
                      sceneSource.find("rewardLanternRingAsset_.sockets, \"GripRing\"") != std::string::npos &&
                      sceneSource.find("rewardLanternBodyAsset_.sockets, \"Flame\"") != std::string::npos &&
                      sceneSource.find("rewardLanternBodyAsset_.sockets, \"Light\"") != std::string::npos &&
                      sceneSource.find("ComposeWorldFromItem(") != std::string::npos &&
                      sceneSource.find("rearHingeOpen") != std::string::npos &&
                      sceneSource.find("productionLanternWorldFromFlame") != std::string::npos,
                      "production chest and lantern must use bounded generic slots plus loaded authored pivots for lid, ring, body, flame, and light");
        ok &= Require(sceneSource.find("frame.rewardLanternWorldFromHinge") != std::string::npos &&
                      sceneSource.find("frame.lanternPendulum.worldFromBody") != std::string::npos &&
                      sceneSource.find("BuildProductionSceneVisibility") != std::string::npos &&
                      sceneSource.find("ComposeClaimedRewardLanternVisuals") != std::string::npos &&
                      sceneSource.find("FinalWorldFromLeftGrip") != std::string::npos &&
                      sceneSource.find("productionLanternVisible ? (lanternClaimed ? kCarriedPropMask : 0x01u) : 0u") != std::string::npos &&
                      sceneSource.find("lanternEmitter.worldFromFlame = productionLanternWorldFromFlame") != std::string::npos &&
                      sceneSource.find("lanternEmitter.worldFromLight = productionLanternWorldFromLight") != std::string::npos,
                      "claimed ring must be hand-rigid while lantern body, glass, flame, and light consume the shared pendulum transform");
        ok &= Require(raygenSource.find("primaryTorchPixelCount") != std::string::npos &&
                      raygenSource.find("primaryPlayerPixelCount") != std::string::npos &&
                      raygenSource.find("primaryRewardRingPixelCount") != std::string::npos &&
                      windowsSource.find("ClaimedRewardCapturePolicy(checkpoint.name,") != std::string::npos &&
                      windowsSource.find("IsCaptureSwordFullyStowed(simulation.heldItems[1])") != std::string::npos &&
                      windowsSource.find("instanceMasks[4] != 0x10u") != std::string::npos &&
                      windowsSource.find("instanceMasks[10] != 0x04u") != std::string::npos &&
                      windowsSource.find("ClaimedTorchPrimaryOwnershipValid(") != std::string::npos &&
                      windowsSource.find("record.primaryTorchPixels, record.instanceMasks[1],") != std::string::npos &&
                      windowsSource.find("DiagnosticsAvailability()") != std::string::npos &&
                      androidBridgeSource.find("diagnosticsAvailability") != std::string::npos &&
                      windowsSource.find("rewardGripPositionErrorMetres") != std::string::npos,
                      "capture evidence must qualify diagnostic pixels by availability while retaining masks and final reward GripRing contact");
        using horde::platform::windows::ClaimedTorchPrimaryOwnershipValid;
        ok &= Require(ClaimedTorchPrimaryOwnershipValid(0u,0u,0u,0u,0u) &&
                      !ClaimedTorchPrimaryOwnershipValid(7u,0u,0u,0u,0u) &&
                      ClaimedTorchPrimaryOwnershipValid(7u,0u,0u,0x01u,0u) &&
                      ClaimedTorchPrimaryOwnershipValid(7u,0u,0u,0u,0x01u) &&
                      !ClaimedTorchPrimaryOwnershipValid(7u,0x02u,0u,0x01u,0u) &&
                      !ClaimedTorchPrimaryOwnershipValid(7u,0u,0x02u,0u,0x01u) &&
                      !ClaimedTorchPrimaryOwnershipValid(7u,0u,0u,0x02u,0x02u),
                      "claimed capture retains raw legacy pixels, requires a real world alias and rejects either hand-torch owner");
        ok &= Require(simulationSource.find("SynchronizePausedInput") != std::string::npos &&
                      simulationSource.find("pendingToggleHeldLightPoseCommands_ = 0u") != std::string::npos &&
                      androidBridgeSource.find("RequestLifecyclePauseSynchronizationLocked") != std::string::npos &&
                      androidBridgeSource.find("SynchronizeLifecyclePauseOnOwnerThread") != std::string::npos &&
                      androidBridgeSource.find("gLifecycleUnpausePending") != std::string::npos,
                      "Android resume must defer unpause until the owner synchronizes all paused command sequences");
        const std::size_t windowsMeasurementPauseBegin =
            windowsSource.find("bool MeasurementPausedByUi(");
        const std::size_t windowsMeasurementPauseEnd =
            windowsSource.find("void ApplyOverlayState(", windowsMeasurementPauseBegin);
        const std::string windowsMeasurementPause =
            windowsMeasurementPauseBegin != std::string::npos &&
                    windowsMeasurementPauseEnd != std::string::npos
                ? windowsSource.substr(
                    windowsMeasurementPauseBegin,
                    windowsMeasurementPauseEnd - windowsMeasurementPauseBegin)
                : std::string{};
        ok &= Require(!windowsMeasurementPause.empty() &&
                      windowsMeasurementPause.find("pauseMenuVisible") != std::string::npos &&
                      windowsMeasurementPause.find("settingsVisible") != std::string::npos &&
                      windowsMeasurementPause.find("diagnosticsVisible") != std::string::npos &&
                      windowsMeasurementPause.find("rtLabVisible") != std::string::npos &&
                      windowsMeasurementPause.find("simulationInput.paused") == std::string::npos &&
                      windowsMeasurementPause.find("developmentCheckpoint") == std::string::npos &&
                      windowsSource.find(
                          "rtFrameEvidence.SetPaused(context.simulationPaused)") !=
                          std::string::npos,
                      "Windows measurement pause must follow consolidated UI overlays, not authored capture freeze");
        const std::size_t androidPauseSyncBegin =
            androidBridgeSource.find("bool SynchronizeLifecyclePauseOnOwnerThreadLocked(");
        const std::size_t androidPauseSyncEnd =
            androidBridgeSource.find("void ClearPlatformGameplayEvents(", androidPauseSyncBegin);
        const std::string androidPauseSync =
            androidPauseSyncBegin != std::string::npos &&
                    androidPauseSyncEnd != std::string::npos
                ? androidBridgeSource.substr(
                    androidPauseSyncBegin,
                    androidPauseSyncEnd - androidPauseSyncBegin)
                : std::string{};
        const std::size_t androidCaptureBegin =
            androidBridgeSource.find("bool ApplyCaptureCheckpoint(");
        const std::size_t androidCaptureEnd =
            androidBridgeSource.find("void ApplyRouteReplay(", androidCaptureBegin);
        const std::string androidCapture =
            androidCaptureBegin != std::string::npos && androidCaptureEnd != std::string::npos
                ? androidBridgeSource.substr(
                    androidCaptureBegin, androidCaptureEnd - androidCaptureBegin)
                : std::string{};
        ok &= Require(!androidPauseSync.empty() &&
                      androidPauseSync.find("gLifecycleMeasurementPaused") != std::string::npos &&
                      androidPauseSync.find("gLifecyclePauseAcknowledgedGeneration = generation;") != std::string::npos &&
                      androidPauseSync.find("gGameSimulation.SynchronizePausedInput") != std::string::npos &&
                      androidPauseSync.find("std::lock_guard<std::mutex> lock(gInputPublisherMutex);") != std::string::npos &&
                      androidPauseSync.find("return SynchronizeLifecyclePauseOnOwnerThreadLocked();") != std::string::npos &&
                      androidBridgeSource.find(
                          "rtFrameEvidence.SetPaused(measurementPaused)") !=
                          std::string::npos &&
                      androidBridgeSource.find(
                          "seeds.sceneEpoch = 1u;") != std::string::npos &&
                      androidBridgeSource.find(
                          "seeds.measurementGeneration = 1u;") != std::string::npos &&
                      androidBridgeSource.find(
                          "PreserveRtEvidenceSeeds(context.rtFrameEvidence.SeedsByValue())") !=
                          std::string::npos &&
                      !androidCapture.empty() &&
                      androidCapture.find("RtLifecycleEvent::CheckpointChange") !=
                          std::string::npos &&
                      androidCapture.find("SetPaused") == std::string::npos,
                      "Android measurement pause must publish only after owner acknowledgement, exclude frozen captures, and preserve a valid monotonic evidence seed floor");
        ok &= Require(
                      CountOccurrences(
                          androidBridgeSource,
                          "horde::telemetry::RtStage::SimulationStep") == 8u &&
                      CountOccurrences(
                          windowsSource,
                          "horde::telemetry::RtStage::SimulationStep") == 1u,
                      "every in-frame StepFixed/AdvanceFrame path must have exactly one simulation-step scope");
        const auto resourceResetOrdered = [](const std::string& source,
                                             const std::string_view beginMarker,
                                             const std::string_view endMarker,
                                             const std::string_view resourceAction = "rtScene.Destroy",
                                             const bool transactionalOutput = false) {
            const std::size_t begin = source.find(beginMarker);
            const std::size_t end = source.find(endMarker, begin);
            if (begin == std::string::npos || end == std::string::npos)
            {
                return false;
            }
            const std::string_view body(source.data() + begin, end - begin);
            const std::size_t complete = body.find(
                "CompleteRtEvidenceAfterDeviceIdle");
            const std::size_t recreate = body.find(
                "rtFrameEvidence.Recreate", complete);
            const std::size_t timerReset = body.find(
                "gpuFrameTimer.ResetAfterDeviceIdle", recreate);
            const std::size_t sceneDestroy = body.find(
                resourceAction, transactionalOutput ? complete : timerReset);
            return complete != std::string_view::npos &&
                   recreate != std::string_view::npos &&
                   timerReset != std::string_view::npos &&
                   sceneDestroy != std::string_view::npos &&
                   (transactionalOutput
                       ? complete < sceneDestroy && sceneDestroy < recreate && recreate < timerReset
                       : complete < recreate && recreate < timerReset && timerReset < sceneDestroy);
        };
        constexpr std::string_view windowsOutputRelease = "bool ReleaseSwapchainOutputResources(";
        constexpr std::string_view windowsOutputReleaseEnd = "VkExtent2D ScaledRenderExtent(";
        const std::size_t releaseBegin = windowsSource.find(windowsOutputRelease);
        const std::size_t releaseEnd = windowsSource.find(windowsOutputReleaseEnd, releaseBegin);
        const std::string_view releaseBody = releaseEnd != std::string::npos
            ? std::string_view(windowsSource).substr(releaseBegin, releaseEnd - releaseBegin) : std::string_view{};
        ok &= Require(resourceResetOrdered(windowsSource, windowsOutputRelease, windowsOutputReleaseEnd,
                                          "vkFreeCommandBuffers") &&
                      releaseBody.find("rtScene.Destroy") == std::string_view::npos &&
                      releaseBody.find("vkDestroyCommandPool") == std::string_view::npos &&
                      releaseBody.find("InvalidateWorldZoneReadiness") == std::string_view::npos,
                      "Windows output retirement must complete owned work and reset the epoch before freeing swapchain buffers while retaining the active world and command pool");
        ok &= Require(resourceResetOrdered(androidBridgeSource, "bool ReleaseSwapchainResources(",
                                          "void RefreshGpuTimingTelemetry("),
                      "Android swapchain retirement must complete owned work, invalidate the epoch, then reset timer/scene resources");
        const std::size_t windowsResizeBegin = windowsSource.find("bool ApplyPendingOutputResize(");
        const std::size_t windowsResizeEnd = windowsSource.find("bool RenderFrame(", windowsResizeBegin);
        const bool windowsResizeMarkersValid = windowsResizeBegin != std::string::npos &&
            windowsResizeEnd != std::string::npos && windowsResizeEnd > windowsResizeBegin;
        const std::string windowsResizeBody = windowsResizeMarkersValid
            ? windowsSource.substr(windowsResizeBegin, windowsResizeEnd - windowsResizeBegin) : std::string{};
        const std::size_t windowsMainBegin = windowsSource.find("int RunDiagnosticSwapchainWindow(");
        const std::size_t windowsMainEnd = windowsSource.find("int ScaleForDpi(", windowsMainBegin);
        const bool windowsMainMarkersValid = windowsMainBegin != std::string::npos &&
            windowsMainEnd != std::string::npos && windowsMainEnd > windowsMainBegin;
        const std::string windowsMainBody = windowsMainMarkersValid
            ? windowsSource.substr(windowsMainBegin, windowsMainEnd - windowsMainBegin) : std::string{};
        const std::size_t windowsResizeCall = windowsMainBody.find(
            "if (!ApplyPendingOutputResize(context, capabilities, timingSamples))");
        const std::size_t windowsNextFrame = windowsMainBody.find(
            "const bool frameRendered = RenderFrame(context, clearColor, rtFramePresented);", windowsResizeCall);
        ok &= Require(
                      windowsResizeMarkersValid && windowsMainMarkersValid &&
                      windowsResizeCall != std::string::npos && windowsNextFrame != std::string::npos &&
                      windowsResizeCall < windowsNextFrame &&
                      windowsResizeBody.find("if (context.renderScaleDirty && context.useRtPath)") != std::string::npos &&
                      windowsResizeBody.find("RtResourceResetReason::RenderScaleChange") != std::string::npos &&
                      windowsResizeBody.find("context.renderScale = context.appliedRenderScale;") != std::string::npos &&
                      windowsResizeBody.find("context.graphicsBeforeApply.waterQuality") != std::string::npos &&
                      windowsResizeBody.find("context.fireDetail = context.graphicsBeforeApply.fireDetail;") != std::string::npos &&
                      windowsResizeBody.find("context.graphicsPreviewFrameCap = context.graphicsBeforeApply.previewFrameCap;") != std::string::npos &&
                      windowsResizeBody.find("auto failure = GraphicsSnapshot(context, *context.graphicsCommand);") != std::string::npos &&
                      windowsResizeBody.find("failure.reasons = horde::graphics::GraphicsReason::ResourceFailure;") != std::string::npos &&
                      windowsResizeBody.find("Acknowledge(failure, false)") != std::string::npos &&
                      windowsResizeBody.find("context.graphicsCommand.reset();") != std::string::npos &&
                      windowsResizeBody.find("rtScene.Destroy") == std::string::npos &&
                      windowsResizeBody.find("InitialiseRtSceneForSwapchain") == std::string::npos &&
                      resourceResetOrdered(
                          windowsSource,
                          "bool ApplyPendingOutputResize(",
                          "bool RenderFrame(",
                          "rtScene.ResizeOutputAfterDeviceIdle") &&
                      resourceResetOrdered(
                          androidBridgeSource,
                          "if (context.useRtPath && std::abs(requestedRenderScale",
                          "const auto frameStart = std::chrono::steady_clock::now();",
                          "rtScene.ResizeOutputAfterDeviceIdle", true),
                      "render-scale transactions must complete owned work and order output/observer/timer reset around successful application");
        const std::size_t resizeBegin = androidBridgeSource.find(
            "if (context.useRtPath && std::abs(requestedRenderScale");
        const std::size_t resizeEnd = androidBridgeSource.find(
            "const auto frameStart = std::chrono::steady_clock::now();", resizeBegin);
        const bool resizeMarkersValid = resizeBegin != std::string::npos &&
                                        resizeEnd != std::string::npos && resizeEnd > resizeBegin;
        const std::string resizeBody = resizeMarkersValid
            ? androidBridgeSource.substr(resizeBegin, resizeEnd - resizeBegin) : std::string{};
        ok &= Require(resizeMarkersValid &&
                      resizeBody.find("rtScene.Destroy") == std::string::npos &&
                      resizeBody.find("InitialiseRtSceneForSwapchain") == std::string::npos &&
                      resizeBody.find("if (!CompleteRtEvidenceAfterDeviceIdle(context, idleResult))") != std::string::npos &&
                      resizeBody.find("if (applied)") < resizeBody.find("gpuFrameTimer.ResetAfterDeviceIdle") &&
                      resizeBody.find("if (applied)") < resizeBody.find("capturePresentedFrames = 0u") &&
                      resizeBody.find("GraphicsReason::ResourceFailure") != std::string::npos &&
                      resizeBody.find("gRequestedGraphics.requested = context.graphicsSettings") != std::string::npos &&
                      resizeBody.find("capturePresentedFrames = 0u") != std::string::npos &&
                      androidBridgeSource.find("vkResetCommandBuffer(context.commandBuffers[imageIndex]") != std::string::npos,
                      "Android scale-only resize must preserve the scene and reset commands after completed GPU work");
        const auto androidConfirmBegin = androidBridgeSource.find(
            "Java_com_samfa12_hordelanternrt_ProbeBridge_confirmGraphicsSettings(");
        const auto androidConfirmEnd = androidBridgeSource.find("\n}", androidConfirmBegin);
        const std::string androidConfirm = androidConfirmBegin != std::string::npos &&
                androidConfirmEnd != std::string::npos
            ? androidBridgeSource.substr(androidConfirmBegin, androidConfirmEnd - androidConfirmBegin)
            : std::string{};
        ok &= Require(
            androidBridgeSource.find("const bool currentOutputPresented = rtFramePresented && !resourceRecreated;") != std::string::npos &&
            androidBridgeSource.find("if (resourceRecreated) PublishGraphicsApplied(gSwapchainContext, true, false);") != std::string::npos &&
            androidBridgeSource.find("if (currentOutputPresented) PublishGraphicsApplied(gSwapchainContext, true, true);") != std::string::npos &&
            androidBridgeSource.find("CaptureConsentedPlaytestFrameOnRenderOwner(gSwapchainContext, currentOutputPresented, measurementPaused)") != std::string::npos &&
            !androidConfirm.empty() &&
            androidConfirm.find("std::lock_guard lock(gGraphicsMutex);") <
                androidConfirm.find("gSurfaceSessions.State(static_cast<std::uint64_t>(generation)) != 1") &&
            androidConfirm.find("gSurfaceSessions.State(static_cast<std::uint64_t>(generation)) != 1") <
                androidConfirm.find("gGraphicsEdit->Confirm()"),
            "Android must acknowledge a replacement output only after its own presentation and reject confirmation for an inactive surface under the graphics lock");
        const auto androidFunctionSource = [&androidBridgeSource](const std::string_view name)
        {
            const auto begin = androidBridgeSource.find(name);
            const auto end = androidBridgeSource.find("\n}", begin);
            return begin != std::string::npos && end != std::string::npos
                ? androidBridgeSource.substr(begin, end - begin) : std::string{};
        };
        const auto androidPerformanceGetter = androidFunctionSource(
            "Java_com_samfa12_hordelanternrt_ProbeBridge_getGraphicsPreviewPerformance(");
        const auto androidSurfaceStart = androidFunctionSource(
            "Java_com_samfa12_hordelanternrt_ProbeBridge_startDiagnosticSurface(");
        const auto androidRenderLoop = androidFunctionSource("void SwapchainRenderLoop()");
        ok &= Require(!androidPerformanceGetter.empty() && !androidSurfaceStart.empty() && !androidRenderLoop.empty() &&
            androidPerformanceGetter.find("std::lock_guard lock(gGraphicsMutex);") <
                androidPerformanceGetter.find("gPreviewPerformanceGeneration == 0u") &&
            androidPerformanceGetter.find("gPreviewPerformanceGeneration != gAppliedGraphics.lifecycleGeneration") != std::string::npos &&
            androidPerformanceGetter.find("gPreviewPerformanceGeneration != gPreviewControls.generation") != std::string::npos &&
            androidPerformanceGetter.find("!gSurfaceSessions.IsCurrent(gPreviewPerformanceGeneration)") <
                androidPerformanceGetter.find("return env->NewDoubleArray(0)") &&
            androidPerformanceGetter.find("return env->NewDoubleArray(0)") <
                androidPerformanceGetter.find("const auto& a = gPreviewPerformance") &&
            androidSurfaceStart.find("gSurfaceSessions.Start(") < androidSurfaceStart.find("std::lock_guard lock(gGraphicsMutex);") &&
            androidSurfaceStart.find("std::lock_guard lock(gGraphicsMutex);") < androidSurfaceStart.find("gPreviewPerformance = {};") &&
            androidSurfaceStart.find("gPreviewPerformanceGeneration = 0u;") != std::string::npos &&
            androidRenderLoop.find("std::lock_guard lock(gGraphicsMutex);\n                if (gSurfaceSessions.IsCurrent(gSwapchainContext.surfaceGeneration))") != std::string::npos &&
            androidRenderLoop.find("if (gSurfaceSessions.IsCurrent(gSwapchainContext.surfaceGeneration))") <
                androidRenderLoop.find("gPreviewPerformance = gSwapchainContext.previewPerformance.Snapshot();") &&
            androidRenderLoop.find("gPreviewPerformanceGeneration = gSwapchainContext.surfaceGeneration;") != std::string::npos,
            "Android preview telemetry must be published and read under the graphics lock with a live matching surface generation, and clear on each new surface request");
        ok &= Require(pendulumSource.find("torsionAngularAcceleration") != std::string::npos &&
                      pendulumSource.find("SignedYawDelta") != std::string::npos &&
                      pendulumSource.find("kHandBasisTeleportRadians") != std::string::npos &&
                      pendulumSource.find("snapshot_.torsionAngleRadians") != std::string::npos,
                      "shared fixed-step lantern physics must include bounded hand-basis-driven torsion");
        ok &= Require(windowsSource.find("FindDevelopmentCheckpoint(ctx.developmentCheckpoint)") !=
                          std::string::npos &&
                      windowsSource.find("development->usesGlassFixture") != std::string::npos,
                      "all bounded glass development checkpoints must enable the same imported fixture route");
        ok &= Require(windowsSource.find("frozenDevelopmentCheckpoint") != std::string::npos &&
                      windowsSource.find("!ctx.developmentCheckpoint.empty()") != std::string::npos,
                      "Windows capture polling must preserve exact imported/frozen reward motion state");
        ok &= Require(windowsSource.find("WaterQuality::High") != std::string::npos &&
                      windowsSource.find("context.waterQuality = horde::vulkan::raytracing::WaterQuality::High") !=
                          std::string::npos &&
                      androidSource.find("WATER_QUALITY_MOBILE = 1") != std::string::npos &&
                      androidSource.find("GraphicsPreferences.confirmed(preferences)") != std::string::npos &&
                      androidGraphicsPreferencesSource.find("integer(prefs, \"water_quality\", 1)") != std::string::npos &&
                      androidGraphicsPreferencesSource.find("baseline() { return new Values(75, 1, 0, 30); }") != std::string::npos,
                      "platform water-quality defaults changed (Windows/capture High, Android Mobile)");
        ok &= Require(androidBridgeSource.find("else if (!worldCommandsDeferred && context.routeReplayActive)") !=
                          std::string::npos &&
                      androidBridgeSource.find("context.routeReplayActive && !simulationPaused") ==
                          std::string::npos,
                      "authoritative Android route replay must not freeze behind menu/death pause state");
        ok &= Require(androidBridgeSource.find(
                          "PlayerRenderRouteForCheckpoint(") !=
                          std::string::npos &&
                      androidBridgeSource.find(
                          "kProductionPlayerRenderRoute") !=
                          std::string::npos &&
                      androidBridgeSource.find("PrivateRevivalApplicationConfig()") != std::string::npos &&
                      ReadTextFile(root / "src/gameplay/simulation/PrivateRevivalApplication.h").find("auto config=ProductionGameSimulationConfig();") != std::string::npos,
                      "Android gameplay/reward/glass must use the accepted production route and shared anatomical profile");
        const auto androidRouteReset=androidFunctionSource(
            "Java_com_samfa12_hordelanternrt_ProbeBridge_requestRouteReset(");
        const auto androidRenderFrame=androidFunctionSource("bool RenderFrame(SwapchainContext& context,");
        ok &= Require(androidBridgeSource.find("AndroidRtLabState gRtLabState;") != std::string::npos &&
                      HasCoherentAndroidTuning(androidRenderFrame,androidRouteReset),
                      "Android renderer must consume exactly one mutex-protected RT tuning snapshot and reset it with the route");
        const auto rejectTuningMutation=[&](const std::string_view before,const std::string_view after) {
            auto source=androidRenderFrame;const auto offset=source.find(before);
            if(offset==std::string::npos)return false;
            source.replace(offset,before.size(),after);
            return !HasCoherentAndroidTuning(source,androidRouteReset);
        };
        ok &= Require(rejectTuningMutation(": gRtLabState.Snapshot();",": horde::vulkan::raytracing::RtSceneTuning{};"),
                      "tuning contract must reject live frames losing the Lab snapshot");
        ok &= Require(rejectTuningMutation("? horde::vulkan::raytracing::RtSceneTuning{} :","? gRtLabState.Snapshot() :"),
                      "tuning contract must reject surveys consuming mutable Lab settings");
        ok &= Require(!HasCoherentAndroidTuning(androidRenderFrame+"\ngRtLabState.Snapshot();",androidRouteReset),
                      "tuning contract must reject a second owner-frame snapshot");
        auto missingRouteReset=androidRouteReset;
        const auto resetCall=missingRouteReset.find("gRtLabState.Reset();");
        if(resetCall!=std::string::npos)missingRouteReset.erase(resetCall,std::string_view("gRtLabState.Reset();").size());
        ok &= Require(resetCall!=std::string::npos && !HasCoherentAndroidTuning(androidRenderFrame,missingRouteReset),
                      "tuning contract must reject missing route reset even when other JNI resets remain");
        ok &= Require(androidBridgeSource.find("gRtLabState.SetFire(") != std::string::npos &&
                      androidJavaBridgeSource.find("setRtFireTuning") != std::string::npos &&
                      androidSource.find("publishRtFireTuning()") != std::string::npos &&
                      androidSource.find("rtFireStrengthPercent") != std::string::npos &&
                      androidSource.find("rtFireTurbulencePercent") != std::string::npos &&
                      androidSource.find("rtFireSmokePercent") != std::string::npos,
                      "Android RT Lab must expose authored-default strength, turbulence, and smoke controls");
        ok &= Require(androidBridgeSource.find("gRtLabState.SetGlass(") != std::string::npos &&
                      androidJavaBridgeSource.find("setRtGlassTuning") != std::string::npos &&
                      androidSource.find("publishRtGlassTuning()") != std::string::npos &&
                      androidSource.find("rtGlassTransmissionPercent") != std::string::npos &&
                      androidSource.find("rtGlassIorHundredths") != std::string::npos &&
                      androidSource.find("rtGlassRoughnessPercent") != std::string::npos,
                      "Android RT Lab must expose generic fixture visibility, transmission, IOR, and roughness controls");
        ok &= Require(windowsSource.find("kRtLabFireStrengthSliderId") != std::string::npos &&
                      windowsSource.find("kRtLabFireTurbulenceSliderId") != std::string::npos &&
                      windowsSource.find("kRtLabFireSmokeSliderId") != std::string::npos &&
                      windowsSource.find("tuning.fireStrengthScale") != std::string::npos &&
                      windowsSource.find("tuning.fireTurbulenceScale") != std::string::npos &&
                      windowsSource.find("tuning.fireSmokeScale") != std::string::npos,
                      "Windows RT Lab must expose authored-default strength, turbulence, and smoke controls");
        ok &= Require(windowsSource.find("kRtLabGlassVisibilitySliderId") != std::string::npos &&
                      windowsSource.find("kRtLabGlassTransmissionSliderId") != std::string::npos &&
                      windowsSource.find("kRtLabGlassIorSliderId") != std::string::npos &&
                      windowsSource.find("kRtLabGlassRoughnessSliderId") != std::string::npos &&
                      windowsSource.find("tuning.glassTransmission") != std::string::npos &&
                      windowsSource.find("tuning.glassIor") != std::string::npos &&
                      windowsSource.find("tuning.glassRoughness") != std::string::npos,
                      "Windows RT Lab must expose bounded reusable dielectric controls");
        const std::size_t androidLabBegin = androidSource.find("private void showRtLab()");
        const std::size_t androidLabEnd = androidSource.find("private LinearLayout createRtLabPanel()", androidLabBegin);
        const std::string androidLab = androidLabBegin != std::string::npos &&
                androidLabEnd != std::string::npos
            ? androidSource.substr(androidLabBegin, androidLabEnd - androidLabBegin)
            : std::string{};
        const auto androidGeneralResetBegin = androidSource.find(
            "getString(R.string.reset_non_graphics), () -> {");
        const auto androidGeneralResetEnd = androidSource.find("showSettings();", androidGeneralResetBegin);
        const std::string androidGeneralReset = androidGeneralResetBegin != std::string::npos &&
                androidGeneralResetEnd != std::string::npos
            ? androidSource.substr(androidGeneralResetBegin, androidGeneralResetEnd - androidGeneralResetBegin)
            : std::string{};
        ok &= Require(androidSource.find("PREF_RT_LAB_UNLOCKED = \"rt_lab_unlocked\"") != std::string::npos &&
                      androidSource.find(".putBoolean(PREF_RT_LAB_UNLOCKED, true)") != std::string::npos &&
                      !androidGeneralReset.empty() && androidGeneralReset.find(".clear()") == std::string::npos &&
                      androidGeneralReset.find("PREF_RT_LAB_UNLOCKED") == std::string::npos &&
                      androidGeneralReset.find(".putInt(PREF_MUSIC_VOLUME, 70)") != std::string::npos &&
                      androidGeneralReset.find(".putBoolean(\"haptics_enabled\", true)") != std::string::npos &&
                      androidSource.find("ProbeBridge.isRtLabUnlockEligible()") != std::string::npos &&
                      androidSource.find("handler.postDelayed(this, 250L)") != std::string::npos &&
                      androidSource.find("slider.setMinimumHeight(dp(48))") != std::string::npos &&
                      androidSource.find("button.setSingleLine(true)") != std::string::npos &&
                      androidSource.find("button.setAutoSizeTextTypeUniformWithConfiguration(") !=
                          std::string::npos &&
                      androidSource.find("row.setOrientation(LinearLayout.VERTICAL)") !=
                          std::string::npos &&
                      androidSource.find("LinearLayout.LayoutParams.MATCH_PARENT, dp(48)") !=
                          std::string::npos &&
                      androidLab.find("setGameplayPaused(true)") != std::string::npos &&
                      androidSource.find("private void setGameplayPaused(boolean paused)") != std::string::npos &&
                      androidSource.find("ProbeBridge.setSimulationPaused(paused)") != std::string::npos,
                      "Android RT Lab must preserve progress through settings reset and expose a live paused 48dp panel");
        const std::size_t androidShowEndingBegin =
            androidSource.find("private void showEndingOverlay()");
        const std::size_t androidShowEndingEnd =
            androidSource.find("private boolean persistRtLabUnlockIfEligible()", androidShowEndingBegin);
        const std::string androidShowEnding =
            androidShowEndingBegin != std::string::npos && androidShowEndingEnd != std::string::npos
                ? androidSource.substr(androidShowEndingBegin,
                                       androidShowEndingEnd - androidShowEndingBegin)
                : std::string{};
        ok &= Require(!androidShowEnding.empty() &&
                      androidShowEnding.find("rtLabVisible") != std::string::npos,
                      "Android finale polling must not replace an open RT Lab with the ending overlay");
        ok &= Require(androidJavaBridgeSource.find("requestInteract") != std::string::npos &&
                      androidJavaBridgeSource.find("requestToggleHeldLightPose") != std::string::npos &&
                      androidBridgeSource.find("commands.interact") != std::string::npos &&
                      androidBridgeSource.find("commands.toggleHeldLightPose") != std::string::npos &&
                      androidSource.find("ProbeBridge.requestInteract()") != std::string::npos &&
                      androidSource.find("ProbeBridge.requestToggleHeldLightPose()") != std::string::npos,
                      "Android interaction controls must publish independent monotonic JNI commands");
        ok &= Require(androidLayoutSource.find("@+id/interact_button") != std::string::npos &&
                      androidLayoutSource.find("@+id/toggle_held_light_pose_button") != std::string::npos &&
                      androidLayoutSource.find("android:autoSizeMinTextSize=\"9sp\"") != std::string::npos &&
                      androidLayoutSource.find("android:layout_width=\"128dp\"") != std::string::npos &&
                      androidLayoutSource.find("android:maxLines=\"1\"") != std::string::npos,
                      "contextual Android controls must retain compact enlarged-font-safe sizing");
        ok &= Require(androidLayoutTestSource.find("maximumFont.fontScale = 2.0f") != std::string::npos &&
                      androidLayoutTestSource.find("@GraphicsMode(GraphicsMode.Mode.NATIVE)") != std::string::npos &&
                      androidLayoutTestSource.find("root.draw(new Canvas(rendered))") != std::string::npos &&
                      androidLayoutTestSource.find("Rect.intersects") != std::string::npos,
                      "maximum-font contextual controls require a native-graphics rendered layout assertion, not source inspection alone");
        const std::size_t androidOpenRtLabBegin = androidSource.find("private void openRtLab(");
        const std::size_t androidOpenRtLabEnd = androidSource.find("private void showRtLab(", androidOpenRtLabBegin);
        const std::size_t androidCloseRtLabBegin = androidSource.find("private void closeRtLab(");
        const std::size_t androidCloseRtLabEnd = androidSource.find("private String rtLightGroupName(", androidCloseRtLabBegin);
        const std::string androidOpenRtLab =
            androidOpenRtLabBegin != std::string::npos && androidOpenRtLabEnd != std::string::npos
                ? androidSource.substr(androidOpenRtLabBegin, androidOpenRtLabEnd - androidOpenRtLabBegin)
                : std::string{};
        const std::string androidCloseRtLab =
            androidCloseRtLabBegin != std::string::npos && androidCloseRtLabEnd != std::string::npos
                ? androidSource.substr(androidCloseRtLabBegin, androidCloseRtLabEnd - androidCloseRtLabBegin)
                : std::string{};
        ok &= Require(!androidOpenRtLab.empty() && !androidCloseRtLab.empty() &&
                      androidOpenRtLab.find("playSound(") == std::string::npos &&
                      androidCloseRtLab.find("playSound(") == std::string::npos,
                      "Android RT Lab open/back interactions must remain silent without changing ordinary menu audio");
        ok &= Require(androidJavaBridgeSource.find("setRtSceneTuning") != std::string::npos &&
                      androidJavaBridgeSource.find("setRtLightTuning") != std::string::npos &&
                      androidJavaBridgeSource.find("setRtWorkloadPreset") != std::string::npos &&
                      androidJavaBridgeSource.find("resetRtSceneTuning") != std::string::npos &&
                      androidJavaBridgeSource.find("getRtGpuFrameTimeMilliseconds") != std::string::npos &&
                      androidJavaBridgeSource.find("getRtGpuSampleCount") != std::string::npos &&
                      androidJavaBridgeSource.find("getCurrentRenderScalePercent") != std::string::npos &&
                      androidJavaBridgeSource.find("getCurrentWaterQuality") != std::string::npos,
                      "ProbeBridge does not expose the typed RT Lab tuning and telemetry API");
        const auto scopedWindowPrecedesLaunch = [&](const char* functionName) {
            const auto function = androidValidationSource.find(functionName);
            const auto window = androidValidationSource.find("Start-ScopedLogWindow", function);
            const auto launch = androidValidationSource.find("Invoke-AdbText", function);
            return function != std::string::npos && window != std::string::npos &&
                   launch != std::string::npos && window < launch;
        };
        ok &= Require(androidValidationSource.find("[switch]$RtLabWorkloadComparison") != std::string::npos &&
                      androidValidationSource.find("@('lantern-drop', 'skylight', 'finale-roof')") !=
                          std::string::npos &&
                      androidValidationSource.find("horde.debug.rt_workload") != std::string::npos &&
                      androidValidationSource.find("@{ name = 'lean'; workload = 0 }") !=
                          std::string::npos &&
                      androidValidationSource.find("rt_lab_profile") != std::string::npos &&
                      androidValidationSource.find("function New-ScopedLogcatArguments") != std::string::npos &&
                      androidValidationSource.find("'-T', $StartTimestamp") != std::string::npos &&
                      androidValidationSource.find("\"--pid=$ProcessId\"") != std::string::npos &&
                      androidValidationSource.find("@('shell', 'pidof', $packageName)") != std::string::npos &&
                      androidValidationSource.find("Get-ScopedLogcat -WholeRun") != std::string::npos &&
                      scopedWindowPrecedesLaunch("function Send-AutomationIntent") &&
                      scopedWindowPrecedesLaunch("function Start-AutomationSession") &&
                      androidValidationSource.find("\"logcat\", \"-c\"") == std::string::npos &&
                      androidValidationSource.find("'logcat', '-c'") == std::string::npos &&
                      androidValidationSource.find(
                          "[math]::Abs(([double]$state.renderScale * 100.0) - [double]$RequestedScale)") !=
                          std::string::npos &&
                      androidValidationSource.find(
                          "[int]$state.waterQuality -ne $rtLabExpectedWaterQuality") !=
                          std::string::npos &&
                      androidBridgeSource.find("\\\"waterQuality\\\":") != std::string::npos &&
                      androidBridgeSource.find("\\\"rtLab\\\":") != std::string::npos,
                      "Android validation must use fresh device-time/app-PID scoped logs without global clearing and reject matched RT Lab evidence when scale or water quality drifts");

        CharacterRenderSlot slot;
        std::string diagnostic;
        ok &= Require(slot.LoadAssets(
                          (root / "assets/models/enemies/meshy/skeleton_biped_merged_animations_v01.glb").string(),
                          (root / "assets/models/enemies/meshy/lich_placeholder_merged_animations_v01.glb").string(),
                          diagnostic),
                      diagnostic.c_str());
        ok &= Require(slot.PrepareInitialGeometry(diagnostic), diagnostic.c_str());
        {
            // Exercise the optional loader seam using only original clips.
            // CPU-backed coherent uploads/cache checks are not Vulkan presentation.
            const auto skeletonPath=(root / "assets/models/enemies/meshy/skeleton_biped_merged_animations_v01.glb").string();
            const auto lichPath=(root / "assets/models/enemies/meshy/lich_placeholder_merged_animations_v01.glb").string();
            const auto ordinaryBindings=horde::scene::SkeletonCombatClipSet().clips;
            const auto sameSkin=[](const auto& a,const auto& b) {
                return !a.empty() && a.size()==b.size() &&
                    std::memcmp(a.data(),b.data(),a.size()*sizeof(horde::scene::SkinnedRtVertex))==0;
            };
            CharacterRenderSlot explicitFour;
            ok &= Require(explicitFour.LoadAssets(skeletonPath,lichPath,diagnostic,false,ordinaryBindings) &&
                          explicitFour.PrepareInitialGeometry(diagnostic) &&
                          Near(explicitFour.SkeletonDeadClipDuration(),slot.SkeletonDeadClipDuration()) &&
                          sameSkin(explicitFour.SkeletonVertices(0),slot.SkeletonVertices(0)) &&
                          sameSkin(explicitFour.SkeletonVertices(1),slot.SkeletonVertices(1)) &&
                          explicitFour.LichVertices().size()==slot.LichVertices().size() &&
                          !slot.LichVertices().empty() &&
                          std::memcmp(explicitFour.LichVertices().data(),slot.LichVertices().data(),
                              slot.LichVertices().size()*sizeof(horde::scene::TexturedSkinnedRtVertex))==0,
                          "explicit ordinary four bindings must preserve default initial skeleton and lich output");
            const auto bind=[](CharacterRenderSlot& owner,std::vector<std::byte>& memory) {
                memory.resize(owner.SkeletonVertices(0).size()*sizeof(horde::scene::SkinnedRtVertex));
                auto& buffer=owner.SkeletonGpu(0).vertices;
                buffer.memory=(VkDeviceMemory)1; buffer.size=memory.size(); buffer.mappedWriteData=memory.data();
            };
            std::vector<std::byte> defaultMemory,explicitMemory;
            bind(slot,defaultMemory); bind(explicitFour,explicitMemory);
            RtGpuResources resources;
            EnemyRosterSnapshot originalRoster;
            originalRoster.selectedEnemy=EnemyKind::Skeleton;
            originalRoster.renderedEnemyCount=1u; originalRoster.renderedEnemies[0]=EnemyKind::Skeleton;
            LichSnapshot dormant; dormant.phase=LichPhase::Dormant;
            std::array<horde::gameplay::simulation::SkeletonEnemySnapshot,2> actors{};
            actors[0].id=horde::gameplay::simulation::EntityId::SkeletonA;
            struct OrdinarySample { EnemyAnimation animation; EnemyCombatAction action; float time; };
            const std::array<OrdinarySample,4> samples{{
                {EnemyAnimation::Idle,EnemyCombatAction::Locomotion,.21f},
                {EnemyAnimation::Walking,EnemyCombatAction::Locomotion,.42f},
                {EnemyAnimation::Attack,EnemyCombatAction::AttackWindup,.35f},
                {EnemyAnimation::Dead,EnemyCombatAction::Dead,.70f},
            }};
            for(const auto& sample:samples) {
                actors[0].animation=sample.animation; actors[0].action=sample.action;
                actors[0].animationTime=actors[0].actionTime=sample.time;
                actors[0].dead=sample.action==EnemyCombatAction::Dead;
                actors[0].health=actors[0].dead?0:1;
                ok &= Require(slot.PrepareFrame(actors,1u,originalRoster,dormant,resources,diagnostic) &&
                              explicitFour.PrepareFrame(actors,1u,originalRoster,dormant,resources,diagnostic) &&
                              sameSkin(slot.SkeletonVertices(0),explicitFour.SkeletonVertices(0)) &&
                              defaultMemory==explicitMemory && explicitFour.SkeletonPoseBucketCount()==1u,
                              "explicit four-binding native skins/uploads must be byte-identical for every ordinary clip");
                slot.NotifyFrameSubmitted(); explicitFour.NotifyFrameSubmitted();
            }
            slot.SkeletonGpu(0).vertices={}; explicitFour.SkeletonGpu(0).vertices={};
            ok &= Require(slot.PrepareInitialGeometry(diagnostic),diagnostic.c_str());

            std::array<horde::scene::SkinnedClipBinding,5> extraBindings{};
            std::copy(ordinaryBindings.begin(),ordinaryBindings.end(),extraBindings.begin());
            extraBindings[4]={"Idle_5",true,false}; // Existing optional slot, not a new capacity or candidate asset.
            CharacterRenderSlot extra;
            ok &= Require(extra.LoadAssets(skeletonPath,lichPath,diagnostic,true,extraBindings) &&
                          extra.PrepareInitialGeometry(diagnostic),diagnostic.c_str());
            const auto plainIdle=extra.SkeletonVertices(0);
            std::vector<std::byte> extraMemory; bind(extra,extraMemory);
            actors[0].animation=EnemyAnimation::Dead; actors[0].action=EnemyCombatAction::Dead;
            actors[0].dead=true; actors[0].health=0; actors[0].animationTime=.70f;
            SkeletonPoseBlendRequests extraBlend{};
            extraBlend[0]=horde::scene::SkinnedClipBlend{horde::scene::SkinnedClip::TurnLeft,0.f,1.f};
            ok &= Require(extra.PrepareFrame(actors,1u,originalRoster,dormant,resources,diagnostic,nullptr,extraBlend) &&
                          sameSkin(extra.SkeletonVertices(0),plainIdle) && extra.SkeletonPoseBucketCount()==1u &&
                          extra.PendingRefit()==CharacterBlasRefit::SkeletonPose0,
                          "mapped optional slot4 must feed a weight-one blend with exact original Idle output in one bucket");
            const auto written=extraMemory; extra.NotifyFrameSubmitted();
            ok &= Require(extra.PrepareFrame(actors,1u,originalRoster,dormant,resources,diagnostic,nullptr,extraBlend) &&
                          extraMemory==written && extra.PendingRefit()==CharacterBlasRefit::None,
                          "submitted optional-slot blend must retain its exact ordinary cache identity without another refit");
            extra.SkeletonGpu(0).vertices={};

            auto badBindings=ordinaryBindings; badBindings[2].name="missing-required-attack";
            CharacterRenderSlot badRequired; diagnostic.clear();
            ok &= Require(!badRequired.LoadAssets(skeletonPath,lichPath,diagnostic,true,badBindings) &&
                          diagnostic.find("missing required clip")!=std::string::npos,
                          "explicit bindings cannot silently omit a named required attack clip");
            CharacterRenderSlot missingDead; diagnostic.clear();
            ok &= Require(!missingDead.LoadAssets(skeletonPath,lichPath,diagnostic,true,
                              std::span<const horde::scene::SkinnedClipBinding>(ordinaryBindings).first(3u)) &&
                          diagnostic.find("Dead clip has no usable duration")!=std::string::npos,
                          "an explicit span missing the required Dead slot must fail rather than admit an incomplete owner");
        }
        {
            // Real native skinning/host upload with CPU-backed coherent memory;
            // no Vulkan submission is claimed by this failed-record regression.
            std::vector<std::byte> memory(slot.LichVertices().size()*sizeof(horde::scene::TexturedSkinnedRtVertex));
            auto& buffer=slot.LichGpu().vertices;
            buffer.memory=(VkDeviceMemory)1;
            buffer.size=memory.size();buffer.mappedWriteData=memory.data();
            RtGpuResources resources;
            LichSnapshot dying;
            dying.phase=LichPhase::Dead;dying.deathAnimationComplete=true;
            dying.animationTime=LichEncounter::kDeathAnimationDuration;dying.deathDissolveProgress=.5f;
            EnemyRosterSnapshot keeperRoster;keeperRoster.selectedEnemy=EnemyKind::Lich;
            ok &= Require(slot.PrepareFrame(skeletons,0u,keeperRoster,dying,resources,diagnostic) &&
                          HasCharacterBlasRefit(slot.PendingRefit(),CharacterBlasRefit::Lich),
                          "dissolved native vertices require a matching BLAS refit");
            const auto written=memory;
            ok &= Require(slot.PrepareFrame(skeletons,0u,keeperRoster,dying,resources,diagnostic) &&
                          memory==written && HasCharacterBlasRefit(slot.PendingRefit(),CharacterBlasRefit::Lich),
                          "abandoned recording must retry an unchanged uploaded pose's refit");
            slot.NotifyFrameSubmitted();
            ok &= Require(slot.PendingRefit()==CharacterBlasRefit::None &&
                          slot.PrepareFrame(skeletons,0u,keeperRoster,dying,resources,diagnostic) &&
                          slot.PendingRefit()==CharacterBlasRefit::None,
                          "submitted frozen pose must not redundantly refit");
            std::fill(memory.begin(),memory.end(),std::byte{0x7f});
            slot.InvalidateLichPose();
            ok &= Require(slot.PrepareFrame(skeletons,0u,keeperRoster,dying,resources,diagnostic) &&
                          memory==written && HasCharacterBlasRefit(slot.PendingRefit(),CharacterBlasRefit::Lich),
                          "restored storage must receive the exact fresh skin even at unchanged clip/time");
            buffer={};
            // Restore this fixture's neutral CPU pose for the later staff tests.
            ok &= Require(slot.PrepareInitialGeometry(diagnostic),diagnostic.c_str());
        }
        EnemyRosterSnapshot spareCapacityRoster;
        spareCapacityRoster.renderedEnemyCapacity = 8u;
        spareCapacityRoster.renderedEnemyCount = 1u;
        spareCapacityRoster.selectedEnemy = EnemyKind::Skeleton;
        spareCapacityRoster.renderedEnemies[0] = EnemyKind::Skeleton;
        EnemyRosterSnapshot keeperRoster;
        keeperRoster.renderedEnemyCapacity = 1u;
        keeperRoster.renderedEnemyCount = 1u;
        keeperRoster.selectedEnemy = EnemyKind::Lich;
        keeperRoster.renderedEnemies[0] = EnemyKind::Lich;
        LichSnapshot castSnapshot;
        castSnapshot.readableCastPresentation = true;
        castSnapshot.phase = LichPhase::Charging;
        castSnapshot.phaseTime = 0.0f;
        const auto earlyCast = EvaluateCharacterFramePlan(
            skeletons, 0u, keeperRoster, castSnapshot, slot.SkeletonDeadClipDuration());
        castSnapshot.phaseTime = 0.96f;
        const auto lateCast = EvaluateCharacterFramePlan(
            skeletons, 0u, keeperRoster, castSnapshot, slot.SkeletonDeadClipDuration());
        castSnapshot.phaseTime = 1.20f;
        const auto chargeBoundary = EvaluateCharacterFramePlan(
            skeletons, 0u, keeperRoster, castSnapshot, slot.SkeletonDeadClipDuration());
        castSnapshot.phase = LichPhase::Recovering;
        castSnapshot.phaseTime = 0.0f;
        const auto recoveryBoundary = EvaluateCharacterFramePlan(
            skeletons, 0u, keeperRoster, castSnapshot, slot.SkeletonDeadClipDuration());
        castSnapshot.phaseTime = 0.18f;
        const auto visibleBurstEnd = EvaluateCharacterFramePlan(
            skeletons, 0u, keeperRoster, castSnapshot, slot.SkeletonDeadClipDuration());
        castSnapshot.phaseTime = 0.60f;
        const auto recoveryEnd = EvaluateCharacterFramePlan(
            skeletons, 0u, keeperRoster, castSnapshot, slot.SkeletonDeadClipDuration());
        const bool weightedSelected = horde::gameplay::effects::kKeeperCastPoseStyle ==
            horde::gameplay::effects::KeeperCastPoseStyle::WeightedCandidate;
        const bool selectedDischargeJoin = weightedSelected
            ? Near(recoveryBoundary.lichStaffCastRadians, 0.0f) && visibleBurstEnd.lichStaffCastRadians > 0.0f
            : recoveryBoundary.lichStaffCastRadians > 0.0f && Near(visibleBurstEnd.lichStaffCastRadians, 0.0f);
        ok &= Require(earlyCast.lichStaffLiftRadians < lateCast.lichStaffLiftRadians &&
                      Near(lateCast.lichStaffLiftRadians, chargeBoundary.lichStaffLiftRadians) &&
                      Near(chargeBoundary.lichStaffLiftRadians, recoveryBoundary.lichStaffLiftRadians) &&
                      selectedDischargeJoin &&
                      Near(recoveryEnd.lichStaffLiftRadians, 0.0f) &&
                      Near(recoveryEnd.lichStaffCastRadians, 0.0f),
                      "weighted keeper pose must join discharge continuously and settle after, without extending, the actual visible light burst");
        using horde::gameplay::effects::EvaluateKeeperCastPose;
        using horde::gameplay::effects::KeeperCastPoseStyle;
        LichSnapshot controlSnapshot = castSnapshot;
        controlSnapshot.phase = LichPhase::Charging;
        controlSnapshot.phaseTime = 0.96f;
        const auto existingLift = EvaluateKeeperCastPose(controlSnapshot, KeeperCastPoseStyle::ExistingControl);
        const auto weightedLift = EvaluateKeeperCastPose(controlSnapshot, KeeperCastPoseStyle::WeightedCandidate);
        controlSnapshot.phaseTime = 0.36f;
        const auto weightedBrace = EvaluateKeeperCastPose(controlSnapshot, KeeperCastPoseStyle::WeightedCandidate);
        controlSnapshot.phase = LichPhase::Recovering;
        controlSnapshot.phaseTime = 0.0f;
        const auto existingRelease = EvaluateKeeperCastPose(controlSnapshot, KeeperCastPoseStyle::ExistingControl);
        controlSnapshot.phaseTime = 0.18f;
        const auto existingSettled = EvaluateKeeperCastPose(controlSnapshot, KeeperCastPoseStyle::ExistingControl);
        controlSnapshot.phaseTime = 0.10f;
        const auto weightedRelease = EvaluateKeeperCastPose(controlSnapshot, KeeperCastPoseStyle::WeightedCandidate);
        controlSnapshot.phaseTime = 0.35f;
        const auto weightedSettling = EvaluateKeeperCastPose(controlSnapshot, KeeperCastPoseStyle::WeightedCandidate);
        ok &= Require(Near(existingLift.staffLiftRadians, 0.58f) &&
                      Near(existingRelease.staffLiftRadians, 0.58f) &&
                      Near(existingRelease.staffCastRadians, 0.46f) &&
                      existingRelease.upperBodyPitchRadians == 0.0f &&
                      existingSettled.staffLiftRadians == 0.0f && existingSettled.staffCastRadians == 0.0f &&
                      Near(weightedBrace.staffLiftRadians, 0.22f) &&
                      Near(weightedLift.staffLiftRadians, 0.72f) &&
                      Near(weightedRelease.staffCastRadians, 0.50f) &&
                      weightedLift.upperBodyPitchRadians < 0.0f && weightedRelease.upperBodyPitchRadians > 0.0f,
                      "original control curve must remain exact alongside the bounded upper-body brace and release candidate");
        castSnapshot.phase = LichPhase::Dormant;
        const auto castReset = EvaluateCharacterFramePlan(
            skeletons, 0u, keeperRoster, castSnapshot, slot.SkeletonDeadClipDuration());
        castSnapshot.phase = LichPhase::Dead;
        const auto castDeath = EvaluateCharacterFramePlan(
            skeletons, 0u, keeperRoster, castSnapshot, slot.SkeletonDeadClipDuration());
        castSnapshot.phase = LichPhase::Charging;
        castSnapshot.readableCastPresentation = false;
        const auto legacyCast = EvaluateCharacterFramePlan(
            skeletons, 0u, keeperRoster, castSnapshot, slot.SkeletonDeadClipDuration());
        ok &= Require(Near(castReset.lichStaffLiftRadians, 0.0f) &&
                      Near(castDeath.lichStaffLiftRadians, 0.0f) &&
                      Near(legacyCast.lichStaffLiftRadians, 0.0f) &&
                      Near(legacyCast.lichStaffCastRadians, 0.0f),
                      "reset, death, and legacy keeper captures must disable readable cast pose");

        horde::scene::SkinnedMeshAsset castSkin;
        const auto lichPath = (root / "assets/models/enemies/meshy/lich_placeholder_merged_animations_v01.glb").string();
        ok &= Require(castSkin.LoadClips(lichPath, horde::scene::LichPlaceholderClipSet(), diagnostic),
                      diagnostic.c_str());
        std::vector<horde::scene::TexturedSkinnedRtVertex> neutralSkin, liftedSkin, forwardSkin;
        const std::array<horde::scene::SkinnedNodeRotation, 2u> identityPose{{
            {"LeftArm", {{0.0f, 0.0f, 0.0f, 1.0f}}},
            {"LeftForeArm", {{0.0f, 0.0f, 0.0f, 1.0f}}}}};
        const std::array<horde::scene::SkinnedNodeRotation, 2u> liftedPose{{
            {"LeftArm", {{std::sin(-0.58f * 0.5f), 0.0f, 0.0f, std::cos(0.58f * 0.5f)}}},
            {"LeftForeArm", {{std::sin(-0.72f * 0.58f * 0.5f), 0.0f, 0.0f,
                               std::cos(0.72f * 0.58f * 0.5f)}}}}};
        const std::array<horde::scene::SkinnedNodeRotation, 2u> forwardPose{{
            {"LeftArm", {{std::sin((-0.58f - 0.46f) * 0.5f), 0.0f, 0.0f,
                           std::cos((-0.58f - 0.46f) * 0.5f)}}},
            {"LeftForeArm", {{std::sin(-0.72f * 0.58f * 0.5f), 0.0f, 0.0f,
                               std::cos(0.72f * 0.58f * 0.5f)}}}}};
        if (castSkin.IsLoaded())
        {
            ok &= Require(castSkin.SkinTextured(horde::scene::SkinnedClip::Idle, 0.0f,
                                                neutralSkin, diagnostic), diagnostic.c_str());
            ok &= Require(castSkin.SkinTextured(horde::scene::SkinnedClip::Idle, 0.0f,
                                                liftedSkin, diagnostic, liftedPose), diagnostic.c_str());
            ok &= Require(castSkin.SkinTextured(horde::scene::SkinnedClip::Idle, 0.0f,
                                                forwardSkin, diagnostic, forwardPose), diagnostic.c_str());
            // Spine was verified in the actual 24-joint source, above the
            // independent Hips/leg chains. Pin every existing lower-body skin
            // witness for the strongest brace/release and a settling sample.
            for (const auto pose : {weightedLift, weightedRelease, weightedSettling})
            {
                const auto rotationX = [](float value) -> std::array<float, 4u> {
                    return {{std::sin(value * 0.5f), 0.0f, 0.0f, std::cos(value * 0.5f)}};
                };
                const std::array<horde::scene::SkinnedNodeRotation, 3u> weightedPose{{
                    {"LeftArm", rotationX(-pose.staffLiftRadians - pose.staffCastRadians)},
                    {"LeftForeArm", rotationX(-0.72f * pose.staffLiftRadians)},
                    {"Spine", rotationX(pose.upperBodyPitchRadians)}}};
                std::vector<horde::scene::TexturedSkinnedRtVertex> weightedSkin;
                ok &= Require(castSkin.SkinTextured(horde::scene::SkinnedClip::Idle, 0.0f,
                                                   weightedSkin, diagnostic, weightedPose), diagnostic.c_str());
                bool finite = !weightedSkin.empty() && weightedSkin.size() == neutralSkin.size();
                for (const auto& vertex : weightedSkin)
                {
                    for (float value : vertex.position) finite &= std::isfinite(value);
                    for (float value : vertex.normal) finite &= std::isfinite(value);
                }
                bool lowerBodyExact = finite;
                for (const auto& witness : horde::tests::keeper_lower_body_witnesses::kWitnesses)
                {
                    if (witness.outputIndex >= weightedSkin.size() || witness.outputIndex >= neutralSkin.size())
                    { lowerBodyExact = false; continue; }
                    for (std::size_t axis = 0; axis < 3u; ++axis)
                        lowerBodyExact &= weightedSkin[witness.outputIndex].position[axis] ==
                                          neutralSkin[witness.outputIndex].position[axis];
                }
                ok &= Require(finite && lowerBodyExact,
                              "weighted upper-body cast must keep all audited lower-body vertices exactly fixed with finite skin");
            }
        }
        std::vector<horde::scene::TexturedSkinnedRtVertex> identitySkin;
        if (castSkin.IsLoaded())
        {
            ok &= Require(castSkin.SkinTextured(horde::scene::SkinnedClip::Idle, 0.0f,
                                                identitySkin, diagnostic, identityPose), diagnostic.c_str());
            ok &= Require(!neutralSkin.empty() && identitySkin.size() == neutralSkin.size() &&
                          std::memcmp(identitySkin.data(), neutralSkin.data(),
                              neutralSkin.size() * sizeof(horde::scene::TexturedSkinnedRtVertex)) == 0,
                          "identity additive node rotations must preserve exact authored skin bytes");
            std::array<horde::scene::SkinnedNodeRotation, 1u> missingPose{{
                {"MissingCastNode", {{0.0f, 0.0f, 0.0f, 1.0f}}}}};
            std::array<horde::scene::SkinnedNodeRotation, 2u> duplicatePose{{
                {"LeftArm", {{0.0f, 0.0f, 0.0f, 1.0f}}},
                {"LeftArm", {{0.0f, 0.0f, 0.0f, 1.0f}}}}};
            std::array<horde::scene::SkinnedNodeRotation, 1u> invalidPose{{
                {"LeftArm", {{0.0f, 0.0f, 0.0f, 0.0f}}}}};
            ok &= Require(!castSkin.SkinTextured(horde::scene::SkinnedClip::Idle, 0.0f,
                                                 identitySkin, diagnostic, missingPose) &&
                          diagnostic.find("missing additive rotation node") != std::string::npos,
                          "named additive rotations must reject a missing rig node");
            ok &= Require(!castSkin.SkinTextured(horde::scene::SkinnedClip::Idle, 0.0f,
                                                 identitySkin, diagnostic, duplicatePose) &&
                          diagnostic.find("duplicate node name") != std::string::npos,
                          "named additive rotations must reject duplicate rig nodes");
            ok &= Require(!castSkin.SkinTextured(horde::scene::SkinnedClip::Idle, 0.0f,
                                                 identitySkin, diagnostic, invalidPose) &&
                          diagnostic.find("finite nonzero quaternion") != std::string::npos,
                          "named additive rotations must reject invalid quaternions");
        }
        std::size_t stableLowerBodyWitnesses = 0u;
        float liftedStaffDelta = 0.0f;
        float forwardStaffDelta = 0.0f;
        std::array<float, 3u> neutralStaffCentroid{};
        std::array<float, 3u> liftedStaffCentroid{};
        std::array<float, 3u> forwardStaffCentroid{};
        bool finiteCastSkin = neutralSkin.size() == liftedSkin.size() &&
            neutralSkin.size() == forwardSkin.size() && !neutralSkin.empty();
        for (std::size_t index = 0u; index < neutralSkin.size() && index < liftedSkin.size() &&
             index < forwardSkin.size(); ++index)
        {
            const auto finiteVertex = [](const horde::scene::TexturedSkinnedRtVertex& vertex) {
                for (float value : vertex.position) if (!std::isfinite(value)) return false;
                for (float value : vertex.normal) if (!std::isfinite(value)) return false;
                return true;
            };
            finiteCastSkin &= finiteVertex(neutralSkin[index]) && finiteVertex(liftedSkin[index]) &&
                finiteVertex(forwardSkin[index]);
        }
        for (const auto& witness : horde::tests::keeper_lower_body_witnesses::kWitnesses)
        {
            const std::size_t index = witness.outputIndex;
            const bool inRange = index < neutralSkin.size() && index < liftedSkin.size() &&
                index < forwardSkin.size();
            if (!inRange)
            {
                std::cerr << "Keeper lower-body witness index out of range: " << witness.outputIndex << '\n';
                continue;
            }
            bool pinned = true;
            bool stationary = true;
            for (std::size_t axis = 0u; axis < 3u; ++axis)
            {
                pinned &= Near(neutralSkin[index].position[axis], witness.neutralPosition[axis], 0.0002f);
                stationary &= Near(liftedSkin[index].position[axis], neutralSkin[index].position[axis], 0.0001f) &&
                    Near(forwardSkin[index].position[axis], neutralSkin[index].position[axis], 0.0001f);
            }
            if (pinned && stationary)
            {
                ++stableLowerBodyWitnesses;
            }
            else
            {
                std::cerr << "Keeper lower-body witness changed or missed neutral pin: output="
                          << witness.outputIndex << " pin=" << pinned << " stationary=" << stationary << '\n';
            }
        }
        for (const std::uint32_t vertexIndex : std::array<std::uint32_t, 40u>{{
                 15436u,16369u,16370u,16373u,17107u,17124u,17125u,17339u,17685u,17686u,
                 17687u,17988u,17989u,17990u,17994u,17995u,17996u,18822u,18823u,18826u,
                 18829u,18835u,19152u,19153u,19154u,19174u,19792u,20010u,20011u,20012u,
                 20385u,20387u,20388u,20389u,20390u,20625u,20845u,20846u,21255u,25309u}})
        {
            if (vertexIndex < neutralSkin.size() && vertexIndex < liftedSkin.size() &&
                vertexIndex < forwardSkin.size())
            {
                for (std::size_t axis = 0u; axis < 3u; ++axis)
                {
                    neutralStaffCentroid[axis] += neutralSkin[vertexIndex].position[axis];
                    liftedStaffCentroid[axis] += liftedSkin[vertexIndex].position[axis];
                    forwardStaffCentroid[axis] += forwardSkin[vertexIndex].position[axis];
                    liftedStaffDelta += std::abs(liftedSkin[vertexIndex].position[axis] -
                                                 neutralSkin[vertexIndex].position[axis]);
                    forwardStaffDelta += std::abs(forwardSkin[vertexIndex].position[axis] -
                                                  neutralSkin[vertexIndex].position[axis]);
                }
            }
        }
        for (std::size_t axis = 0u; axis < 3u; ++axis)
        {
            neutralStaffCentroid[axis] /= 40.0f;
            liftedStaffCentroid[axis] /= 40.0f;
            forwardStaffCentroid[axis] /= 40.0f;
        }
        const auto& sampledStaff = slot.LichStaffLocalSample();
        ok &= Require(Near(sampledStaff[0], neutralStaffCentroid[0]) &&
                      Near(sampledStaff[1], neutralStaffCentroid[1]) &&
                      Near(sampledStaff[2], neutralStaffCentroid[2]),
                      "physical staff light sample must match the audited neutral staff mesh centroid");
        std::cerr << "Keeper audited staff centroids: neutral=(" << neutralStaffCentroid[0] << ", "
                  << neutralStaffCentroid[1] << ", " << neutralStaffCentroid[2] << ") lifted=("
                  << liftedStaffCentroid[0] << ", " << liftedStaffCentroid[1] << ", "
                  << liftedStaffCentroid[2] << ") forward=(" << forwardStaffCentroid[0] << ", "
                  << forwardStaffCentroid[1] << ", " << forwardStaffCentroid[2] << ")\n";
        ok &= Require(finiteCastSkin && stableLowerBodyWitnesses > 100u &&
                      stableLowerBodyWitnesses == horde::tests::keeper_lower_body_witnesses::kWitnesses.size() &&
                      liftedStaffDelta > 1.0f &&
                      forwardStaffDelta > 1.0f &&
                      liftedStaffCentroid[1] > neutralStaffCentroid[1] + 0.10f &&
                      forwardStaffCentroid[2] > liftedStaffCentroid[2] + 0.04f,
                      "actual keeper staff centroid must rise during lift and move along actor-forward +Z during cast; both skins must keep the lower body fixed with finite positions and normals");
        const float deadDuration = slot.SkeletonDeadClipDuration();
        ok &= Require(deadDuration > 0.0f, "skeleton Dead clip duration was not captured from the model");
        skeletons[0].animation = EnemyAnimation::Dead;
        skeletons[0].action = EnemyCombatAction::Dead;
        skeletons[0].animationTime = deadDuration + 1.0f;
        skeletons[1] = skeletons[0];
        skeletons[1].id = simulation::EntityId::SkeletonB;
        skeletons[1].animationTime = deadDuration + 4.0f;
        const CharacterFramePlan finalDeadPlan =
            EvaluateCharacterFramePlan(skeletons, skeletons.size(), spareCapacityRoster, lich, deadDuration);
        ok &= Require(finalDeadPlan.skeletonPoseBucketCount == 1u &&
                      Near(finalDeadPlan.skeletons[0].time, deadDuration) &&
                      Near(finalDeadPlan.skeletons[1].time, deadDuration),
                      "final persistent skeleton corpses did not converge to one clamped pose bucket");
        ok &= Require(!CharacterPoseNeedsRefresh(
                          static_cast<int>(horde::scene::SkeletonClip::Dead),
                          finalDeadPlan.skeletons[0].time,
                          static_cast<int>(horde::scene::SkeletonClip::Dead),
                          deadDuration),
                      "clamped final skeleton corpse pose requested a redundant BLAS refit");
        ok &= Require(slot.SkeletonVertices(0u).size() == 28206u, "skeleton pose zero vertex count changed");
        ok &= Require(slot.SkeletonVertices(1u).size() == 28206u, "skeleton pose one vertex count changed");
        ok &= Require(slot.LichVertices().size() == 27564u, "lich slot vertex count changed");
        RtGpuResources unboundResources;
        diagnostic.clear();
        skeletons[1] = skeletons[0];
        skeletons[1].id = simulation::EntityId::SkeletonB;
        horde::telemetry::RtStageAccumulator failedAttemptStages;
        CharacterObservationClock observationClock;
        RtSceneRecordObservation observation{
            &failedAttemptStages, &observationClock,
            ReadCharacterObservationClock};
        ok &= Require(failedAttemptStages.Begin(),
                      "failed character attempt did not begin");
        ok &= Require(
            !slot.PrepareFrame(skeletons, skeletons.size(), spareCapacityRoster,
                               lich, unboundResources, diagnostic, &observation) &&
                observationClock.reads == 2u,
            "character skin must be observed at its inner call before upload failure");
        ok &= Require(failedAttemptStages.Abort(),
                      "failed character attempt did not abort");
        ok &= Require(
            failedAttemptStages.AggregatesByValue()
                    .values[horde::telemetry::RtStageIndex(
                        horde::telemetry::RtStage::CharacterSkin)]
                    .sampleCount == 0u,
            "failed character skin/upload attempt entered committed aggregates");
        diagnostic.clear();
        ok &= Require(!slot.PrepareFrame(skeletons, skeletons.size(), spareCapacityRoster, lich,
                                         unboundResources, diagnostic) &&
                      diagnostic.find("Invalid animated skeleton pose 0 vertex upload") != std::string::npos,
                      "spare roster capacity was mistaken for more than one active character");
        const auto& staff = slot.LichStaffLocalSample();
        ok &= Require(staff[0] > 0.90f && staff[1] > 0.70f,
                      "audited lich staff sample moved into the robe or eye cluster");

        lich.phase = LichPhase::Dormant;
        lich.y = -0.52f;
        lich.presentationTiltRadians = -0.16f;
        lich.hitRecoil = 0.0f;
        const auto tilted = EvaluateCharacterFramePlan(skeletons, 0u, roster, lich, deadDuration);
        const auto staffWorld = slot.LichStaffWorldPosition(lich);
        for (std::size_t axis = 0u; axis < 3u; ++axis)
        {
            const float expected = tilted.lichTransform.matrix[axis][0] * staff[0] +
                tilted.lichTransform.matrix[axis][1] * staff[1] +
                tilted.lichTransform.matrix[axis][2] * staff[2] + tilted.lichTransform.matrix[axis][3];
            ok &= Require(Near(staffWorld[axis], expected),
                          "keeper tilt/root transform must move staff geometry and physical light sample together");
        }
        ok &= Require(HasInvertibleLinearTransform(tilted.lichTransform) &&
                      Near(tilted.lichTransform.matrix[1][3], -0.52f) &&
                      std::abs(tilted.lichTransform.matrix[1][2]) > 0.1f,
                      "bounded keeper presentation tilt stays invertible and preserves its raised root");

        {
            // Native skin/upload cache with CPU-backed coherent memory, not a
            // Vulkan presentation claim. Both actors retain the shared bucket.
            auto corpses = skeletons;
            for (auto& actor : corpses) {
                actor.health=0;actor.dead=true;actor.animation=EnemyAnimation::Dead;
                actor.action=EnemyCombatAction::Dead;actor.animationTime=0;actor.forceCurrentCombatPose=false;
            }
            LichSnapshot dormant;
            SkeletonPoseBlendRequests blends{};
            for (auto& blend : blends) blend=horde::scene::SkinnedClipBlend{horde::scene::SkinnedClip::Idle,0.f,.5f};
            const auto owned = EvaluateCharacterFramePlan(corpses,2,spareCapacityRoster,dormant,deadDuration,blends);
            blends[0]->weight=.75f;
            ok &= Require(owned.skeletons[0].blend && owned.skeletons[0].blend->weight==.5f &&
                          owned.skeletonPoseBucketCount==1u &&
                          EvaluateCharacterFramePlan(corpses,2,spareCapacityRoster,dormant,deadDuration,blends).skeletonPoseBucketCount==2u,
                          "blend plans must own values and split different weights");
            blends[0]=blends[1];blends[0]->timeSeconds=.1f;
            ok &= Require(EvaluateCharacterFramePlan(corpses,2,spareCapacityRoster,dormant,deadDuration,blends).skeletonPoseBucketCount==2u,
                          "different blend target times cannot share a skin bucket");
            blends[0]=blends[1];blends[0]->clip=horde::scene::SkinnedClip::Walking;
            ok &= Require(EvaluateCharacterFramePlan(corpses,2,spareCapacityRoster,dormant,deadDuration,blends).skeletonPoseBucketCount==2u,
                          "different blend target clips cannot share a skin bucket");
            blends[0]=blends[1];
            std::array<std::vector<std::byte>,2> memory;
            const auto bind = [&] {
                for(unsigned bucket=0;bucket<2;++bucket) {
                    memory[bucket].resize(slot.SkeletonVertices(bucket).size()*sizeof(horde::scene::SkinnedRtVertex));
                    auto& buffer=slot.SkeletonGpu(bucket).vertices;
                    buffer.memory=(VkDeviceMemory)1;buffer.size=memory[bucket].size();buffer.mappedWriteData=memory[bucket].data();
                }
            };
            bind();slot.NotifyFrameSubmitted();
            ok &= Require(slot.PrepareFrame(corpses,2,spareCapacityRoster,dormant,unboundResources,diagnostic,nullptr,blends) &&
                          slot.SkeletonPoseBucketCount()==1u &&
                          slot.PendingRefit()==CharacterBlasRefit::SkeletonPose0,
                          "matching blended actors require one skin/upload/refit bucket");
            const auto half=memory[0];slot.NotifyFrameSubmitted();
            ok &= Require(slot.PrepareFrame(corpses,2,spareCapacityRoster,dormant,unboundResources,diagnostic,nullptr,blends) &&
                          memory[0]==half && slot.PendingRefit()==CharacterBlasRefit::None,
                          "unchanged blend should preserve submitted skin without redundant refit");
            for(auto& blend:blends)blend->weight=.75f;
            ok &= Require(slot.PrepareFrame(corpses,2,spareCapacityRoster,dormant,unboundResources,diagnostic,nullptr,blends) &&
                          memory[0]!=half && slot.PendingRefit()==CharacterBlasRefit::SkeletonPose0,
                          "weight-only changes at fixed Dead0 must upload and refit");
            const auto threeQuarters=memory[0];
            ok &= Require(slot.PrepareFrame(corpses,2,spareCapacityRoster,dormant,unboundResources,diagnostic,nullptr,blends) &&
                          memory[0]==threeQuarters && slot.PendingRefit()==CharacterBlasRefit::SkeletonPose0,
                          "abandoned blended upload must retain its pending refit");
            for(float invalid:{-1.f,1.01f,std::numeric_limits<float>::infinity(),std::numeric_limits<float>::quiet_NaN()}) {
                auto bad=blends;bad[0]->weight=invalid;
                ok &= Require(!slot.CacheFramePlan(corpses,2,spareCapacityRoster,dormant,diagnostic,bad),
                              "frame cache must reject invalid blend weights before upload");
            }
            auto bad=blends;bad[0]->timeSeconds=std::numeric_limits<float>::quiet_NaN();
            ok &= Require(!slot.CacheFramePlan(corpses,2,spareCapacityRoster,dormant,diagnostic,bad),
                          "frame cache must reject nonfinite blend target time");
            bad=blends;bad[0]->clip=horde::scene::SkinnedClip::TurnLeft;
            ok &= Require(!slot.CacheFramePlan(corpses,2,spareCapacityRoster,dormant,diagnostic,bad) &&
                          !slot.CacheFramePlan(corpses,1,spareCapacityRoster,dormant,diagnostic,blends),
                          "frame cache rejects unmapped clips or requests for absent actors");
            slot.NotifyFrameSubmitted();
            ok &= Require(slot.PrepareFrame(corpses,2,spareCapacityRoster,dormant,unboundResources,diagnostic),diagnostic.c_str());
            const auto plain=memory[0];slot.NotifyFrameSubmitted();
            for(auto& blend:blends)blend->weight=0;
            ok &= Require(slot.PrepareFrame(corpses,2,spareCapacityRoster,dormant,unboundResources,diagnostic,nullptr,blends) &&
                          memory[0]==plain && slot.PendingRefit()==CharacterBlasRefit::None,
                          "validated zero blend must share the ordinary null-request cache identity");
            ok &= Require(slot.PrepareInitialGeometry(diagnostic),diagnostic.c_str());
            std::fill(memory[0].begin(),memory[0].end(),std::byte{0x7f});
            ok &= Require(slot.PrepareFrame(corpses,2,spareCapacityRoster,dormant,unboundResources,diagnostic) &&
                          memory[0]==plain && slot.PendingRefit()==CharacterBlasRefit::SkeletonPose0,
                          "initial/recreated geometry must invalidate the old blend/clip upload identity");
            slot.DestroyGpuResources(unboundResources);bind();
            ok &= Require(slot.PrepareFrame(corpses,2,spareCapacityRoster,dormant,unboundResources,diagnostic,nullptr,blends) &&
                          slot.PendingRefit()==CharacterBlasRefit::SkeletonPose0,
                          "destroyed/rebound owner must not retain stale submitted blend identity");
            for(unsigned bucket=0;bucket<2;++bucket)slot.SkeletonGpu(bucket).vertices={};
        }

        CharacterRenderSlot previewSlot;
        diagnostic.clear();
        ok &= Require(previewSlot.LoadAssets(
            (root / "assets/models/enemies/meshy/skeleton_biped_merged_animations_v01.glb").string(),
            (root / "absent-preview-lich.glb").string(), diagnostic, true), diagnostic.c_str());
        ok &= Require(previewSlot.PrepareInitialGeometry(diagnostic) &&
                      !previewSlot.SkeletonVertices(0u).empty() &&
                      previewSlot.SkeletonVertices(1u).empty() && previewSlot.LichVertices().empty(),
                      "skeleton-only preview must omit lich and second-pose CPU geometry");
        LichSnapshot previewLich{};
        previewLich.phase = LichPhase::Dormant;
        ok &= Require(!previewSlot.CacheFramePlan(skeletons, 2u, spareCapacityRoster, previewLich, diagnostic),
                      "skeleton-only preview cannot admit the full two-enemy game workload");
        ok &= Require(previewSlot.CacheFramePlan(skeletons, 1u, spareCapacityRoster, previewLich, diagnostic) &&
                      previewSlot.SkeletonPoseBucketCount() == 1u,
                      "skeleton-only preview retains one actual authored skeleton pose");
        auto forbiddenLich = spareCapacityRoster;
        forbiddenLich.selectedEnemy = EnemyKind::Lich;
        ok &= Require(!previewSlot.CacheFramePlan(skeletons, 1u, forbiddenLich, previewLich, diagnostic),
                      "skeleton-only preview cannot select unadmitted lich resources");
        LichSnapshot unadmittedKeeper = previewLich;
        unadmittedKeeper.phase = LichPhase::Dead;
        ok &= Require(!previewSlot.CacheFramePlan(skeletons, 1u, spareCapacityRoster, unadmittedKeeper, diagnostic),
                      "skeleton-only preview cannot admit a non-dormant Keeper corpse without Keeper resources");
    }

    return ok ? 0 : 1;
}

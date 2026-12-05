#include "vulkan/raytracing/PresentableTinyRtScene.h"
#include "vulkan/raytracing/RtFrameEvidenceCoordinator.h"
#include "vulkan/raytracing/RtSceneRecordObservation.h"
#include "vulkan/raytracing/RtExecutionPolicy.h"
#include "vulkan/raytracing/TlasInstanceRefresh.h"
#include "vulkan/raytracing/WaterContactRenderGeometry.h"
#include "vulkan/raytracing/RtDescriptorSetLayoutBindings.h"
#include "gameplay/effects/KeeperTorchLighting.h"
#include "scene/BellwetherShell.h"
#include "scene/FlaskRestBasins.h"
#include "scene/assets/StaticPrimitiveGrouping.h"
#include "scene/ForestSurroundings.h"
#include "ForestSurroundingsTestContract.h"
#include "vulkan/raytracing/RtWorldMaterialPalette.h"
#include "vulkan/raytracing/RtStaticTextureSelection.h"
#include "vulkan/raytracing/RtIndexedActorGeometry.h"
#include "vulkan/raytracing/BellwetherWaterwheelRenderData.h"
#include "vulkan/raytracing/SimulationFrameAdapter.h"
#include "../assets/models/world/source/bellwether-privy-rag-v1/geometry.generated.h"
#include "../assets/models/world/source/bellwether-woodland-v1/placements.h"

#ifdef _MSC_VER
#include <crtdbg.h>
#endif
#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{

template <typename Handle>
Handle FakeHandle(const std::uintptr_t value)
{
    if constexpr (std::is_pointer_v<Handle>)
    {
        return reinterpret_cast<Handle>(value);
    }
    else
    {
        return static_cast<Handle>(value);
    }
}

template <typename Handle>
std::uint64_t HandleBits(const Handle value)
{
    if constexpr (std::is_pointer_v<Handle>)
    {
        return static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(value));
    }
    else
    {
        return static_cast<std::uint64_t>(value);
    }
}

bool Require(const bool condition, const std::string_view message)
{
    if (!condition)
    {
        std::cerr << "FAIL: " << message << '\n';
    }
    return condition;
}

bool CheckIndexedActorGeometry()
{
    using namespace horde::vulkan::raytracing;
    using namespace horde::scene::assets;
    constexpr auto opaque = static_cast<std::uint32_t>(RtInstanceFlag::StaticPbr);
    constexpr auto stride = sizeof(StaticRtVertex);
    StaticMeshAsset actor;
    actor.vertices.resize(7);
    actor.indices = {0, 1, 2, 0, 1, 2, 0, 2, 3};
    actor.primitives = {{0, 0, 3, 0, 0}, {3, 3, 6, 1, 0}};
    actor.materials.resize(2);
    actor.nodeTransforms.resize(1);
    auto precedingAsset = actor;
    constexpr std::uint32_t actorSlot = 4;
    std::array registrations{
        StaticRtAssetRegistration{3, 1001, opaque, 0, &precedingAsset},
        StaticRtAssetRegistration{actorSlot, 1002, opaque, 0, &actor},
    };
    RtStaticMeshSlot full;
    std::string diagnostic;
    if (!Require(full.InitializeSelectedGeometry(registrations, diagnostic), diagnostic)) return false;
    RtGpuBuffer vertices, indices;
    vertices.address = 0x10000;
    vertices.size = full.Measurements().vertexBytes;
    indices.address = 0x20000;
    indices.size = full.Measurements().indexBytes;
    RtIndexedActorGeometry binding;
    if (!Require(binding.Resolve(full, actorSlot, actor, vertices, indices, diagnostic), diagnostic)) return false;
    const auto ranges = binding.Geometries();
    const auto counts = binding.TriangleCounts();
    bool ok = Require(ranges.size() == 2 && counts[0] == 1 && counts[1] == 2 &&
        ranges[0].geometry.triangles.vertexData.deviceAddress == vertices.address + 7 * stride &&
        ranges[1].geometry.triangles.vertexData.deviceAddress == vertices.address + 10 * stride &&
        ranges[0].geometry.triangles.indexData.deviceAddress == indices.address + 9 * sizeof(std::uint32_t) &&
        ranges[1].geometry.triangles.indexData.deviceAddress == indices.address + 12 * sizeof(std::uint32_t) &&
        ranges[0].geometry.triangles.maxVertex == 2 && ranges[1].geometry.triangles.maxVertex == 3 &&
        binding.VertexOffset() == 7 * stride && binding.VertexBytes() == 7 * stride,
        "each actor primitive keeps its own index, vertex and triangle range even with an earlier GPU asset");
    registrations.front().primitiveCount = 1;
    RtStaticMeshSlot compact;
    if (!Require(compact.InitializeSelectedGeometry(registrations, diagnostic), diagnostic)) return false;
    vertices.address += 0x10000;
    vertices.size = compact.Measurements().vertexBytes;
    indices.address += 0x10000;
    indices.size = compact.Measurements().indexBytes;
    ok &= Require(binding.Resolve(compact, actorSlot, actor, vertices, indices, diagnostic) &&
        binding.VertexOffset() == 3 * stride &&
        binding.Geometries().back().geometry.triangles.indexData.deviceAddress ==
            indices.address + 6 * sizeof(std::uint32_t),
        "actor binding follows the newly packed owner after a static world cutover");
    --vertices.size;
    ok &= Require(!binding.Resolve(compact, actorSlot, actor, vertices, indices, diagnostic) &&
        binding.Geometries().empty() && binding.VertexBytes() == 0,
        "an incomplete owner cannot leave a previous actor binding usable");
    return ok;
}

bool CheckTlasInstanceRefresh()
{
    using horde::vulkan::raytracing::RequiresTlasInstanceRebuild;
    std::array<VkAccelerationStructureInstanceKHR, horde::vulkan::raytracing::PresentableTinyRtScene::kTlasInstanceCount> built{};
    for (std::size_t i = 0u; i < built.size(); ++i)
    {
        built[i].instanceCustomIndex = static_cast<std::uint32_t>(i);
        built[i].accelerationStructureReference = 0x100u + i;
    }
    auto next = built;
    bool ok = Require(!RequiresTlasInstanceRebuild(built, next),
                      "unchanged instance definitions must retain UPDATE");
    next[20].transform.matrix[0][3] = 25.0f;
    next[18].transform.matrix[2][3] = -15.0f;
    ok &= Require(!RequiresTlasInstanceRebuild(built, next),
                  "ordinary player/enemy movement must not force TLAS BUILD");
    next[20].mask = 64u;
    next[18].mask = 1u;
    ok &= Require(RequiresTlasInstanceRebuild(built, next),
                  "viewmodel/second-enemy zero-mask visibility change must rebuild");
    built = next;
    ok &= Require(!RequiresTlasInstanceRebuild(built, next),
                  "after BUILD, stable definitions must return to UPDATE");
    next[20].mask = 0u;
    ok &= Require(RequiresTlasInstanceRebuild(built, next),
                  "visibility removal must rebuild too");
    next = built;
    next[4].accelerationStructureReference += 1u;
    ok &= Require(RequiresTlasInstanceRebuild(built, next),
                  "world-body BLAS ownership change must rebuild");
    next = built;
    next[4].accelerationStructureReference = 0u;
    ok &= Require(RequiresTlasInstanceRebuild(built, next),
                  "reference-zero activation-state change must never UPDATE");
    next = built;
    next[8].instanceCustomIndex += 1u;
    ok &= Require(RequiresTlasInstanceRebuild(built, next), "custom-index change must rebuild");
    next = built;
    next[8].instanceShaderBindingTableRecordOffset += 1u;
    ok &= Require(RequiresTlasInstanceRebuild(built, next), "SBT-index change must rebuild");
    next = built;
    next[8].flags = VK_GEOMETRY_INSTANCE_FORCE_OPAQUE_BIT_KHR;
    ok &= Require(RequiresTlasInstanceRebuild(built, next), "instance-flag change must rebuild");
    ok &= Require(RequiresTlasInstanceRebuild(built, std::span(next).first(20u)),
                  "instance-count change must rebuild");
    // Both dormant props have valid independent references. Visibility toggles
    // change definitions; rigid movement after BUILD retains UPDATE eligibility.
    built[28].mask = built[29].mask = 0u;
    built[28].accelerationStructureReference = 0x128u;
    built[29].accelerationStructureReference = 0x129u;
    next = built;
    ok &= Require(!RequiresTlasInstanceRebuild(built, next),
                  "simultaneously hidden ring/flask retain valid stable definitions");
    next[28].mask = next[29].mask = 1u;
    ok &= Require(RequiresTlasInstanceRebuild(built, next),
                  "simultaneous ring/flask activation requires one TLAS BUILD");
    built = next;
    next[28].transform.matrix[0][3] += 2.0f;
    next[29].transform.matrix[1][3] += 0.1f;
    ok &= Require(!RequiresTlasInstanceRebuild(built, next),
                  "simultaneous rigid ring/flask movement retains UPDATE after activation");
    built = next;
    next[28].mask = next[29].mask = 0u;
    ok &= Require(RequiresTlasInstanceRebuild(built, next) &&
                      next[28].accelerationStructureReference == 0x128u &&
                      next[29].accelerationStructureReference == 0x129u,
                  "hiding both props rebuilds masks without discarding either BLAS reference");
    return ok;
}

bool CheckBoundedWaterDropletGeometry()
{
    using namespace horde::vulkan::raytracing;
    using horde::gameplay::effects::WaterContactSnapshot;
    bool ok = true;
    const auto asset = MakeWaterDropletStaticAsset();
    ok &= Require(asset.vertices.size() == kWaterDropletVertexCount &&
                      asset.indices.size() == kWaterDropletIndexCount &&
                      asset.primitives.size() == 1u &&
                      asset.primitives[0].indexCount == kWaterDropletIndexCount,
                  "water droplets must retain one dedicated fixed 24-octahedron topology");
    bool initialSlotsDegenerate = true;
    for (std::size_t slot = 0u; slot < horde::gameplay::effects::kWaterDropletCapacity; ++slot)
    {
        const auto& first = asset.vertices[slot * kWaterDropletVerticesPerSlot].position;
        for (std::size_t vertex = 1u; vertex < kWaterDropletVerticesPerSlot; ++vertex)
        {
            const auto& position = asset.vertices[slot * kWaterDropletVerticesPerSlot + vertex].position;
            initialSlotsDegenerate = initialSlotsDegenerate &&
                position[0] == first[0] && position[1] == first[1] && position[2] == first[2];
        }
    }
    ok &= Require(initialSlotsDegenerate,
                  "inactive droplet slots must begin as finite degenerate geometry, not overlapping dielectric shells");
    ok &= Require(asset.materials.size() == 1u &&
                      asset.materials[0].ior == 1.333f &&
                      asset.materials[0].baseColorTexture == -1 &&
                      asset.materials[0].normalTexture == -1 &&
                      asset.materials[0].ormTexture == -1 &&
                      asset.materials[0].emissiveTexture == -1 &&
                      asset.materials[0].transmissionFactor == 0.88f &&
                      (asset.materials[0].flags &
                       static_cast<std::uint32_t>(RtMaterialFlag::Transmission)) != 0u &&
                      (asset.materials[0].flags &
                       static_cast<std::uint32_t>(RtMaterialFlag::ThinWall)) != 0u,
                  "droplets must use texture-free thin water through existing generic dielectric transport");
    WaterContactSnapshot snapshot{};
    snapshot.droplets[0].active = true;
    snapshot.droplets[0].position = {{2.0f, 3.0f, 4.0f}};
    snapshot.droplets[0].age = 0.0f;
    snapshot.droplets[0].lifetime = 1.0f;
    snapshot.droplets[1].active = true;
    snapshot.droplets[1].position = {{-1.0f, 0.5f, 8.0f}};
    snapshot.droplets[1].age = 0.5f;
    snapshot.droplets[1].lifetime = 1.0f;
    std::array<horde::scene::assets::StaticRtVertex, kWaterDropletVertexCount> frameVertices{};
    ok &= Require(UpdateWaterDropletVertices(snapshot, frameVertices),
                  "finite authoritative contact positions must produce finite refit vertices");
    for (std::size_t slot = 2u; slot < horde::gameplay::effects::kWaterDropletCapacity; ++slot)
    {
        const auto& first = frameVertices[slot * kWaterDropletVerticesPerSlot].position;
        bool sameFrameSample = true;
        for (std::size_t vertex = 1u; vertex < kWaterDropletVerticesPerSlot; ++vertex)
        {
            const auto& position = frameVertices[slot * kWaterDropletVerticesPerSlot + vertex].position;
            sameFrameSample = sameFrameSample && position[0] == first[0] &&
                position[1] == first[1] && position[2] == first[2];
        }
        bool zeroAreaFaces = true;
        const auto begin = slot * kWaterDropletIndicesPerSlot;
        const auto end = begin + kWaterDropletIndicesPerSlot;
        for (std::size_t index = begin; index < end; index += 3u)
        {
            const auto& a = frameVertices[asset.indices[index]].position;
            const auto& b = frameVertices[asset.indices[index + 1u]].position;
            const auto& c = frameVertices[asset.indices[index + 2u]].position;
            const float abx = b[0] - a[0], aby = b[1] - a[1], abz = b[2] - a[2];
            const float acx = c[0] - a[0], acy = c[1] - a[1], acz = c[2] - a[2];
            const float nx = aby * acz - abz * acy;
            const float ny = abz * acx - abx * acz;
            const float nz = abx * acy - aby * acx;
            zeroAreaFaces = zeroAreaFaces && nx == 0.0f && ny == 0.0f && nz == 0.0f;
        }
        ok &= Require(sameFrameSample && zeroAreaFaces,
                      "inactive triangles must have zero area at the actual finite refit sample");
    }
    ok &= Require(std::abs(frameVertices[0].position[0] - 2.0f) < 1.0e-6f &&
                      std::abs(frameVertices[0].position[1] -
                               (3.0f + kWaterDropletMaxRadiusMetres)) < 1.0e-6f &&
                      std::abs(frameVertices[kWaterDropletVerticesPerSlot].position[1] -
                               (0.5f + (kWaterDropletMinRadiusMetres +
                                       kWaterDropletMaxRadiusMetres) * 0.5f)) < 1.0e-6f,
                  "life-scaled droplets must move only within the declared radius bounds");
    for (const auto& vertex : frameVertices)
        ok &= Require(std::isfinite(vertex.position[0]) && std::isfinite(vertex.position[1]) &&
                          std::isfinite(vertex.position[2]),
                      "all fixed refit vertices must remain finite, including inactive slots");
    std::array<horde::scene::assets::StaticRtVertex, kWaterDropletVertexCount> hiddenVertices{};
    ok &= Require(!WaterContactSprayEnabled(WaterQuality::Off) &&
                      !WaterContactSprayEnabled(WaterQuality::Mobile) &&
                      WaterContactSprayEnabled(WaterQuality::High),
                  "only High water enables optional transmissive contact spray");
    ok &= Require(UpdateWaterDropletVertices(snapshot, hiddenVertices,
                          WaterContactSprayEnabled(WaterQuality::Mobile)) &&
                      hiddenVertices[0].position[0] > 9999.0f &&
                      hiddenVertices[0].position[1] > 9999.0f,
                  "Mobile water must hide droplet geometry without changing its fixed allocation");
    for (std::size_t slot = 0u; slot < horde::gameplay::effects::kWaterDropletCapacity; ++slot)
    {
        const auto& first = hiddenVertices[slot * kWaterDropletVerticesPerSlot].position;
        for (std::size_t vertex = 1u; vertex < kWaterDropletVerticesPerSlot; ++vertex)
        {
            const auto& position = hiddenVertices[slot * kWaterDropletVerticesPerSlot + vertex].position;
            ok &= Require(position[0] == first[0] && position[1] == first[1] &&
                              position[2] == first[2],
                          "quality-hidden droplets must use degenerate, finite off-scene geometry");
        }
    }
    ok &= Require(UpdateWaterDropletVertices(snapshot, hiddenVertices,
                          WaterContactSprayEnabled(WaterQuality::High)),
                  "returning to High restores live spray using the existing topology");
    bool restoredSpray = true;
    for (std::size_t index = 0; index < frameVertices.size(); ++index)
        restoredSpray = restoredSpray &&
            hiddenVertices[index].position == frameVertices[index].position &&
            hiddenVertices[index].normal == frameVertices[index].normal;
    ok &= Require(restoredSpray,
                  "High to Mobile to High restores identical droplet geometry from the same snapshot");
    snapshot.ripples[0] = {{{-2.0f, -0.925f, -15.0f}}, 0.6f, 0.45f, true};
    snapshot.ripples[1] = {{{-3.0f, -0.925f, -15.3f}}, 0.2f, 0.75f, true};
    const auto gpuRipple = MakeWaterContactRippleGpu(snapshot);
    ok &= Require(gpuRipple.value[0] == -3.0f && gpuRipple.value[1] == -15.3f &&
                      gpuRipple.value[2] == 0.2f && gpuRipple.value[3] == 0.75f,
                  "GPU contact normal must select only the newest valid active ripple");
    snapshot.ripples[1].active = false;
    const auto olderGpuRipple = MakeWaterContactRippleGpu(snapshot);
    ok &= Require(olderGpuRipple.value[0] == -2.0f && olderGpuRipple.value[2] == 0.6f &&
                      olderGpuRipple.value[3] == 0.45f,
                  "GPU contact normal must fall back to the remaining active ripple");
    snapshot.ripples[0].active = false;
    const auto noGpuRipple = MakeWaterContactRippleGpu(snapshot);
    ok &= Require(noGpuRipple.value == std::array<float, 4u>{},
                  "GPU contact ripple buffer must be zeroed when no contact is active");
    snapshot.ripples[0].active = true;
    snapshot.ripples[0].age = kWaterRippleLifetimeSeconds - 0.001f;
    snapshot.ripples[0].strength = 0.45f;
    const auto finalLiveGpuRipple = MakeWaterContactRippleGpu(snapshot);
    ok &= Require(finalLiveGpuRipple.value[2] == kWaterRippleLifetimeSeconds - 0.001f &&
                      finalLiveGpuRipple.value[3] == 0.45f,
                  "GPU contact ripple remains available immediately before the simulation lifetime boundary");
    snapshot.ripples[0].age = kWaterRippleLifetimeSeconds;
    const auto expiredGpuRipple = MakeWaterContactRippleGpu(snapshot);
    ok &= Require(expiredGpuRipple.value == std::array<float, 4u>{},
                  "GPU contact ripple must be zero at the simulation's 0.90-second expiry boundary");
    auto malformed = snapshot;
    malformed.droplets[0].position[0] = std::numeric_limits<float>::quiet_NaN();
    ok &= Require(!UpdateWaterDropletVertices(malformed, frameVertices),
                  "active nonfinite water input must be rejected before upload or AS refit");
    malformed = snapshot;
    malformed.droplets[0].position[0] = kWaterDropletWorldLimitMetres + 1.0f;
    ok &= Require(!UpdateWaterDropletVertices(malformed, frameVertices),
                  "active water geometry must reject world coordinates beyond its bounded upload domain");
    for (std::size_t slot = 0u; slot < 2u; ++slot)
    {
        const auto& centre = snapshot.droplets[slot].position;
        const auto firstIndex = slot * kWaterDropletIndicesPerSlot;
        const auto lastIndex = firstIndex + kWaterDropletIndicesPerSlot;
        for (std::size_t index = firstIndex; index < lastIndex; index += 3u)
        {
            const auto& worldA = frameVertices[asset.indices[index]].position;
            const auto& worldB = frameVertices[asset.indices[index + 1u]].position;
            const auto& worldC = frameVertices[asset.indices[index + 2u]].position;
            const float a[3]{worldA[0] - centre[0], worldA[1] - centre[1], worldA[2] - centre[2]};
            const float b[3]{worldB[0] - centre[0], worldB[1] - centre[1], worldB[2] - centre[2]};
            const float c[3]{worldC[0] - centre[0], worldC[1] - centre[1], worldC[2] - centre[2]};
            const float ab[3]{b[0] - a[0], b[1] - a[1], b[2] - a[2]};
            const float ac[3]{c[0] - a[0], c[1] - a[1], c[2] - a[2]};
            const float nx = ab[1] * ac[2] - ab[2] * ac[1];
            const float ny = ab[2] * ac[0] - ab[0] * ac[2];
            const float nz = ab[0] * ac[1] - ab[1] * ac[0];
            const float cx = (a[0] + b[0] + c[0]) / 3.0f;
            const float cy = (a[1] + b[1] + c[1]) / 3.0f;
            const float cz = (a[2] + b[2] + c[2]) / 3.0f;
            ok &= Require(nx * cx + ny * cy + nz * cz > 0.0f,
                          "each active octahedron triangle must face outward for stable dielectric entry/exit");
        }
    }
    return ok;
}

struct NoWorkClock
{
    std::size_t reads = 0u;
};

enum class ExecutedRtCommand : std::uint8_t
{
    HostWriteBarrier,
    PlayerBlas,
    SkeletonBlas0,
    SkeletonBlas1,
    LichBlas,
    BlasToTlasBarrier,
    TlasUpdate,
    TlasToTraceBarrier,
    Trace,
    CopyOrBlit,
};

struct RtCommandExecutionLog
{
    std::array<ExecutedRtCommand, 10u> commands{};
    std::size_t count = 0u;
    bool observationsFollowCommands = true;

    void Push(const ExecutedRtCommand command)
    {
        if (count < commands.size())
        {
            commands[count++] = command;
        }
    }
};

std::uint64_t ReadNoWorkClock(void* user) noexcept
{
    return static_cast<NoWorkClock*>(user)->reads++;
}

std::string ReadCompactSource(const std::filesystem::path& path)
{
    std::ifstream input(path, std::ios::binary);
    std::string source((std::istreambuf_iterator<char>(input)),
                       std::istreambuf_iterator<char>());
    source.erase(std::remove_if(source.begin(), source.end(), [](const unsigned char value) {
                     return std::isspace(value) != 0;
                 }),
                 source.end());
    return source;
}

} // namespace

namespace horde::vulkan::raytracing
{

struct PresentableTinyRtSceneObservationTestAccess
{
    static bool CheckPackagedFurnitureModesRetireTogether()
    {
        PresentableTinyRtScene packaged;
        packaged.RequestPackagedBellwetherFurniture(true);
        // Mirror the derived modes from a successful packaged Showcase admission.
        packaged.bellwetherFurnitureTransitions_=true;
        packaged.bellwetherFurnitureResidency_=true;
        packaged.bellwetherFurnitureWarmStart_=true;
        packaged.Destroy();
        if (!packaged.bellwetherFurniturePackaged_ || packaged.bellwetherFurnitureTransitions_ ||
            packaged.bellwetherFurnitureResidency_ || packaged.PackagedBellwetherFurnitureActive()) return false;

        PresentableTinyRtScene diagnostic;
        if (!diagnostic.SetBellwetherFurnitureTransitions(true) ||
            !diagnostic.SetBellwetherFurnitureResidency(true)) return false;
        diagnostic.Destroy();
        return diagnostic.bellwetherFurnitureTransitions_ && diagnostic.bellwetherFurnitureResidency_ &&
            !diagnostic.PackagedBellwetherFurnitureActive();
    }

    static bool CheckChapterResidentPublication()
    {
        PresentableTinyRtScene scene;
        std::string diagnostic;
        const std::vector<horde::scene::SkinnedClipBinding> clips{{"idle", true, true}};
        const std::array sources{
            ChapterResidentActorSource{100, "fixture", "one.glb", clips},
            ChapterResidentActorSource{200, "fixture", "two.glb", clips}};
        if (!scene.SetChapterResidentActors(sources, diagnostic)) return false;
        auto duplicates = sources;
        duplicates[1].stableId = duplicates[0].stableId;
        if (scene.SetChapterResidentActors(duplicates, diagnostic) ||
            scene.chapterResidentSources_[1].stableId != 200) return false;
        scene.chapterResidents_[0].blas.address = 0x11000;
        scene.chapterResidents_[1].blas.address = 0x22000;
        std::array<VkAccelerationStructureInstanceKHR, 2> instances{};
        RtSceneFrameInputs frame;
        if (!scene.PrepareChapterResidents(frame, instances, {}, diagnostic, nullptr) ||
            instances[0].mask || instances[1].mask ||
            instances[0].instanceCustomIndex != PresentableTinyRtScene::kFirstResidentMetadataIndex ||
            instances[1].instanceCustomIndex != PresentableTinyRtScene::kFirstResidentMetadataIndex + 1 ||
            instances[0].accelerationStructureReference != 0x11000 ||
            instances[1].accelerationStructureReference != 0x22000 ||
            scene.chapterResidents_[0].uploadedTime!=-1.f || scene.chapterResidents_[1].uploadedTime!=-1.f ||
            scene.chapterResidents_[0].needsRefit || scene.chapterResidents_[1].needsRefit) return false;
        frame.chapterResidents[0].stableId = 100;
        frame.chapterResidents[1].stableId = 100;
        if (scene.PrepareChapterResidents(frame, instances, {}, diagnostic, nullptr)) return false;
        frame.chapterResidents[1].stableId = 300;
        if (scene.PrepareChapterResidents(frame, instances, {}, diagnostic, nullptr)) return false;
        frame.chapterResidents[1].stableId=0;
        frame.chapterResidents[0].headAttention.yaw=.6f;
        if(scene.PrepareChapterResidents(frame,instances,{},diagnostic,nullptr))return false;
        scene.chapterResidents_[0].needsRefit = true;
        scene.chapterResidents_[1].needsRefit = true;
        scene.chapterResidents_[0].refitRecorded = true;
        scene.NotifyFrameSubmitted();
        return !scene.chapterResidents_[0].needsRefit && scene.chapterResidents_[1].needsRefit;
    }

    static bool CheckFlaskPhysicalAliases()
    {
        PresentableTinyRtScene scene;scene.healingFlaskBlas_.address=0x129000u;
        std::array<VkAccelerationStructureInstanceKHR,PresentableTinyRtScene::kTlasInstanceCount> instances{};
        instances[0].mask=1u;instances[0].accelerationStructureReference=0x100000u;
        const auto original=instances;
        RtSceneFrameInputs frame;auto hand=horde::gameplay::items::IdentityHeldItemTransform();
        hand[12]=1.f;hand[13]=2.f;
        frame.healingFlaskUpgradeWorldFromItem=horde::gameplay::items::IdentityHeldItemTransform();
        frame.healingFlaskUpgradeWorldFromItem[12]=6.f;frame.healingFlaskUpgradeWorldFromItem[14]=-4.f;
        std::string error;
        const auto fail=[&](const char* stage){std::cerr<<"Flask alias fixture: "<<stage<<" diagnostic="<<error<<'\n';return false;};
        const auto hasCarriedRayCoverage = [](std::uint32_t mask) {
            return (mask & 0x21u) == 0u && (mask & 0x23u) != 0u &&
                   (mask & 0x35u) != 0u && (mask & 0x37u) != 0u;
        };
        for(bool carried:{false,true})for(bool pickup:{false,true}) {
            frame.healingFlaskVisible=carried;frame.healingFlaskUpgradeVisible=pickup;
            if(!scene.ApplyHealingFlaskInstances(instances,frame,hand,error))return fail("valid pair rejected");
            const auto& a=instances[PresentableTinyRtScene::kHealingFlaskInstanceIndex];
            const auto& b=instances[PresentableTinyRtScene::kHealingFlaskUpgradeInstanceIndex];
            if(a.instanceCustomIndex!=29u || b.instanceCustomIndex!=29u ||
               a.accelerationStructureReference!=scene.healingFlaskBlas_.address ||
               b.accelerationStructureReference!=a.accelerationStructureReference ||
               (carried ? !hasCarriedRayCoverage(a.mask) : a.mask != 0u) || b.mask!=(pickup?1u:0u) ||
               a.transform.matrix[0][3]!=1.f || a.transform.matrix[1][3]!=2.f ||
               b.transform.matrix[0][3]!=6.f || b.transform.matrix[2][3]!=-4.f)return fail("pair identity/pose mismatch");
            for(std::size_t i=0;i<instances.size();++i)
                if(i!=PresentableTinyRtScene::kHealingFlaskInstanceIndex &&
                   i!=PresentableTinyRtScene::kHealingFlaskUpgradeInstanceIndex &&
                   std::memcmp(&instances[i],&original[i],sizeof(instances[i]))!=0)return fail("unrelated physical role changed");
        }
        // Pickup removal and reset restoration never steal the in-use hand.
        frame.healingFlaskUpgradeVisible=false;
        if(!scene.ApplyHealingFlaskInstances(instances,frame,hand,error) ||
           !hasCarriedRayCoverage(instances[29].mask) || instances[30].mask!=0u)return fail("pickup removal");
        frame.healingFlaskUpgradeVisible=true;
        if(!scene.ApplyHealingFlaskInstances(instances,frame,hand,error) ||
           !hasCarriedRayCoverage(instances[29].mask) || instances[30].mask!=1u)return fail("pickup restoration");
        const auto before=instances;
        auto bad=frame;bad.healingFlaskUpgradeWorldFromItem[12]=std::numeric_limits<float>::quiet_NaN();
        if(scene.ApplyHealingFlaskInstances(instances,bad,hand,error) ||
           std::memcmp(instances.data(),before.data(),sizeof(instances))!=0)return fail("invalid transform publication");
        if(scene.ApplyHealingFlaskInstances(std::span(instances).first(30),frame,hand,error) ||
           std::memcmp(instances.data(),before.data(),sizeof(instances))!=0)return fail("short storage publication");
        scene.healingFlaskBlas_.address=0;
        return !scene.ApplyHealingFlaskInstances(instances,frame,hand,error) &&
            std::memcmp(instances.data(),before.data(),sizeof(instances))==0;
    }

    static bool CheckMillWheelMaskWithCollectedSilver()
    {
        PresentableTinyRtScene scene;
        scene.ready_=true;
        scene.millWaterwheelBlas_.address=1u;
        scene.tlasInstanceDefinitionsValid_=true;
        scene.tlasInstanceCount_=2u;
        auto& wheel=scene.tlasBuiltInstances_[0];
        auto& cup=scene.tlasBuiltInstances_[1];
        wheel.instanceCustomIndex=PresentableTinyRtScene::kMillWaterwheelMetadataIndex;
        cup.instanceCustomIndex=PresentableTinyRtScene::kRoadSilverMetadataIndex;
        wheel.mask=1u;
        cup.mask=0u;
        const bool collected=scene.MillWaterwheelInstanceMask()==1u;
        wheel.mask=0u;
        cup.mask=1u;
        return collected && scene.MillWaterwheelInstanceMask()==0u;
    }

    static bool CheckPrivyRagInstancePublication()
    {
        using horde::gameplay::bellwether::PrivyRagState;
        PresentableTinyRtScene scene;
        scene.privyRagBlas_.address=0xA11CEu;
        std::string diagnostic;
        std::array<VkAccelerationStructureInstanceKHR,3u> instances{};
        const std::array<PrivyRagState,3u> states{{
            PrivyRagState::Available,PrivyRagState::Carried,PrivyRagState::Delivered}};
        bool ok=true;
        for(std::size_t i=0;i<states.size();++i) {
            if(!scene.ApplyPrivyRagInstance(instances[i],states[i],diagnostic)) {
                std::cerr<<"Privy rag instance: "<<diagnostic<<'\n';
                return false;
            }
            const auto& anchor=states[i]==PrivyRagState::Delivered
                ? horde::gameplay::bellwether::kPrivyRagShelf
                : horde::gameplay::bellwether::kPrivyRagBasket;
            const std::uint8_t expectedMask=states[i]==PrivyRagState::Carried?0u:1u;
            const auto& instance=instances[i];
            const auto& matrix=instance.transform.matrix;
            ok &= Require(instance.instanceCustomIndex==PresentableTinyRtScene::kPrivyRagMetadataIndex &&
                instance.accelerationStructureReference==scene.privyRagBlas_.address &&
                instance.mask==expectedMask && matrix[0][0]==1.f && matrix[0][1]==0.f &&
                matrix[0][2]==0.f && matrix[0][3]==anchor[0] && matrix[1][0]==0.f &&
                matrix[1][1]==1.f && matrix[1][2]==0.f && matrix[1][3]==anchor[1] &&
                matrix[2][0]==0.f && matrix[2][1]==0.f && matrix[2][2]==1.f &&
                matrix[2][3]==anchor[2],
                "privy rag follows the exact basket/shelf bottom anchor and masks only while carried");

            horde::gameplay::simulation::SimulationSnapshot snapshot{};
            snapshot.privyRag=states[i];
            const auto frame=BuildRtSceneFrameInputs(snapshot,1.f);
            ok &= Require(frame.privyRag==states[i],
                "simulation frame adapter preserves the privy rag's shared state");

            scene.ready_=true;
            scene.tlasInstanceCount_=1u;
            scene.tlasInstanceDefinitionsValid_=true;
            scene.tlasBuiltInstances_={};
            scene.tlasBuiltInstances_[0]=instance;
            ok &= Require(scene.SubmittedInstanceMask(PresentableTinyRtScene::kPrivyRagMetadataIndex)==expectedMask,
                "submitted rag mask is queryable through the existing metadata-indexed RT evidence API");
        }
        const auto before=instances[0];
        if(scene.ApplyPrivyRagInstance(instances[0],static_cast<PrivyRagState>(255u),diagnostic) ||
            std::memcmp(&before,&instances[0],sizeof(before))!=0)
            return Require(false,"invalid privy rag state must reject publication atomically");
        scene.privyRagBlas_.address=0u;
        return ok;
    }
#if HORDE_RT_ACTOR_WORKER_EXPERIMENT
    static bool CheckActorWorkerRetirement()
    {
        using Worker = horde::scene::assets::SkinnedPbrActorWorker;
        const auto directory = std::filesystem::path(HORDE_RT_SOURCE_DIR) /
            "assets/models/characters/runtime/kit-warden-v1";
        horde::scene::SkinnedClipSet clips;
        clips.clips[0] = {"Warden|idle", true, true};
        clips.clips[1] = {"Warden|walk", true, true};
        clips.clips[2] = {"", false, false}; clips.clips[3] = {"", false, false};
        std::string diagnostic;
        const auto load = [&](PresentableTinyRtScene& scene) {
            return scene.chapterActor_.Load(directory, "kit-warden-lod0.runtime.glb", clips, diagnostic);
        };
        const auto start = [&](PresentableTinyRtScene& scene, Worker::Job& job) {
            scene.chapterPoseWorker_ = std::make_unique<Worker>(scene.chapterActor_);
            Worker::Request request; request.time = .3f; request.identity = 17; request.generation = 9;
            return job.Start(*scene.chapterPoseWorker_, request);
        };
        bool ok = true;
        PresentableTinyRtScene scene;
        if (!load(scene)) return Require(false, diagnostic);
        Worker::Job destroying;
        if (!start(scene, destroying)) return false;
        scene.Destroy(); // Must retire even before the device-null early return.
        ok &= Require(!scene.chapterPoseWorker_ && destroying.Wait().success,
                      "device-null Destroy must join the actor worker");
        Worker::Job moving;
        if (!start(scene, moving)) return false;
        PresentableTinyRtScene moved(std::move(scene));
        ok &= Require(!scene.chapterPoseWorker_ && !moved.chapterPoseWorker_ && moving.Wait().success &&
                      !moved.chapterActor_.Asset().vertices.empty(),
                      "scene move must retire source worker before moving its actor");
        PresentableTinyRtScene destination;
        if (!load(destination)) return false;
        Worker::Job replacing;
        if (!start(destination, replacing)) return false;
        destination = std::move(moved);
        ok &= Require(!destination.chapterPoseWorker_ && replacing.Wait().success &&
                      !destination.chapterActor_.Asset().vertices.empty(),
                      "move into populated scene must retire destination worker");
        Worker::Job reloading;
        if (!start(destination, reloading)) return false;
        const bool loaded = destination.LoadStaticHeldItemAssets("", "missing-actor-worker-test-assets", diagnostic);
        ok &= Require(!loaded && !destination.chapterPoseWorker_ && reloading.Wait().success,
                      "failed asset reload must first retire actor preparation");
        return ok;
    }
#endif
    static bool CheckPlayerUploadCopy(const bool benchmark = false)
    {
        using namespace horde::gameplay::animation;
        using horde::scene::assets::StaticRtVertex;
        PresentableTinyRtScene scene;
        const auto root = std::filesystem::path(HORDE_RT_SOURCE_DIR) / "assets";
        std::string diagnostic;
        const auto matchesTemplate = [](const PresentableTinyRtScene& s) {
            return !s.skinnedPlayerUpload_.empty() &&
                s.skinnedPlayerUpload_.size() == s.productionPlayerAsset_.vertices.size() &&
                std::memcmp(s.skinnedPlayerUpload_.data(), s.productionPlayerAsset_.vertices.data(),
                    s.skinnedPlayerUpload_.size() * sizeof(StaticRtVertex)) == 0;
        };
        if (!scene.LoadStaticHeldItemAssets("", root.string(), diagnostic) || !matchesTemplate(scene))
        { std::cerr << "Player upload initialization: " << diagnostic << '\n'; return false; }
        horde::scene::SkinnedMeshAsset reference;
        if (!reference.LoadClips((root / "models/player/runtime/gothic-traveller-lod0.runtime.glb").string(),
                                 horde::scene::PlayerLocomotionClipSet(), diagnostic)) return false;
        if (!scene.viewmodelAvailable_) return false;
        std::vector<horde::scene::TexturedSkinnedRtVertex> vertices;
        std::vector<horde::scene::SkinnedPbrTangent> tangents;
        const auto repack = [](std::vector<StaticRtVertex>& upload, const auto& source, const auto& sourceTangents) {
            for (std::size_t vertex = 0; vertex < upload.size(); ++vertex)
            {
                std::copy_n(source[vertex].position, 4, upload[vertex].position.begin());
                std::copy_n(source[vertex].normal, 4, upload[vertex].normal.begin());
                std::copy_n(sourceTangents[vertex].tangent, 4, upload[vertex].tangent.begin());
            }
        };
        const auto matchesBytes = [](const std::vector<StaticRtVertex>& left, const std::vector<StaticRtVertex>& right) {
            return left.size() == right.size() &&
                std::memcmp(left.data(), right.data(), left.size() * sizeof(StaticRtVertex)) == 0;
        };
        auto legacy = scene.productionPlayerAsset_.vertices;
        auto viewmodel = scene.viewmodelAsset_.vertices;
        auto legacyViewmodel = viewmodel;
        for (std::uint64_t tick = 1; tick <= 12; ++tick)
        {
            PlayerAnimationSnapshot animation;
            animation.locomotionClip = PlayerLocomotionClip::Walk;
            animation.locomotionBlend = 1.f;
            animation.locomotionTime = static_cast<float>(tick) * .075f;
            animation.locomotionPhaseOffsetSeconds = tick > 6 ? -.15f * static_cast<float>(tick-6) : 0.f;
            animation.crouchPelvisDropMetres = tick % 3 == 0 ? .3f : 0.f;
            for (auto* arm : {&animation.leftIk, &animation.rightIk}) {
                arm->gripX = {{1,0,0}}; arm->gripY = {{0,1,0}}; arm->gripZ = {{0,0,1}};
            }
            horde::scene::SkinnedNodeTransform left{}, right{};
            if (!reference.NodeTransform(horde::scene::SkinnedClip::Walking, animation.locomotionTime,
                                         "LeftArm", left, diagnostic) ||
                !reference.NodeTransform(horde::scene::SkinnedClip::Walking, animation.locomotionTime,
                                         "RightArm", right, diagnostic)) return false;
            const float x = .5f * (left[12] + right[12]);
            const float y = .5f * (left[13] + right[13]);
            const float z = .5f * (left[14] + right[14]);
            animation.leftIk.shoulder = {{x-.36f,y,z}};
            animation.rightIk.shoulder = {{x+.36f,y,z}};
            animation.leftIk.target = {{.16f,1.10f,.35f}}; animation.leftIk.pole = {{1,0,1}};
            animation.rightIk.target = {{-.16f,1.10f,.35f}}; animation.rightIk.pole = {{-1,0,1}};
            bool updated = false;
            if (!scene.playerRenderSlot_.PreparePose(animation, tick, PlayerCpuSkinCadence::Hz60,
                                                    updated, diagnostic, nullptr, &scene.skinnedPlayerUpload_) ||
                !updated) return false;
            const auto& pose = scene.playerRenderSlot_.SolvedPose();
            if (!reference.SkinPlayerPoseUniqueTextured(pose, vertices, tangents, diagnostic) ||
                vertices.size() != legacy.size() || tangents.size() != legacy.size()) return false;
            repack(legacy, vertices, tangents);
            if (!matchesBytes(legacy, scene.skinnedPlayerUpload_))
            { std::cerr << "Player upload byte parity failed at pose " << tick << '\n'; return false; }

            if (!scene.viewmodelSkin_.SkinPlayerPoseStaticPbr(pose, viewmodel, diagnostic) ||
                !scene.viewmodelSkin_.SkinPlayerPoseUniqueTextured(pose, vertices, tangents, diagnostic) ||
                vertices.size() != legacyViewmodel.size() || tangents.size() != legacyViewmodel.size()) return false;
            repack(legacyViewmodel, vertices, tangents);
            if (!matchesBytes(legacyViewmodel, viewmodel))
            { std::cerr << "Viewmodel upload byte parity failed at pose " << tick << '\n'; return false; }

            if (tick == 12)
            {
                const auto prepare = [&](std::vector<StaticRtVertex>& upload) {
                    return scene.playerRenderSlot_.PreparePose(animation, tick, PlayerCpuSkinCadence::Hz60,
                                                               updated, diagnostic, nullptr, &upload);
                };
                auto separateUpload = scene.productionPlayerAsset_.vertices;
                if (!prepare(scene.skinnedPlayerUpload_) || updated ||
                    !prepare(separateUpload) || !updated || !matchesBytes(legacy, separateUpload)) return false;
                separateUpload.pop_back();
                if (prepare(separateUpload) || updated ||
                    scene.viewmodelSkin_.SkinPlayerPoseStaticPbr(pose, {}, diagnostic)) return false;
            }
        }
        if (benchmark)
        {
            // Keep the previous repack measurement available as a reference.
            if (!reference.SkinPlayerPoseUniqueTextured(scene.playerRenderSlot_.SolvedPose(),
                    vertices, tangents, diagnostic) || vertices.size() != legacy.size() ||
                tangents.size() != legacy.size()) return false;
            constexpr unsigned inner = 16, samples = 301;
            for (unsigned i = 0; i < 64; ++i)
                repack(legacy, vertices, tangents);
            std::cout << "player_upload_copy_us=[";
            for (unsigned i = 0; i < samples; ++i) {
                const auto begin = std::chrono::steady_clock::now();
                for (unsigned j = 0; j < inner; ++j)
                    repack(legacy, vertices, tangents);
                const double us = std::chrono::duration<double,std::micro>(
                    std::chrono::steady_clock::now()-begin).count() / inner;
                std::cout << (i ? "," : "") << us;
            }
            std::cout << "]\nvertices=" << legacy.size() << " bytes=" << legacy.size()*sizeof(StaticRtVertex)
                      << " calls_per_sample=" << inner << '\n';
        }
        // Same-count reload must replace all static fields, not trust size/empty.
        scene.skinnedPlayerUpload_ = legacy;
        for (auto& v : scene.skinnedPlayerUpload_) v.uv0 = {{91,92,93,94}};
        if (!scene.LoadStaticHeldItemAssets("", root.string(), diagnostic) || !matchesTemplate(scene))
        { std::cerr << "Same-count reload: " << diagnostic << '\n'; return false; }
        PresentableTinyRtScene destination;
        destination.productionPlayerAsset_.vertices.resize(3);
        destination.skinnedPlayerUpload_.resize(3);
        destination = std::move(scene);
        if (!matchesTemplate(destination)) { std::cerr << "Destination move lost template\n"; return false; }
        auto* same = &destination;
        destination = std::move(*same);
        if (!matchesTemplate(destination)) { std::cerr << "Self-move lost template\n"; return false; }
        // Exercise the device-owned destroy branch through this fixture's Vulkan
        // stubs. CPU-only Destroy intentionally returns before asset retirement.
        destination.device_ = FakeHandle<VkDevice>(9999u);
        destination.Destroy();
        if (!destination.skinnedPlayerUpload_.empty() || !destination.productionPlayerAsset_.vertices.empty())
        { std::cerr << "Destroy retained template\n"; return false; }
        if (!destination.LoadStaticHeldItemAssets("", root.string(), diagnostic) || !matchesTemplate(destination))
        { std::cerr << "Destroy/reload: " << diagnostic << '\n'; return false; }
        if (destination.LoadStaticHeldItemAssets("", "", diagnostic) || !destination.skinnedPlayerUpload_.empty())
        { std::cerr << "Failed reload retained template\n"; return false; }
        return true;
    }

    static bool CheckProceduralSurfaceReadiness()
    {
        using namespace horde::gameplay::simulation;
        PresentableTinyRtScene scene;
        scene.ready_=true;scene.developmentWorldRoute_=true;scene.developmentRescueJourney_=true;
        scene.worldRouteGeometry_.valid=true;
        scene.vertexBuffer_.memory=FakeHandle<VkDeviceMemory>(101);
        scene.indexBuffer_.memory=FakeHandle<VkDeviceMemory>(102);
        scene.blas_.handle=FakeHandle<VkAccelerationStructureKHR>(103);
        scene.tlas_.handle=FakeHandle<VkAccelerationStructureKHR>(104);
        scene.rescueWorldUpdateScratch_.buffer=FakeHandle<VkBuffer>(105);
        scene.rescueWorldVertices_.resize(3);
        scene.rescueWorldPrimitiveCount_=100;
        scene.finaleRoofSurfaceBase_=100;scene.finaleRoofSurfaceCount_=72;
        scene.rescueWorldSurfaceCodes_.resize(172);
        const TriangleSupportSurface::Triangle triangle{{{{0,0,0},{0,0,1},{1,0,0}}},SupportSurface::Stone};
        std::string diagnostic;
        scene.chapterTerrainSurface_=TriangleSupportSurface::Build(std::span(&triangle,1),diagnostic);
        const WorldZoneToken token{1,WorldZoneId::TombExterior};
        bool ok=scene.WorldZoneReadiness(token)==ZoneReadiness::Ready;
        scene.rescueWorldSurfaceCodes_.pop_back();
        ok &= scene.WorldZoneReadiness(token)==ZoneReadiness::Preparing;
        scene.rescueWorldSurfaceCodes_.push_back(0);
        ++scene.finaleRoofSurfaceBase_;
        ok &= scene.WorldZoneReadiness(token)==ZoneReadiness::Preparing;
        --scene.finaleRoofSurfaceBase_;scene.finaleRoofSurfaceCount_=0;
        ok &= scene.WorldZoneReadiness(token)==ZoneReadiness::Preparing;
        return ok; // Synthetic handles have no device and cannot destroy Vulkan resources.
    }

    static bool CheckStaticGroupingSemantics()
    {
        using horde::scene::assets::StaticMeshAsset;
        using horde::scene::assets::CoalesceAdjacentWorldBakedPrimitives;
        StaticMeshAsset source;
        source.vertices.resize(9u);
        for(std::size_t i=0;i<source.vertices.size();++i) {
            source.vertices[i].position={{static_cast<float>(i),0.f,1.f,1.f}};
            source.vertices[i].normal={{0.f,1.f,0.f,0.f}};
            source.vertices[i].uv0={{static_cast<float>(i)/9.f,0.f,0.f,0.f}};
        }
        source.indices={0,1,2,0,1,2,0,1,2};
        source.materials.resize(2);
        source.nodeTransforms.resize(1);
        source.primitives={{0,0,3,0,0},{3,3,3,0,0},{6,6,3,1,0}};
        auto tuples=[](const StaticMeshAsset& asset) {
            std::vector<std::array<std::uint32_t,4>> result;
            for(const auto& p:asset.primitives) for(std::size_t n=0;n<p.indexCount;n+=3)
                result.push_back({{p.vertexOffset+asset.indices[p.indexOffset+n],
                    p.vertexOffset+asset.indices[p.indexOffset+n+1],
                    p.vertexOffset+asset.indices[p.indexOffset+n+2],p.materialIndex}});
            return result;
        };
        const auto before=tuples(source);
        const auto oldVertices=source.vertices;
        auto grouped=source;
        std::string diagnostic;
        bool ok=CoalesceAdjacentWorldBakedPrimitives(grouped,diagnostic) &&
            grouped.primitives.size()==2 && tuples(grouped)==before &&
            grouped.vertices.size()==oldVertices.size() &&
            std::memcmp(grouped.vertices.data(),oldVertices.data(),oldVertices.size()*sizeof(oldVertices[0]))==0;
        ok &= CoalesceAdjacentWorldBakedPrimitives(grouped,diagnostic) &&
            grouped.primitives.size()==2 && tuples(grouped)==before;
        auto invalid=source;invalid.indices[3]=99u;
        const auto invalidIndices=invalid.indices;
        ok &= !CoalesceAdjacentWorldBakedPrimitives(invalid,diagnostic) &&
            invalid.indices==invalidIndices && invalid.primitives.size()==source.primitives.size();
        return ok;
    }

    static bool CheckWorldMaterialPaletteSemantics()
    {
        const auto shared=MakeRtWorldMaterialPalette(true);
        const auto preview=MakeRtWorldMaterialPalette(false);
        bool ok=shared.count==2u && preview.count==1u;
        for(std::uint32_t surface=0u;surface<6u;++surface) {
            RtMaterialGpu legacy{};
            legacy.baseColorFactor={{1.f,1.f,1.f,1.f}};
            legacy.normalScaleUvScaleBlend={{1.f,.42f,.42f,.34f}};
            if(surface==5u) {legacy.baseColorFactor={{.24f,.52f,.19f,1.f}};
                            legacy.normalScaleUvScaleBlend[0]=0.f;}
            const auto& selected=shared.records[surface==5u?1u:0u];
            ok &= std::memcmp(&legacy,&selected,sizeof(legacy))==0;
            for(std::uint32_t normal=0u;normal<6u;++normal) {
                const auto oldCode=surface|(normal<<8u)|((26u+surface+1u)<<16u);
                const auto nextCode=surface|(normal<<8u)|
                    ((surface==5u?32u:AuthoredWorldMaterialIndexPlusOne(30u,surface))<<16u);
                ok &= (oldCode&0xffffu)==(nextCode&0xffffu);
            }
        }
        ok &= AuthoredWorldMaterialIndexPlusOne(30u,5u)==0u &&
              AuthoredWorldMaterialIndexPlusOne(30u,99u)==0u;
        return ok;
    }

    static bool CheckDevelopmentStaticAdmission()
    {
        bool all=true;
        for(const bool compiledHigh:{false,true}) {
        PresentableTinyRtScene scene;
        scene.sceneProfile_=RtSceneProfile::Showcase;
        scene.SetDevelopmentRescueJourney(true);
        std::string diagnostic;
        if(compiledHigh) {
            RtPipelineBundlePreflight preflight;
            RtPipelineBundleDestroyApi destroy;
            destroy.gpuResources=&scene.gpuResources_;
            destroy.destroyBuffer=[](void*,RtGpuResources*,RtGpuBuffer&,RtPipelineOwnedBuffer) noexcept {};
            destroy.destroyPipeline=[](void*,VkPipeline&,RtMaterialStrategy) noexcept {};
            destroy.destroyPipelineLayout=[](void*,VkPipelineLayout&) noexcept {};
            destroy.destroyDescriptorPool=[](void*,VkDescriptorPool&) noexcept {};
            destroy.destroyDescriptorSetLayout=[](void*,VkDescriptorSetLayout&) noexcept {};
            if(!ResolveCompiledRtPipelineBundlePreflight(preflight,diagnostic) ||
                !scene.pipelineBundle_.AdoptPreflight(std::move(preflight),destroy,diagnostic)) return false;
        }
        const auto root=(std::filesystem::path(HORDE_RT_SOURCE_DIR)/"assets").string();
        if(!scene.LoadStaticHeldItemAssets("",root,diagnostic)) {
            std::cerr<<"Real development static admission: "<<diagnostic<<'\n';
            return false;
        }
        const auto idleWaterwheel=BellwetherWaterwheelWorldFromModel(0.f);
        const auto quarterTurnWaterwheel=BellwetherWaterwheelWorldFromModel(1.57079632679f);
        bool ok=Require(idleWaterwheel.has_value() && quarterTurnWaterwheel.has_value() &&
            !BellwetherWaterwheelWorldFromModel(std::numeric_limits<float>::infinity()).has_value(),
            "waterwheel pivot transform rejects nonfinite input and builds finite idle/rotated frames");
        if(idleWaterwheel && quarterTurnWaterwheel) {
            ok &= Require(std::abs((*idleWaterwheel)[3]-137.2f)<1.e-5f &&
                std::abs((*idleWaterwheel)[7]+21.10f)<1.e-5f &&
                std::abs((*idleWaterwheel)[11]-109.35f)<1.e-5f &&
                std::abs((*idleWaterwheel)[5]-1.f)<1.e-5f &&
                std::abs((*quarterTurnWaterwheel)[5])<1.e-5f &&
                std::abs((*quarterTurnWaterwheel)[6]+1.f)<1.e-5f &&
                std::abs((*quarterTurnWaterwheel)[9]-1.f)<1.e-5f &&
                std::abs((*quarterTurnWaterwheel)[10])<1.e-5f,
                "waterwheel TLAS transform rotates rigidly around the surveyed X-axis centre");
        }
        horde::gameplay::simulation::SimulationSnapshot angleSnapshot{};
        angleSnapshot.millWaterwheelAngleRadians=.625f;
        const auto adaptedWheelFrame=BuildRtSceneFrameInputs(angleSnapshot,1.f);
        ok &= Require(std::abs(adaptedWheelFrame.millWaterwheelAngleRadians-.625f)<1.e-6f,
            "simulation frame adapter carries the authoritative waterwheel angle");
        const auto counts=scene.staticMeshSlot_.TextureArrayCounts();
        const std::array<std::uint32_t,4> layers{{counts.baseColor,counts.normal,counts.orm,counts.emissive}};
        // The admitted Kit maps append one family after the terrain and roof tiles;
        // Kit is the sole mapped emissive owner, replacing the unused fallback.
        ok &= layers==std::array<std::uint32_t,4>{{19,16,16,1}};
        const auto& materials=scene.staticMeshSlot_.Materials();
        const auto& primitives=scene.staticMeshSlot_.PrimitiveMetadata();
        std::cout<<"Actual development static admission materials="<<materials.size()
            <<" primitives="<<primitives.size()<<" layers="<<layers[0]<<","<<layers[1]
            <<","<<layers[2]<<","<<layers[3]<<'\n';
        ok &= materials.size()<=kRtMaterialCapacity && primitives.size()<=kRtPrimitiveMetadataCapacity;
        ok &= materials.size()+MakeRtWorldMaterialPalette(true).count<=kRtMaterialCapacity;
        ok &= materials.size()==45u && primitives.size()==
            (scene.pipelineBundle_.Request().quality==DielectricQuality::High?54u:53u);
        ok &= scene.chapterTerrainSurface_ &&
            scene.chapterTerrainSurface_->TriangleCount()==39266u+horde::scene::kBellwetherGroundTriangles;
        const auto& instances=scene.staticMeshSlot_.InstanceMetadata();
        const auto& window=instances[PresentableTinyRtScene::kChapterWindowMetadataIndex];
        ok &= instances[9u].primitiveCount==0u && instances[25u].primitiveCount==1u &&
            window.primitiveCount==1u && window.stableObjectId==0x42303157u &&
            window.primitiveBase<primitives.size() &&
            primitives[window.primitiveBase].materialIndex<materials.size() &&
            (materials[primitives[window.primitiveBase].materialIndex].materialFlags[0] &
                static_cast<std::uint32_t>(RtMaterialFlag::CertifiedClosedVolume));
        const auto& drive=instances[PresentableTinyRtScene::kMillDriveMetadataIndex];
        ok &= Require(drive.primitiveCount==1u && drive.assetIndex!=window.assetIndex &&
              drive.primitiveBase<primitives.size() &&
              scene.millDriveAsset_.primitives.size()==3u &&
              scene.millDriveAsset_.indices.size()==(384u+2180u)*3u,
              "drive source remains primitive zero in a three-primitive shared owner");
        const auto& waterwheel=instances[PresentableTinyRtScene::kMillWaterwheelMetadataIndex];
        ok &= Require(waterwheel.primitiveCount==PresentableTinyRtScene::kMillWaterwheelPrimitiveCount &&
              waterwheel.primitiveBase==drive.primitiveBase+drive.primitiveCount &&
              waterwheel.assetIndex==drive.assetIndex && waterwheel.stableObjectId==0x42303557u &&
              scene.millWaterwheelAsset_.primitives.size()==2u &&
              scene.millWaterwheelAsset_.indices.size()==2180u*3u &&
              scene.millWaterwheelAsset_.vertices.size()==4252u,
              "waterwheel retains two separate packed primitive ranges and its admitted GLB contract");
        const auto& rag=instances[PresentableTinyRtScene::kPrivyRagMetadataIndex];
        ok &= Require(rag.primitiveCount==1u && rag.assetIndex!=drive.assetIndex &&
              rag.assetIndex<kRtStaticAssetCapacity && rag.stableObjectId==0x42303752u &&
              rag.flags==static_cast<std::uint32_t>(RtInstanceFlag::StaticPbr) &&
              rag.primitiveBase<primitives.size() && scene.privyRagAsset_.primitives.size()==1u &&
              scene.privyRagAsset_.materials.size()==1u && scene.privyRagAsset_.vertices.size()==122u &&
              scene.privyRagAsset_.indices.size()==horde::gameplay::bellwether::kPrivyRagTriangles*3u &&
              scene.privyRagAsset_.materials.front().name=="HordePrivyLinen",
              "privy rag owns one appended static asset and its exact 56-triangle linen source");
        if(rag.primitiveBase<primitives.size()) {
            const auto materialIndex=primitives[rag.primitiveBase].materialIndex;
            const auto opaqueUntexturedFlags=static_cast<std::uint32_t>(RtMaterialFlag::Alpha) |
                static_cast<std::uint32_t>(RtMaterialFlag::Transmission) |
                static_cast<std::uint32_t>(RtMaterialFlag::BaseColorTexture) |
                static_cast<std::uint32_t>(RtMaterialFlag::NormalTexture) |
                static_cast<std::uint32_t>(RtMaterialFlag::OrmTexture) |
                static_cast<std::uint32_t>(RtMaterialFlag::EmissiveTexture);
            ok &= Require(materialIndex<materials.size() &&
                (materials[materialIndex].materialFlags[0]&opaqueUntexturedFlags)==0u,
                "HordePrivyLinen uses an opaque untextured material row without a shader-special flag");
        } else ok=false;
        {
            using namespace horde::scene::assets;
            const auto millDirectory=std::filesystem::path(root)/"models/world/runtime/bellwether-tavern-v1";
            AssetManifest ragManifest;StaticMeshAsset originalRag;
            if(!AssetManifest::Load(millDirectory/"privy-rag.manifest.json",ragManifest,diagnostic) ||
               !StaticMeshAsset::Load(millDirectory/"privy-rag.glb",ragManifest,originalRag,diagnostic)) return false;
            if(originalRag.primitives.size()!=1u || originalRag.nodeTransforms.empty() ||
               originalRag.primitives.front().nodeTransformIndex>=originalRag.nodeTransforms.size() ||
               originalRag.materials.size()!=1u)return false;
            const auto& sourcePrimitive=originalRag.primitives.front();
            const auto& sourceNode=originalRag.nodeTransforms[sourcePrimitive.nodeTransformIndex];
            bool identity=sourceNode.name=="BellwetherCleanRag";
            for(std::size_t row=0;row<4u;++row)for(std::size_t column=0;column<4u;++column)
                identity &= std::abs(sourceNode.world[row*4u+column]-(row==column?1.f:0.f))<1.e-6f;
            ok &= Require(identity &&
                sourcePrimitive.indexCount==horde::gameplay::bellwether::kPrivyRagTriangles*3u &&
                std::memcmp(scene.privyRagAsset_.vertices.data(),originalRag.vertices.data(),
                    originalRag.vertices.size()*sizeof(StaticRtVertex))==0 &&
                std::memcmp(scene.privyRagAsset_.indices.data(),originalRag.indices.data(),
                    originalRag.indices.size()*sizeof(std::uint32_t))==0,
                "runtime rag source preserves its identity node and all authored vertex/index bytes");
            const auto& sourceMaterial=originalRag.materials.front();
            ok &= Require(sourceMaterial.name=="HordePrivyLinen" && sourceMaterial.baseColorTexture<0 &&
                sourceMaterial.normalTexture<0 && sourceMaterial.ormTexture<0 && sourceMaterial.emissiveTexture<0 &&
                sourceMaterial.transmissionFactor==0.f && sourceMaterial.metallicFactor==0.f &&
                std::abs(sourceMaterial.baseColorFactor[0]-.82f)<.001f &&
                std::abs(sourceMaterial.baseColorFactor[1]-.74f)<.001f &&
                std::abs(sourceMaterial.baseColorFactor[2]-.58f)<.001f &&
                std::abs(sourceMaterial.roughnessFactor-.94f)<.001f,
                "HordePrivyLinen retains its light opaque linen factors without texture maps");
        }
        {
            // Model the complete accepted Bellwether tail without creating GPU
            // objects. Drive and wheel remain separate BLAS/TLAS identities,
            // while their packed CPU source shares one static-asset owner.
            scene.roadStoneBlas_.address=1u;
            scene.waysideCoverBlas_.address=1u;
            scene.waysideRegisterBlas_.address=1u;
            scene.tavernDoorBlas_.address=1u;
            scene.millDriveBlas_.address=1u;
            scene.millWaterwheelBlas_.address=1u;
            const auto& silver=instances[PresentableTinyRtScene::kRoadSilverMetadataIndex];
            ok &= Require(silver.primitiveCount==1u && silver.stableObjectId==0x42305343u &&
                silver.assetIndex!=rag.assetIndex && silver.primitiveBase<primitives.size() &&
                scene.roadSilverAsset_.materials.size()==1u && scene.roadSilverAsset_.materials.front().metallicFactor>=.8f,
                "the collectible silverware owns its opaque metallic surface and a separate static mesh");
            scene.roadSilverBlas_.address=1u;
            scene.privyRagBlas_.address=1u;
            scene.dielectricFixtureBlas_.address=1u;
            scene.stockHeadBlas_[0].address=2u;
            scene.stockHeadBlas_[1].address=3u;
            const auto& pig = instances[PresentableTinyRtScene::kFirstStockHeadMetadataIndex];
            const auto& hen = instances[PresentableTinyRtScene::kFirstStockHeadMetadataIndex+1u];
            horde::gameplay::bellwether::StockHeadPoses poses{};
            poses[2].pitchRadians = -.2f;
            std::array<VkAccelerationStructureInstanceKHR, 3> stock{};
            ok &= Require(pig.primitiveCount==2u && hen.primitiveCount==3u && pig.assetIndex==hen.assetIndex &&
                scene.ApplyStockHeadInstances(stock, poses, diagnostic) &&
                stock[0].accelerationStructureReference==2u && stock[1].accelerationStructureReference==3u &&
                stock[2].accelerationStructureReference==3u && stock[0].instanceCustomIndex!=stock[1].instanceCustomIndex &&
                stock[1].instanceCustomIndex==stock[2].instanceCustomIndex &&
                stock[0].mask==1u && stock[1].mask==1u && stock[2].mask==1u &&
                stock[1].transform.matrix[1][0]==0.f && stock[2].transform.matrix[1][0]<-.19f,
                "both hens share the same visible BLAS but use independent fixed-tick poses");
            const auto chapterTail=scene.ChapterTailInstanceCount();
            const std::uint32_t currentProfileTlasCount=PresentableTinyRtScene::kOrdinaryTlasInstanceCount+
                64u+12u+chapterTail;
            constexpr std::uint32_t fullBellwetherTailCount=11u+1u+
                static_cast<std::uint32_t>(kAdditionalChapterActorCapacity);
            constexpr std::uint32_t fullBellwetherTlasCount=
                PresentableTinyRtScene::kOrdinaryTlasInstanceCount+64u+12u+fullBellwetherTailCount;
            std::array<bool,kRtStaticAssetCapacity> usedAssets{},usedAssetsWithoutRag{};
            for(std::size_t index=0;index<instances.size();++index) {
                const auto& row=instances[index];
                if(!row.primitiveCount)continue;
                if(row.assetIndex>=usedAssets.size()) {ok=false;continue;}
                usedAssets[row.assetIndex]=true;
                if(index!=PresentableTinyRtScene::kPrivyRagMetadataIndex)
                    usedAssetsWithoutRag[row.assetIndex]=true;
            }
            const auto uniqueAssetCount=std::count(usedAssets.begin(),usedAssets.end(),true);
            const auto baselineAssetCount=std::count(usedAssetsWithoutRag.begin(),usedAssetsWithoutRag.end(),true);
            ok &= Require(chapterTail==11u+(scene.chapterActorReady_ && scene.dielectricFixtureBlas_.address?1u:0u)+
                    scene.chapterResidentSources_.size() &&
                currentProfileTlasCount<=kRtTlasInstanceCapacity &&
                fullBellwetherTlasCount==121u && fullBellwetherTlasCount<=kRtTlasInstanceCapacity &&
                kRtTlasInstanceCapacity-fullBellwetherTlasCount==1u,
                "full Bellwether tail includes the silverware, three livestock poses and two residents at 121 of 122 TLAS slots");
            ok &= Require(uniqueAssetCount==baselineAssetCount+1u &&
                uniqueAssetCount<=kRtStaticAssetCapacity && baselineAssetCount<=25u,
                "the privy rag and shared head source fit the static asset roster");
            scene.roadStoneBlas_.address=0u;
            scene.waysideCoverBlas_.address=0u;
            scene.waysideRegisterBlas_.address=0u;
            scene.tavernDoorBlas_.address=0u;
            scene.millDriveBlas_.address=0u;
            scene.millWaterwheelBlas_.address=0u;
            scene.privyRagBlas_.address=0u;
            scene.roadSilverBlas_.address=0u;
            scene.dielectricFixtureBlas_.address=0u;
            scene.stockHeadBlas_={};
        }
        const auto& ring=instances[PresentableTinyRtScene::kAttackWarningMetadataIndex];
        const auto& flask=instances[PresentableTinyRtScene::kHealingFlaskMetadataIndex];
        const auto& stone=instances[PresentableTinyRtScene::kRoadStoneMetadataIndex];
        const auto& cover=instances[PresentableTinyRtScene::kWaysideCoverMetadataIndex];
        ok &= cover.primitiveCount==1u && cover.assetIndex!=stone.assetIndex && cover.stableObjectId==0x4230394cu &&
              scene.waysideCoverAsset_.indices.size()==horde::scene::kWaysideCoverTriangles*3;
        const auto& ledger=instances[PresentableTinyRtScene::kWaysideRegisterMetadataIndex];
        ok &= ledger.primitiveCount==2u && ledger.assetIndex!=cover.assetIndex &&
              ledger.stableObjectId==0x42303952u &&
              scene.waysideRegisterAsset_.indices.size()==horde::scene::kWaysideRegisterTriangles*3;
        const auto& door=instances[PresentableTinyRtScene::kTavernDoorMetadataIndex];
        ok &= door.primitiveCount==2u && door.assetIndex!=ledger.assetIndex &&
              door.stableObjectId==0x42303144u &&
              scene.tavernDoorAsset_.indices.size()==horde::gameplay::bellwether::kSouthDoorTriangles*3;
        {
            using namespace horde::scene::assets;
            const auto millDirectory=std::filesystem::path(root)/"models/world/runtime/bellwether-tavern-v1";
            AssetManifest driveManifest,waterwheelManifest;
            StaticMeshAsset originalDrive,originalWaterwheel;
            if(!AssetManifest::Load(millDirectory/"mill-bench-drive.manifest.json",driveManifest,diagnostic) ||
               !StaticMeshAsset::Load(millDirectory/"mill-bench-drive.glb",driveManifest,originalDrive,diagnostic) ||
               !AssetManifest::Load(millDirectory/"mill-waterwheel.manifest.json",waterwheelManifest,diagnostic) ||
               !StaticMeshAsset::Load(millDirectory/"mill-waterwheel.glb",waterwheelManifest,originalWaterwheel,diagnostic)) return false;
            const auto& combined=scene.millDriveAsset_;
            ok &= Require(originalDrive.primitives.size()==PresentableTinyRtScene::kMillDrivePrimitiveCount &&
                originalWaterwheel.primitives.size()==PresentableTinyRtScene::kMillWaterwheelPrimitiveCount &&
                combined.vertices.size()==originalDrive.vertices.size()+originalWaterwheel.vertices.size() &&
                combined.indices.size()==originalDrive.indices.size()+originalWaterwheel.indices.size() &&
                combined.nodeTransforms.size()==originalDrive.nodeTransforms.size()+originalWaterwheel.nodeTransforms.size() &&
                combined.materials.size()==originalDrive.materials.size()+originalWaterwheel.materials.size(),
                "runtime wheel and drive sources keep bounded GLB counts after range composition");
            ok &= Require(std::memcmp(combined.vertices.data(),originalDrive.vertices.data(),
                    originalDrive.vertices.size()*sizeof(StaticRtVertex))==0 &&
                std::memcmp(combined.indices.data(),originalDrive.indices.data(),
                    originalDrive.indices.size()*sizeof(std::uint32_t))==0 &&
                std::memcmp(combined.vertices.data()+originalDrive.vertices.size(),originalWaterwheel.vertices.data(),
                    originalWaterwheel.vertices.size()*sizeof(StaticRtVertex))==0 &&
                std::memcmp(combined.indices.data()+originalDrive.indices.size(),originalWaterwheel.indices.data(),
                    originalWaterwheel.indices.size()*sizeof(std::uint32_t))==0,
                "range composition preserves every source vertex and index byte");
            const auto& drivePrimitive=combined.primitives.front();
            const auto& originalDrivePrimitive=originalDrive.primitives.front();
            ok &= Require(drivePrimitive.vertexOffset==originalDrivePrimitive.vertexOffset &&
                drivePrimitive.indexOffset==originalDrivePrimitive.indexOffset &&
                drivePrimitive.indexCount==originalDrivePrimitive.indexCount &&
                drivePrimitive.materialIndex==originalDrivePrimitive.materialIndex &&
                drivePrimitive.nodeTransformIndex==originalDrivePrimitive.nodeTransformIndex,
                "original drive primitive and node range remain unchanged at source index zero");
            for(std::size_t i=0;i<originalWaterwheel.primitives.size();++i) {
                const auto& source=originalWaterwheel.primitives[i];
                const auto& packed=combined.primitives[PresentableTinyRtScene::kMillWaterwheelPrimitiveOffset+i];
                ok &= Require(packed.vertexOffset==originalDrive.vertices.size()+source.vertexOffset &&
                    packed.indexOffset==originalDrive.indices.size()+source.indexOffset &&
                    packed.indexCount==source.indexCount &&
                    packed.materialIndex==originalDrive.materials.size()+source.materialIndex &&
                    packed.nodeTransformIndex==originalDrive.nodeTransforms.size()+source.nodeTransformIndex,
                    "waterwheel primitive offsets remain disjoint from the existing drive BLAS range");
            }
            for(std::size_t i=0;i<originalDrive.nodeTransforms.size();++i)
                ok &= combined.nodeTransforms[i].name==originalDrive.nodeTransforms[i].name &&
                    combined.nodeTransforms[i].world==originalDrive.nodeTransforms[i].world;
            for(std::size_t i=0;i<originalWaterwheel.nodeTransforms.size();++i) {
                const auto& packed=combined.nodeTransforms[originalDrive.nodeTransforms.size()+i];
                ok &= packed.name==originalWaterwheel.nodeTransforms[i].name &&
                    packed.world==originalWaterwheel.nodeTransforms[i].world;
            }
        }
        ok &= ring.primitiveCount==1u && flask.primitiveCount==1u && ring.assetIndex!=flask.assetIndex &&
              ring.primitiveBase!=flask.primitiveBase &&
              scene.attackWarningRingAsset_.vertices.size()==32u && scene.attackWarningRingAsset_.indices.size()==96u &&
              scene.healingFlaskAsset_.vertices.size()==242u && scene.healingFlaskAsset_.indices.size()==1152u;
        ok &= stone.primitiveCount==1u && stone.assetIndex!=ring.assetIndex && stone.assetIndex!=flask.assetIndex &&
              stone.flags==static_cast<std::uint32_t>(RtInstanceFlag::StaticPbr) &&
              scene.roadStoneAsset_.vertices.size()==113u && scene.roadStoneAsset_.indices.size()==126u;
        if(ring.primitiveBase<primitives.size() && flask.primitiveBase<primitives.size()) {
            const auto ringMaterial=primitives[ring.primitiveBase].materialIndex;
            const auto flaskMaterial=primitives[flask.primitiveBase].materialIndex;
            ok &= ringMaterial!=flaskMaterial && ringMaterial<materials.size() && flaskMaterial<materials.size();
        } else ok=false;
        const auto kitMaterial=primitives[instances[25u].primitiveBase].materialIndex;
        std::size_t emissiveOwners=0u;
        for(std::size_t i=0;i<materials.size();++i) {
            if((materials[i].materialFlags[0] &
                static_cast<std::uint32_t>(RtMaterialFlag::EmissiveTexture))==0u) continue;
            ++emissiveOwners;
            ok &= i==kitMaterial;
        }
        ok &= emissiveOwners==1u;
        const auto row=[&](const auto& asset,std::uint32_t owner,std::size_t offset,std::string_view finish) {
            const auto& metadata=instances[owner];
            for(std::size_t i=0;i<metadata.primitiveCount;++i) {
                if(asset.materials[asset.primitives[offset+i].materialIndex].name==finish)
                    return primitives[metadata.primitiveBase+i].materialIndex;
            }
            return kRtMaterialCapacity;
        };
        const auto marketLinen=row(scene.collapseStaticAsset_,PresentableTinyRtScene::kCollapseInstanceIndex,0u,"HordePrivyLinen");
        ok &= Require(marketLinen<materials.size() && rag.primitiveBase<primitives.size() &&
            marketLinen==primitives[rag.primitiveBase].materialIndex,
            "the market canopies and the linen rag share the same opaque GPU material row");
        const auto tiles=row(scene.collapseStaticAsset_,PresentableTinyRtScene::kCollapseInstanceIndex,0u,"HordeVillageRoofTiles");
        ok &= Require(tiles<materials.size() &&
            materials[tiles].textureLayers==std::array<std::uint32_t,4>{17u,14u,14u,0u} &&
            materials[kitMaterial].textureLayers==std::array<std::uint32_t,4>{18u,15u,15u,0u},
            "roof tile maps follow the terrain in all three arrays and Kit retains his separate maps");
        for(const char* family:{"ChestWood","BlackIron"}) {
            const auto base=row(scene.gothicChestBaseAsset_,5u,0u,family);
            const auto lid=row(scene.gothicChestLidAsset_,6u,0u,family);
            const auto wheel=row(scene.millDriveAsset_,PresentableTinyRtScene::kMillWaterwheelMetadataIndex,
                PresentableTinyRtScene::kMillWaterwheelPrimitiveOffset,family);
            ok &= Require(base<materials.size() && base==lid && base==wheel &&
                base!=scene.dielectricFixtureMaterialIndex_,
                "waterwheel ChestWood and BlackIron reuse the admitted immutable atlas/material rows");
        }
        const auto oak=row(scene.gothicChestBaseAsset_,5u,0u,"ChestWood");
        const auto townOak=row(scene.collapseStaticAsset_,PresentableTinyRtScene::kCollapseInstanceIndex,0u,"HordeTavernTimber");
        const auto doorOak=row(scene.tavernDoorAsset_,PresentableTinyRtScene::kTavernDoorMetadataIndex,0u,"HordeTavernTimber");
        const auto pottery=row(scene.collapseStaticAsset_,PresentableTinyRtScene::kCollapseInstanceIndex,0u,"TombEarthenware");
        const auto woodMaps=static_cast<std::uint32_t>(RtMaterialFlag::BaseColorTexture) |
            static_cast<std::uint32_t>(RtMaterialFlag::NormalTexture) | static_cast<std::uint32_t>(RtMaterialFlag::OrmTexture);
        ok &= Require(oak<materials.size() && townOak==oak && doorOak==oak && pottery<materials.size() &&
            pottery!=oak && (materials[oak].materialFlags[0]&woodMaps)==woodMaps &&
            (materials[pottery].materialFlags[0]&woodMaps)==0,
            "the town joinery and south door share the resident wood maps while the pottery keeps its own surface");
        // These are separately owned rigid props. Grouping their baked node
        // geometry must preserve every vertex/triangle and every grip/latch
        // socket; source files and the articulated lantern-body owner stay intact.
        for(const auto& candidate:std::array<std::pair<const char*,const horde::scene::assets::StaticMeshAsset*>,2>{{
                {"gothic-chest-base",&scene.gothicChestBaseAsset_},
                {"reward-lantern-ring",&scene.rewardLanternRingAsset_}}}) {
            using namespace horde::scene::assets;
            const auto directory=std::filesystem::path(root)/"models/props/runtime"/candidate.first;
            AssetManifest manifest;StaticMeshAsset original;
            if(!AssetManifest::Load(directory/"asset.manifest.json",manifest,diagnostic)||
               !StaticMeshAsset::Load(directory/(std::string(candidate.first)+"-lod0.runtime.glb"),manifest,original,diagnostic)) return false;
            const auto& grouped=*candidate.second;
            const auto tuples=[](const StaticMeshAsset& asset) {
                std::vector<std::array<std::uint32_t,4>> result;
                for(const auto& p:asset.primitives)for(std::size_t n=0;n<p.indexCount;n+=3)
                    result.push_back({p.vertexOffset+asset.indices[p.indexOffset+n],
                        p.vertexOffset+asset.indices[p.indexOffset+n+1],
                        p.vertexOffset+asset.indices[p.indexOffset+n+2],p.materialIndex});
                return result;
            };
            ok &= original.primitives.size()==grouped.primitives.size()+1 && tuples(original)==tuples(grouped) &&
                  original.vertices.size()==grouped.vertices.size() && original.sockets.size()==grouped.sockets.size();
            if(original.vertices.size()==grouped.vertices.size())
                ok &= std::memcmp(original.vertices.data(),grouped.vertices.data(),original.vertices.size()*sizeof(StaticRtVertex))==0;
            for(std::size_t i=0;i<original.sockets.size()&&i<grouped.sockets.size();++i)
                ok &= original.sockets[i].name==grouped.sockets[i].name&&original.sockets[i].world==grouped.sockets[i].world&&
                      original.sockets[i].nodeTransformIndex==grouped.sockets[i].nodeTransformIndex;
        }
        const auto terrain = scene.ChapterTerrainSurface();
        const auto sourceBytes=scene.CachedStaticGeometryPayloadBytes();
        ok &= Require(sourceBytes>0u && sourceBytes==scene.staticMeshSlot_.PayloadBytes(), "pinned source payload matches admitted chapter");
        RtStaticMeshCopy cpu;
        ok &= Require(cpu.Begin(scene.fullStaticGeometrySource_,diagnostic), "native pinned source begins copy");
        unsigned copyTurns=0;
        while(!cpu.Ready() && copyTurns++<1024u) {
            if(!cpu.Advance(256u*1024u,diagnostic)) { ok=false;break; }
            ok &= cpu.LastCopiedBytes()<=256u*1024u;
        }
        auto copied=cpu.Take();
        const auto same=[](const auto& a,const auto& b) {
            return a.size()==b.size() && (a.empty() || std::memcmp(a.data(),b.data(),a.size()*sizeof(a.front()))==0);
        };
        ok &= Require(copied && copied->PayloadBytes()==sourceBytes &&
            same(copied->Vertices(),scene.staticMeshSlot_.Vertices()) &&
            same(copied->Vertices(RtGeometryRole::PlayerWorldBody),scene.staticMeshSlot_.Vertices(RtGeometryRole::PlayerWorldBody)) &&
            same(copied->Vertices(RtGeometryRole::PlayerViewmodel),scene.staticMeshSlot_.Vertices(RtGeometryRole::PlayerViewmodel)) &&
            same(copied->Indices(),scene.staticMeshSlot_.Indices()) &&
            same(copied->Materials(),scene.staticMeshSlot_.Materials()) &&
            same(copied->PrimitiveMetadata(),primitives) &&
            same(copied->PrimitiveVertexCounts(),scene.staticMeshSlot_.PrimitiveVertexCounts()) &&
            same(copied->GeometryTransforms(),scene.staticMeshSlot_.GeometryTransforms()) &&
            same(copied->InstanceMetadata(),instances), "native bounded copy preserves every role and metadata byte");
        // Admission against actual native bytes, not a visibility proof. Keep
        // the production scene full; exercise source-local triangle identity
        // and mixed provenance in a private CPU candidate only.
        const auto& world=instances[PresentableTinyRtScene::kCollapseInstanceIndex];
        std::vector<std::uint32_t> omitted;
        for(const auto wanted:{horde::scene::assets::StaticTriangleRegion::TombDressing,
                              horde::scene::assets::StaticTriangleRegion::ExteriorDressing}) {
            bool found=false;
            for(std::uint32_t row=world.primitiveBase;row<world.primitiveBase+world.primitiveCount && !found;++row) {
                const auto& p=primitives[row];
                if(p.indexCount<=3u)continue;
                for(std::uint32_t triangle=p.indexOffset/3u;triangle<(p.indexOffset+p.indexCount)/3u;++triangle)
                    if(scene.staticMeshSlot_.TriangleRegions()[triangle]==wanted) {
                        omitted.push_back(triangle);found=true;break;
                    }
            }
            ok &= Require(found,"actual cached world owns both omittable dressing provenances");
        }
        std::sort(omitted.begin(),omitted.end());
        std::cout<<"Native sparse fixture ("<<(compiledHigh ? "High" : "Mobile")<<") IDs: "
            <<(omitted.empty() ? 0u : omitted.front())<<' '<<(omitted.size()<2u ? 0u : omitted.back())<<'\n';
        ok &= Require(scene.ForestSurroundingsActive() &&
            !scene.CreateStaticGeometryTriangleOmissions(scene.StaticGeometryGeneration(),omitted,diagnostic),
            "normal resident woodland rejects legacy omissions even for structurally valid triangle IDs");
        // This tests the bounded CPU copy algorithm only. It is not a scene
        // visibility certificate and cannot bypass the production rejection above.
        auto plan=RtStaticTriangleOmissions::Create(scene.fullStaticGeometrySource_,
            PresentableTinyRtScene::kCollapseInstanceIndex,omitted,diagnostic);
        ok &= Require(!scene.CreateStaticGeometryTriangleOmissions(0u,omitted,diagnostic) &&
            !scene.CreateStaticGeometryTriangleOmissions(scene.StaticGeometryGeneration()+1u,omitted,diagnostic),
            "scene-owned sparse admission rejects absent/stale generation before touching the source");
        ok &= Require(plan && cpu.Begin(scene.fullStaticGeometrySource_,diagnostic,
            PresentableTinyRtScene::kCollapseInstanceIndex,horde::scene::assets::kAllStaticTriangleRegions,plan),
            "actual source sparse selection starts without repacking any asset");
        copyTurns=0;
        while(!cpu.Ready() && copyTurns++<1024u) {
            if(!cpu.Advance(256u*1024u,diagnostic)){ok=false;break;}
            ok &= cpu.LastCopiedBytes()<=256u*1024u && cpu.LastScannedBytes()<=256u*1024u;
        }
        copied=cpu.Take();
        ok &= Require(copied && omitted.size()==2 &&
            copied->Indices().size()+6u==scene.staticMeshSlot_.Indices().size() &&
            copied->TriangleRegions().size()+2u==scene.staticMeshSlot_.TriangleRegions().size() &&
            same(copied->Vertices(),scene.staticMeshSlot_.Vertices()) &&
            same(copied->Materials(),scene.staticMeshSlot_.Materials()) &&
            same(copied->InstanceMetadata(),instances) &&
            same(copied->GeometryTransforms(),scene.staticMeshSlot_.GeometryTransforms()),
            "actual sparse candidate removes exactly two triangles and preserves every shared identity");
        if(copied && copied->TriangleRegions().size()+omitted.size()==scene.staticMeshSlot_.TriangleRegions().size() &&
            copied->Indices().size()==copied->TriangleRegions().size()*3u) {
            std::size_t out=0u,skip=0u;
            for(std::size_t triangle=0u;triangle<scene.staticMeshSlot_.TriangleRegions().size();++triangle) {
                if(skip<omitted.size() && triangle==omitted[skip]){++skip;continue;}
                ok &= copied->TriangleRegions()[out]==scene.staticMeshSlot_.TriangleRegions()[triangle] &&
                    std::memcmp(copied->Indices().data()+out*3u,scene.staticMeshSlot_.Indices().data()+triangle*3u,
                        3u*sizeof(std::uint32_t))==0;
                ++out;
            }
            ok &= out==copied->TriangleRegions().size() && skip==omitted.size();
        }
        plan.reset();
        std::weak_ptr<const RtStaticMeshSlot> sourceLease=scene.fullStaticGeometrySource_;
        ok &= Require(cpu.Begin(scene.fullStaticGeometrySource_,diagnostic) && cpu.Advance(256u,diagnostic), "native lifetime copy begins");
        PresentableTinyRtScene moved(std::move(scene));
        ok &= Require(moved.ChapterTerrainSurface()==terrain && !scene.ChapterTerrainSurface() &&
            moved.CachedStaticGeometryPayloadBytes()==sourceBytes && scene.CachedStaticGeometryPayloadBytes()==0u, "move transfers pinned source");
        PresentableTinyRtScene assigned;
        assigned=std::move(moved);
        ok &= Require(assigned.ChapterTerrainSurface()==terrain && !moved.ChapterTerrainSurface() &&
            assigned.CachedStaticGeometryPayloadBytes()==sourceBytes && moved.CachedStaticGeometryPayloadBytes()==0u, "assignment transfers pinned source");
        assigned.Destroy();
        ok &= Require(!assigned.ChapterTerrainSurface() && assigned.CachedStaticGeometryPayloadBytes()==0u && !sourceLease.expired(), "destroy retains exactly the copy source lease");
        cpu.Cancel(); ok &= Require(sourceLease.expired(), "cancel releases final source lease");
        all &= ok;
        }
        return all;
    }

    static bool CheckMistControlsAndLifetime()
    {
        bool ok = true;
        for (const auto shadow : {std::optional<horde::graphics::ShadowQuality>{},
                                  std::optional{horde::graphics::ShadowQuality::Current},
                                  std::optional{horde::graphics::ShadowQuality::Higher}})
        for (const auto workload : {RtWorkloadPreset::Lean, RtWorkloadPreset::Authored, RtWorkloadPreset::Max})
        for (const bool high : {false, true})
        {
            const auto defaultOn = ResolveRtQualityControls(shadow, workload, high);
            const auto explicitOn = ResolveRtQualityControls(shadow, workload, high, true);
            const auto off = ResolveRtQualityControls(shadow, workload, high, false);
            ok &= defaultOn && explicitOn && off && defaultOn->controls == explicitOn->controls &&
                  defaultOn->controls[3] == 0u && off->controls[3] == 1u;
            for (std::size_t index = 0u; index < 3u; ++index)
                ok &= defaultOn->controls[index] == off->controls[index];
            ok &= ResolveUploadedMistEnabled(*defaultOn) == true && ResolveUploadedMistEnabled(*off) == false;
            auto unknown = *off; unknown.controls[3] = 6u;
            ok &= !ResolveUploadedMistEnabled(unknown).has_value();
        }
        PresentableTinyRtScene scene;
        ok &= scene.MistEnabled() && !scene.UploadedMistEnabled().has_value();
        ok &= scene.DustQuality() == horde::graphics::DustQuality::Off && !scene.UploadedDustQuality();
        scene.SetDustQuality(horde::graphics::DustQuality::Standard);
        scene.SetMistEnabled(false);
        ok &= !scene.MistEnabled() && !scene.UploadedMistEnabled().has_value();
        scene.uploadedQualityControls_ = *ResolveRtQualityControls(
            horde::graphics::ShadowQuality::Current, RtWorkloadPreset::Authored, false, false, horde::graphics::DustQuality::Low);
        scene.uploadedQualityControlsValid_ = true;
        scene.SetMistEnabled(true);
        ok &= scene.MistEnabled() && scene.UploadedMistEnabled() == false;
        ok &= scene.UploadedDustQuality() == horde::graphics::DustQuality::Low;
        PresentableTinyRtScene moved(std::move(scene));
        ok &= moved.MistEnabled() && moved.UploadedMistEnabled() == false &&
              scene.MistEnabled() && !scene.UploadedMistEnabled().has_value();
        ok &= moved.DustQuality() == horde::graphics::DustQuality::Standard &&
            moved.UploadedDustQuality() == horde::graphics::DustQuality::Low && scene.DustQuality() == horde::graphics::DustQuality::Off;
        moved.SetMistEnabled(false);
        PresentableTinyRtScene assigned;
        assigned = std::move(moved);
        ok &= !assigned.MistEnabled() && assigned.UploadedMistEnabled() == false &&
              moved.MistEnabled() && !moved.UploadedMistEnabled().has_value();
        assigned.Destroy();
        ok &= assigned.DustQuality() == horde::graphics::DustQuality::Off && !assigned.UploadedDustQuality();
        ok &= assigned.MistEnabled() && !assigned.UploadedMistEnabled().has_value();
        return ok;
    }

    static bool CheckKeeperTorchBodyAliases()
    {
        PresentableTinyRtScene scene;
        scene.worldTorchBodyBlas_.address = 0xB0D1u;
        scene.torchBlas_.address = 0xF1A0u; // Distinct owner contains the held emissive core.
        std::array<VkAccelerationStructureInstanceKHR, PresentableTinyRtScene::kTlasInstanceCount> instances{};
        instances[0].mask = 0x01u;
        instances[0].flags = VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR;
        instances[0].accelerationStructureReference = 0x1234u;
        instances[PresentableTinyRtScene::kPlayerSwordScabbardInstanceIndex].instanceCustomIndex =
            PresentableTinyRtScene::kPlayerSwordScabbardMetadataIndex;
        instances[PresentableTinyRtScene::kPlayerSwordScabbardInstanceIndex].mask = 0u;
        instances[PresentableTinyRtScene::kPlayerSwordScabbardInstanceIndex].flags =
            VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR;
        instances[PresentableTinyRtScene::kPlayerSwordScabbardInstanceIndex].accelerationStructureReference = 0x5CA8u;
        instances[PresentableTinyRtScene::kPlayerSwordScabbardInstanceIndex].transform.matrix[0][3] = 1.25f;
        const auto original = instances;
        scene.ApplyKeeperTorchBodyInstances(instances);
        bool ok = true;
        for (std::size_t index = 0u; index < PresentableTinyRtScene::kKeeperTorchInstanceCount; ++index)
        {
            const auto& instance = instances[PresentableTinyRtScene::kKeeperTorchFirstTlasInstance + index];
            const auto& anchor = horde::gameplay::effects::kKeeperTorchAnchors[index];
            ok &= instance.instanceCustomIndex == 1u && instance.instanceCustomIndex < kRtInstanceMetadataCapacity &&
                  instance.mask == 0x01u && instance.accelerationStructureReference == 0xB0D1u &&
                  instance.accelerationStructureReference != scene.torchBlas_.address &&
                  instance.transform.matrix[0][3] == anchor.position[0] &&
                  instance.transform.matrix[1][3] == anchor.position[1] &&
                  instance.transform.matrix[2][3] == anchor.position[2] &&
                  instance.transform.matrix[0][0] == 1.0f && instance.transform.matrix[1][1] == 1.0f &&
                  instance.transform.matrix[2][2] == 1.0f;
        }
        // Keeper physical slots23/24 keep aliasing old torch metadata1. The
        // independent player Rag torch owns metadata22 at held TLAS slot1,
        // while the scabbard at slot25 keeps its own metadata23/BLAS. Compare
        // every non-Keeper TLAS slot; the metadata capacity includes slot23
        // and therefore is not a valid prefix length for this ownership check.
        for (std::size_t index = 0u; index < instances.size(); ++index)
        {
            if (index == PresentableTinyRtScene::kKeeperTorchFirstTlasInstance ||
                index == PresentableTinyRtScene::kKeeperTorchFirstTlasInstance + 1u)
            {
                continue;
            }
            ok &= std::memcmp(&instances[index], &original[index], sizeof(instances[index])) == 0;
        }
        instances[0].mask = 0u;
        scene.ApplyKeeperTorchBodyInstances(instances);
        ok &= instances[23].mask == 0u && instances[24].mask == 0u &&
              std::memcmp(&instances[PresentableTinyRtScene::kPlayerSwordScabbardInstanceIndex],
                          &original[PresentableTinyRtScene::kPlayerSwordScabbardInstanceIndex],
                          sizeof(instances[0])) == 0;
        scene.worldTorchBodyBlas_ = {};
        scene.torchBlas_ = {};
        return ok;
    }

    static void MarkFireUpload(PresentableTinyRtScene& scene)
    {
        scene.uploadedFireEmitters_ = {};
        scene.uploadedFireEmitters_.activeCount = 2u;
        for (std::size_t index = 0u; index < 2u; ++index)
        {
            const auto id = static_cast<std::uint32_t>(3u + index);
            scene.uploadedFireEmitters_.selectedStableIds[index] = id;
            scene.uploadedFireEmitters_.emitters[index].identity[0] = id;
            scene.uploadedFireEmitters_.emitters[index].lightPositionStrength = {{-35.5f,0.99f,-16.325f,0.8f}};
            scene.uploadedFireEmitters_.emitters[index].colourIntensity = {{1.0f,0.5f,0.1f,0.8f}};
        }
        scene.uploadedFireEmittersValid_ = true;
    }
    static bool CheckPersistentReadback()
    {
        PresentableTinyRtScene scene; // No Vulkan device: a remap would be invalid.
        std::array<std::uint8_t, 8u> uploaded{11, 23, 37, 41, 53, 67, 79, 83};
        RtGpuBuffer buffer;
        buffer.memory = FakeHandle<VkDeviceMemory>(0xCAFEu);
        buffer.size = uploaded.size();
        buffer.mappedWriteData = uploaded.data();
        buffer.memoryPropertyFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                     VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        std::array<std::uint8_t, 4u> output{};
        std::string diagnostic = "stale";
        bool ok = Require(scene.ReadBuffer(buffer, 2u, output.data(), output.size(),
                                           "fixture", diagnostic) &&
                          output == std::array<std::uint8_t, 4u>{37, 41, 53, 67} &&
                          diagnostic.empty(), "persistent read uses exact offset bytes");
        uploaded[7] = 97;
        ok &= Require(scene.ReadBuffer(buffer, 4u, output.data(), output.size(),
                                       "fixture", diagnostic) && output[3] == 97 &&
                      buffer.mappedWriteData == uploaded.data(),
                      "repeat read observes current bytes and preserves mapping ownership");
        const auto reject = [&](VkDeviceSize offset, VkDeviceSize count, void* destination)
        {
            output.fill(0xABu);
            return !scene.ReadBuffer(buffer, offset, destination, count, "fixture", diagnostic) &&
                   !diagnostic.empty() &&
                   std::all_of(output.begin(), output.end(), [](auto v) { return v == 0xABu; });
        };
        ok &= Require(reject(5u, 4u, output.data()) &&
                      reject(~VkDeviceSize{0u}, 1u, output.data()) &&
                      reject(0u, 0u, output.data()) && reject(0u, 1u, nullptr),
                      "invalid reads fail without touching destination or Vulkan");
        buffer.memoryPropertyFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT;
        ok &= Require(reject(0u, 1u, output.data()), "noncoherent mapping fails closed");
        buffer.memoryPropertyFlags = VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        ok &= Require(reject(0u, 1u, output.data()), "nonvisible mapping fails closed");
        buffer.memory = VK_NULL_HANDLE;
        ok &= Require(reject(0u, 1u, output.data()), "missing owner memory fails closed");
        return ok;
    }

    static bool CheckGlassVisibility(PresentableTinyRtScene& scene, bool enabled)
    {
        scene.glassEnabled_ = enabled;
        scene.dielectricFixtureBlas_.address = 0xD1E1u;
        std::array<VkAccelerationStructureInstanceKHR, 4u> instances{};
        instances[0].instanceCustomIndex = 9u;
        instances[0].accelerationStructureReference = scene.dielectricFixtureBlas_.address;
        instances[0].mask = 0xFFu;
        // The procedural arm can have the same custom index. Its own BLAS,
        // lantern mixed body, and ordinary opaque world must remain admitted.
        instances[1].instanceCustomIndex = 9u;
        instances[1].accelerationStructureReference = 0xA2A2u;
        instances[1].mask = 0x04u;
        instances[2].instanceCustomIndex = 8u;
        instances[2].accelerationStructureReference = 0x1A17u;
        instances[2].mask = 0x01u;
        instances[3].instanceCustomIndex = 0u;
        instances[3].accelerationStructureReference = 0xB1A5u;
        instances[3].mask = 0xFFu;
        const auto before = instances;
        for (const auto profile : {RtSceneProfile::Showcase, RtSceneProfile::GraphicsPreview})
        {
            scene.sceneProfile_ = profile;
            instances = before;
            scene.ApplyGlassFixtureVisibility(instances);
            for (unsigned rayBit = 0u; rayBit < 8u; ++rayBit)
                if (((instances[0].mask & (1u << rayBit)) != 0u) != enabled) return false;
            if (instances[0].accelerationStructureReference != before[0].accelerationStructureReference ||
                instances[0].instanceCustomIndex != 9u) return false;
            for (std::size_t index = 1u; index < instances.size(); ++index)
                if (instances[index].mask != before[index].mask ||
                    instances[index].accelerationStructureReference != before[index].accelerationStructureReference)
                    return false;
            // A later frame/RT Lab can request all-ray visibility again; Off
            // must enforce zero anew, retaining the immutable resource owner.
            instances[0].mask = 0xFFu;
            scene.ApplyGlassFixtureVisibility(instances);
            if (instances[0].mask != (enabled ? 0xFFu : 0u)) return false;
        }
        scene.dielectricFixtureBlas_.address = 0u;
        return true;
    }

    static void AdmitPreviewInventoryFixture(PresentableTinyRtScene& scene)
    {
        // Synthetic admitted owner: public topology getters intentionally
        // require readiness. No device is bound, so this fixture never invokes
        // Vulkan; allocation inventory remains independently observable.
        scene.ready_ = true;
        scene.uploadedQualityControls_ = {{2u, 4u, 2u, 0u}};
        scene.uploadedFireQuality_ = FireEmitterQuality::Low;
        scene.uploadedQualityControlsValid_ = true;
        MarkFireUpload(scene);
        scene.sceneProfile_ = RtSceneProfile::GraphicsPreview;
        scene.tlasInstanceCount_ = 7u;
        scene.tlas_.handle = FakeHandle<VkAccelerationStructureKHR>(0x987u);
        scene.environmentTexture_.memory = FakeHandle<VkDeviceMemory>(0x988u);
        scene.environmentTexture_.allocationSize = 768u;
        scene.environmentTexture_.memoryPropertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        scene.environmentTexture_.mipLevels = 10u;
    }

    static void MarkTlasDefinitions(PresentableTinyRtScene& scene)
    {
        scene.tlasInstanceDefinitionsValid_ = true;
        scene.tlasBuiltInstances_[20].accelerationStructureReference = 42u;
    }

    static void MarkPendingTlasDefinitions(PresentableTinyRtScene& scene)
    {
        scene.tlasPendingInstances_ = scene.tlasBuiltInstances_;
        scene.tlasPendingInstances_[20].accelerationStructureReference = 99u;
        scene.tlasPendingDefinitionsValid_ = true;
    }

    static bool HasTlasDefinitions(const PresentableTinyRtScene& scene,
                                   const std::uint64_t reference = 42u)
    {
        return scene.tlasInstanceDefinitionsValid_ &&
               scene.tlasBuiltInstances_[20].accelerationStructureReference == reference;
    }

    static RtGpuBuffer MakeBuffer(std::uintptr_t& next)
    {
        RtGpuBuffer buffer{};
        buffer.buffer = FakeHandle<VkBuffer>(next++);
        buffer.memory = FakeHandle<VkDeviceMemory>(next++);
        buffer.address = next++;
        buffer.size = 32u;
        buffer.allocationSize = 64u;
        buffer.memoryPropertyFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                     VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        return buffer;
    }

    static void Populate(PresentableTinyRtScene& scene)
    {
        std::uintptr_t next = 0x100u;
        const auto populateBuffer = [&next](RtGpuBuffer& buffer) {
            buffer = MakeBuffer(next);
        };
        const auto populateBlas = [&next](RtAccelerationStructure& accelerationStructure) {
            accelerationStructure.backing = MakeBuffer(next);
            accelerationStructure.handle = FakeHandle<VkAccelerationStructureKHR>(next++);
            accelerationStructure.address = next++;
        };

        for (RtGpuBuffer* buffer : std::array{
                 &scene.vertexBuffer_, &scene.indexBuffer_, &scene.transformBuffer_,
                 &scene.instanceBuffer_, &scene.heldLightBuffer_, &scene.fireEmitterBuffer_, &scene.qualityControlsBuffer_,
                 &scene.waterContactRippleBuffer_,
                 &scene.worldSurfaceBuffer_, &scene.staticVertexBuffer_,
                 &scene.worldPlayerVertexBuffer_, &scene.viewmodelVertexBuffer_,
                 &scene.staticIndexBuffer_, &scene.staticGeometryTransformBuffer_,
                 &scene.instanceMetadataBuffer_, &scene.primitiveMetadataBuffer_,
                 &scene.materialMetadataBuffer_})
        {
            populateBuffer(*buffer);
        }
        for (RtAccelerationStructure* accelerationStructure :
             std::array{
                 &scene.blas_, &scene.waterfallBlas_, &scene.finaleRoofBlas_,
                 &scene.torchBlas_, &scene.worldTorchBodyBlas_, &scene.swordBlas_,
                 &scene.playerSwordScabbardBlas_, &scene.gothicChestBaseBlas_,
                 &scene.gothicChestLidBlas_, &scene.rewardLanternRingBlas_,
                 &scene.rewardLanternBodyBlas_, &scene.dielectricFixtureBlas_,
                 &scene.playerBodyBlas_, &scene.playerLimbBlas_,
                 &scene.skinnedPlayerBlas_, &scene.viewmodelBlas_, &scene.collapseBlas_,
                 &scene.waterDropletBlas_, &scene.attackWarningRingBlas_, &scene.healingFlaskBlas_})
        {
            populateBlas(*accelerationStructure);
        }
        populateBuffer(scene.skinnedPlayerBlasUpdateScratch_);
        populateBuffer(scene.viewmodelBlasUpdateScratch_);
        populateBuffer(scene.waterDropletBlasUpdateScratch_);
        scene.waterDropletAsset_ = MakeWaterDropletStaticAsset();
        scene.attackWarningRingAsset_.vertices.resize(32u);
        scene.attackWarningRingAsset_.indices.resize(96u);
        scene.healingFlaskAsset_.vertices.resize(242u);
        scene.healingFlaskAsset_.indices.resize(1152u);
        scene.waterDropletGeometryVisible_ = true;
        scene.ready_ = true;
        scene.uploadedQualityControls_ = {{2u, 4u, 2u, 0u}};
        scene.uploadedFireQuality_ = FireEmitterQuality::Low;
        scene.uploadedQualityControlsValid_ = true;
        populateBlas(scene.tlas_);
        MarkFireUpload(scene);
        populateBuffer(scene.tlasUpdateScratch_);

        for (std::size_t bucket = 0u;
             bucket < CharacterRenderSlot::kMaximumSkeletonPoseBuckets; ++bucket)
        {
            auto& gpu = scene.characterSlot_.SkeletonGpu(bucket);
            populateBuffer(gpu.vertices);
            populateBlas(gpu.accelerationStructure);
            populateBuffer(gpu.updateScratch);
        }
        auto& lich = scene.characterSlot_.LichGpu();
        populateBuffer(lich.vertices);
        populateBlas(lich.accelerationStructure);
        populateBuffer(lich.updateScratch);

        for (const RtMaterialStrategy strategy : {
                 RtMaterialStrategy::OpaqueFast,
                 RtMaterialStrategy::GenericDielectric})
        {
            auto& resources = scene.pipelineBundle_.Strategy(strategy);
            resources.pipeline = FakeHandle<VkPipeline>(next++);
            populateBuffer(resources.shaderBindingTable);
        }
        populateBuffer(scene.pipelineBundle_.diagnosticBuffer);
        scene.pipelineBundle_.descriptorSet = FakeHandle<VkDescriptorSet>(next++);

        scene.storageImage_ = FakeHandle<VkImage>(next++);
        scene.storageImageMemory_ = FakeHandle<VkDeviceMemory>(next++);
        scene.storageImageView_ = FakeHandle<VkImageView>(next++);
        scene.storageImageAllocationSize_ = 128u;
        scene.storageImageMemoryPropertyFlags_ =
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        for (PresentableTinyRtScene::TextureArray* texture :
             std::array<PresentableTinyRtScene::TextureArray*, 9u>{
                 &scene.materialDiffuse_, &scene.materialNormal_, &scene.materialArm_,
                 &scene.lichBaseColor_, &scene.lichEmissive_, &scene.staticBaseColor_,
                 &scene.staticNormal_, &scene.staticOrm_, &scene.staticEmissive_})
        {
            texture->image = FakeHandle<VkImage>(next++);
            texture->memory = FakeHandle<VkDeviceMemory>(next++);
            texture->view = FakeHandle<VkImageView>(next++);
            texture->allocationSize = 128u;
            texture->memoryPropertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        }
    }

    static void RemoveDiagnosticBuffer(PresentableTinyRtScene& scene)
    {
        scene.pipelineBundle_.diagnosticBuffer = {};
    }

    static bool CheckIntegratedTombIntake()
    {
        PresentableTinyRtScene baseline;
        PresentableTinyRtScene tomb;
        tomb.developmentRescueJourney_ = true;
        const auto root = (std::filesystem::path(HORDE_RT_SOURCE_DIR) / "assets").string();
        std::string diagnostic;
        const auto start = std::chrono::steady_clock::now();
        const bool baselineLoaded = baseline.LoadStaticHeldItemAssets("", root, diagnostic);
        const auto middle = std::chrono::steady_clock::now();
        const bool tombLoaded = baselineLoaded && tomb.LoadStaticHeldItemAssets("", root, diagnostic);
        const auto end = std::chrono::steady_clock::now();
        if (!baselineLoaded || !tombLoaded)
        { std::cerr << "Integrated tomb intake: " << diagnostic << '\n'; return false; }
        const auto baselineCounts=baseline.staticMeshSlot_.TextureArrayCounts();
        const auto baselineSelection=SelectRtStaticTextureLayers(RtSceneProfile::Showcase,true,false);
        if (baselineCounts.baseColor!=baselineSelection.baseColor.size() ||
            baselineCounts.normal!=baselineSelection.normalOrm.size() ||
            baselineCounts.orm!=baselineSelection.normalOrm.size())
        {
            std::cerr<<"Ordinary live-scene atlas selection disagrees with native material ownership: "
                     <<baselineCounts.baseColor<<","<<baselineCounts.normal<<","<<baselineCounts.orm<<'\n';
            return false;
        }
        const auto oldIndices = baseline.collapseStaticAsset_.indices.size();
        // The chapter selects its separately admitted lower, enclosed return.
        // Dressing is appended after it; the legacy scene retains the tall source.
        constexpr std::size_t chapterEntryIndices = 8254u * 3u;
        float chapterEntryTop = -100.0f;
        for (std::size_t i = 0; i < 2u && i < tomb.collapseStaticAsset_.primitives.size(); ++i)
        {
            const auto& primitive = tomb.collapseStaticAsset_.primitives[i];
            for (std::uint32_t j = 0; j < primitive.indexCount; ++j)
            {
                const auto& p=tomb.collapseStaticAsset_.vertices.at(primitive.vertexOffset +
                    tomb.collapseStaticAsset_.indices.at(primitive.indexOffset+j)).position;
                // The distant town now shares the masonry family. Measure the
                // unchanged entry envelope, rather than a material's global height.
                if(p[0]>=-2.1f && p[0]<=7.5f && p[2]>=2.9f && p[2]<=12.1f)
                    chapterEntryTop=std::max(chapterEntryTop,p[1]);
            }
        }
        // Original selected dressing plus two T03 candle stubs (664 each),
        // one offering bowl (960), the closed 12-triangle lintel lip, and
        // 64 original pine/alder instances grouped into four primitives, and
        // 656 stone-finish triangles sharing the admitted masonry primitive.
        // Six markers, two scaled T03 covers and four cold offerings add exactly
        // 6,184 native triangles; shared material-family consolidation adds no rows.
        // The original open/small fern pair contributes 18 terrain placements:
        // nine of each, 9*1200 + 9*768 = 17,712 exact native triangles.
        // Six fixed floor chips add 72 triangles in the existing masonry family.
        // Ten prepared log/root/stump/snag placements add 11,904 triangles
        // in the existing bark primitive, without expanding either row capacity.
        // Eight original F03 kerbs and one marked waystone add 144 triangles
        // in the existing consolidated masonry owner, without a new row.
        constexpr auto townTriangles=horde::scene::kBellwetherSolidTriangles-
            horde::gameplay::bellwether::kBellwetherTownPropContactProxyTriangles+
            horde::gameplay::bellwether::kBellwetherTownPropVisualOnlyTriangles+
            horde::scene::kBellwetherGroundTriangles;
        // The separate crop GLB is appended to the shared world owner after the town shell.
        constexpr auto cropTriangles=horde::scene::kBellwetherFoliageTriangles;
        constexpr std::size_t addedIndices = 46140u + (2u*664u + 960u + 12u + 323264u + 39266u + 656u + 6184u + 17712u + townTriangles + cropTriangles + 6168u + 11904u + 72u + 144u)*3u;
        // The full woodland retains the same trees/ferns/rocks and opens two
        // rail spans, keeping the end post of the adjoining retained span.
        constexpr std::size_t woodlandIndices=(190784u+70560u+58486u+1104u+
            horde::scene::bellwether_woodland::kTreeTriangles+horde::scene::bellwether_woodland::kUnderstoryTriangles)*3u;
        const auto& woodland=tomb.forestSurroundingsPrototype_;
        const auto& support=tomb.chapterTerrainSurface_;
        const auto supportTriangles=support ? support->TriangleCount()+
            support->NonWalkableTriangleCount()+support->StepTriangleCount() : 0u;
        constexpr auto churchyardTriangles=horde::gameplay::bellwether::kBellwetherGraveyardSolidTriangles+
            horde::gameplay::bellwether::kBellwetherGraveyardGroundTriangles;
        constexpr auto smithTriangles=horde::gameplay::bellwether::kBellwetherSmithSolidTriangles+
            horde::gameplay::bellwether::kBellwetherSmithGroundTriangles;
        constexpr auto woodlandTreeContactTriangles=horde::tests::kForestSurroundingsTreeContactTriangles+
            horde::scene::bellwether_woodland::kTreeContactTriangles;
        constexpr std::size_t baseSupportExcludingWoodlandTrees=132656u;
        constexpr auto expectedSupportTriangles=baseSupportExcludingWoodlandTrees+woodlandTreeContactTriangles+
            churchyardTriangles+smithTriangles+
            horde::gameplay::bellwether::kBellwetherGrateSolidTriangles+
            horde::gameplay::bellwether::kMillTallySolidTriangles+
            horde::gameplay::bellwether::kBellwetherStockSolidTriangles+
            horde::gameplay::bellwether::kMillBenchLampSolidTriangles+
            horde::gameplay::bellwether::kBellwetherPathGroundTriangles+
            horde::gameplay::bellwether::kSquareFrontageSolidTriangles+
            horde::gameplay::bellwether::kWestTradeSolidTriangles+
            horde::gameplay::bellwether::kTavernRailSolidTriangles+
            horde::gameplay::bellwether::kGardenHouseSolidTriangles+
            horde::gameplay::bellwether::kGardenHousePathTriangles+
            horde::gameplay::bellwether::kWellApronSolidTriangles+
            horde::gameplay::bellwether::kWellApronGroundTriangles+
            horde::gameplay::bellwether::kTavernServiceSolidTriangles+
            horde::gameplay::bellwether::kBellwetherHearthDressingContactTriangles+
            horde::gameplay::bellwether::kSquareWaymarkerSolidTriangles+
            horde::gameplay::bellwether::kVillageRoofAddedSolidTriangles+
            horde::gameplay::bellwether::kHouseBSolidTriangles+
            horde::gameplay::bellwether::kHouseBGroundTriangles+
            horde::gameplay::bellwether::kChurchRecordStationTriangles+
            horde::gameplay::bellwether::kHouseBLedgerSolidTriangles+
            horde::gameplay::bellwether::kWorkingSquareSolidTriangles+
            horde::gameplay::bellwether::kWorkingSquareGroundTriangles+
            horde::gameplay::bellwether::kFootwayJunctionSolidTriangles+
            horde::gameplay::bellwether::kFootwayJunctionGroundTriangles+
            horde::gameplay::bellwether::kFootwayLampSolidTriangles+
            horde::gameplay::bellwether::kRouteJoinsGroundAdded-
            horde::gameplay::bellwether::kRouteJoinsSolidRemoved+
            horde::gameplay::bellwether::kHouseFrontageSolidTriangles+
            horde::gameplay::bellwether::kMarketStallsSolidTriangles+
            horde::gameplay::bellwether::kTavernFrontageSolidTriangles+
            horde::gameplay::bellwether::kVillageLifeSolidTriangles+
            horde::gameplay::bellwether::kChurchApronGroundTriangles+
            horde::gameplay::bellwether::kStoreRoomExtraGround+
            horde::gameplay::bellwether::kStoreRoomExtraSolid-horde::gameplay::bellwether::kStoreRoomStockTriangles+
            horde::gameplay::bellwether::kGardenInteriorFloor+horde::gameplay::bellwether::kGardenInteriorAddedNetContacts-
            horde::gameplay::bellwether::kGardenInteriorRemovedNetContacts+
            horde::scene::kCivicFloors+horde::scene::kCivicWallAdditions-horde::scene::kCivicWallRemovals;
        const bool supportFits=support && supportTriangles==expectedSupportTriangles &&
            support->NonWalkableTriangleCount()+horde::scene::kFlaskRestBasinsContactTriangles<=
                support->NonWalkableCapacity(support->TriangleCount()+support->StepTriangleCount());
        std::cout << "Combined forest and town native support: " << supportTriangles
                  << " triangles; expected=" << expectedSupportTriangles
                  << "; retained CPU bytes=" << (support ? support->RetainedBytes() : 0u) << '\n';
        if(support)std::cout << "Static obstacle faces=" << support->NonWalkableTriangleCount()
            << " capacity=" << support->NonWalkableCapacity(support->TriangleCount()+support->StepTriangleCount())
            << " ground=" << support->TriangleCount() << " step=" << support->StepTriangleCount() << '\n';
        bool ok = supportFits && woodland && woodland->report.extraTrees==416u &&
                  woodland->report.treeContactTriangles==woodlandTreeContactTriangles &&
                  woodland->report.bellwetherBackdropTrees==horde::scene::bellwether_woodland::kBellwetherCopses.size() &&
                  woodland->report.bellwetherUnderstoryClumps==horde::scene::bellwether_woodland::kSouthUnderstory.size() &&
                  woodland->report.addedIndices==woodlandIndices &&
                  woodland->report.boundarySectionsContained && !woodland->report.boundaryContained &&
                  woodland->report.bellwetherRoadRuns==2u &&
                  oldIndices == 8422u * 3u &&
                  baseline.collapseStaticAsset_.bounds.maximum[1] > 12.0f &&
                  std::abs(chapterEntryTop - 6.0f) < 0.001f &&
                  tomb.collapseStaticAsset_.indices.size() == chapterEntryIndices + addedIndices + woodlandIndices &&
                  tomb.staticMeshSlot_.PrimitiveMetadata().size() == 53u &&
                  tomb.staticMeshSlot_.Materials().size() == 45u &&
                  tomb.staticMeshSlot_.PrimitiveMetadata().size() <= kRtPrimitiveMetadataCapacity &&
                  tomb.staticMeshSlot_.Materials().size() + MakeRtWorldMaterialPalette(true).count <= kRtMaterialCapacity;
        if (!ok)
            std::cerr << "Integrated intake invariants: baseline indices=" << oldIndices
                      << " expected=" << 8422u*3u
                      << "; baseline top=" << baseline.collapseStaticAsset_.bounds.maximum[1]
                      << "; entry top=" << chapterEntryTop << " expected=6"
                      << "; chapter indices=" << tomb.collapseStaticAsset_.indices.size()
                      << " expected=" << chapterEntryIndices+addedIndices+woodlandIndices << '\n';
        std::cout << "Integrated native tomb static roster: "
                  << tomb.staticMeshSlot_.PrimitiveMetadata().size() << " primitives, "
                  << tomb.staticMeshSlot_.Materials().size() << " materials\n";
        std::cout << "Matched CPU intake only (baseline first; cache/order bias possible): "
                  << std::chrono::duration<double, std::milli>(middle-start).count()
                  << " / " << std::chrono::duration<double, std::milli>(end-middle).count()
                  << " ms; additional static vertices/indices bytes: "
                  << tomb.staticMeshSlot_.Measurements().vertexBytes - baseline.staticMeshSlot_.Measurements().vertexBytes
                  << " / " << tomb.staticMeshSlot_.Measurements().indexBytes - baseline.staticMeshSlot_.Measurements().indexBytes
                  << "; no GPU allocation, AS build or presentation measurement\n";
        return ok;
    }

    static bool CheckJointPresentationOwnerLifetime()
    {
        PresentableTinyRtScene source;
        Populate(source);
        source.jointPropPresentationActive_ = true;
        const auto ringHandle = source.attackWarningRingBlas_.handle;
        const auto flaskHandle = source.healingFlaskBlas_.handle;
        const auto ownsBoth = [&](const PresentableTinyRtScene& scene) {
            return scene.attackWarningRingBlas_.handle == ringHandle &&
                scene.healingFlaskBlas_.handle == flaskHandle && ringHandle != flaskHandle &&
                scene.attackWarningRingBlas_.address != 0u && scene.healingFlaskBlas_.address != 0u &&
                scene.attackWarningRingAsset_.vertices.size() == 32u &&
                scene.healingFlaskAsset_.vertices.size() == 242u && scene.jointPropPresentationActive_;
        };
        const auto cleared = [](const PresentableTinyRtScene& scene) {
            return scene.attackWarningRingBlas_.handle == VK_NULL_HANDLE &&
                scene.healingFlaskBlas_.handle == VK_NULL_HANDLE &&
                scene.attackWarningRingBlas_.address == 0u && scene.healingFlaskBlas_.address == 0u &&
                scene.attackWarningRingAsset_.vertices.empty() && scene.healingFlaskAsset_.vertices.empty() &&
                !scene.jointPropPresentationActive_;
        };
        bool ok = ownsBoth(source);
        PresentableTinyRtScene moved(std::move(source));
        ok &= ownsBoth(moved) && cleared(source);
        PresentableTinyRtScene assigned;
        Populate(assigned);
        assigned = std::move(moved);
        ok &= ownsBoth(assigned) && cleared(moved);
        assigned.Destroy();
        ok &= cleared(assigned);
        // A failed/partial CPU owner still clears both resources on the
        // no-device path. Fake handles are custody tokens, not GPU allocations.
        PresentableTinyRtScene partial;
        partial.attackWarningRingBlas_.handle = ringHandle;
        partial.healingFlaskBlas_.handle = flaskHandle;
        partial.attackWarningRingAsset_.vertices.resize(1u);
        partial.healingFlaskAsset_.vertices.resize(1u);
        partial.jointPropPresentationActive_ = true;
        partial.Destroy();
        return ok && cleared(partial);
    }

    static bool CheckWaterDropletOwnerLifetime()
    {
        PresentableTinyRtScene source;
        std::cerr << "Water lifetime: populate\n";
        Populate(source);
        const bool sourceOwns = source.waterDropletBlas_.handle != VK_NULL_HANDLE &&
            source.waterDropletBlasUpdateScratch_.buffer != VK_NULL_HANDLE &&
            source.waterDropletAsset_.vertices.size() == kWaterDropletVertexCount;
        std::cerr << "Water lifetime: move\n";
        PresentableTinyRtScene destination(std::move(source));
        const bool transferred = destination.waterDropletBlas_.handle != VK_NULL_HANDLE &&
            destination.waterDropletBlasUpdateScratch_.buffer != VK_NULL_HANDLE &&
            destination.waterDropletAsset_.vertices.size() == kWaterDropletVertexCount &&
            source.waterDropletBlas_.handle == VK_NULL_HANDLE &&
            source.waterDropletBlasUpdateScratch_.buffer == VK_NULL_HANDLE &&
            source.waterDropletAsset_.vertices.empty();
        std::cerr << "Water lifetime: destroy\n";
        destination.Destroy();
        return sourceOwns && transferred &&
            destination.waterDropletBlas_.handle == VK_NULL_HANDLE &&
            destination.waterDropletBlasUpdateScratch_.buffer == VK_NULL_HANDLE &&
            destination.waterDropletAsset_.vertices.empty() &&
            !destination.waterDropletGeometryVisible_;
    }

#ifndef NDEBUG
    static StaticRtVertex MakeCaptureVertex(
        const std::array<float, 3u>& position,
        const std::array<float, 3u>& normal,
        const std::array<float, 2u>& uv)
    {
        StaticRtVertex vertex{};
        vertex.position = {position[0], position[1], position[2], 1.0f};
        vertex.normal = {normal[0], normal[1], normal[2], 0.0f};
        vertex.tangent = {1.0f, 0.0f, 0.0f, 1.0f};
        vertex.uv0 = {uv[0], uv[1], 0.0f, 1.0f};
        return vertex;
    }

    static void ConfigureCaptureFixture(PresentableTinyRtScene& scene,
                                        const bool ready,
                                        const bool poseCurrent)
    {
        scene.ready_ = ready;
        scene.viewmodelPoseCurrent_ = poseCurrent;
        scene.viewmodelCaptureTransform_ = {{-1.0f, 0.0f, 0.0f, 2.0f,
                                             0.0f, 1.0f, 0.0f, -0.75f,
                                             0.0f, 0.0f, -1.0f, 3.0f}};
        scene.viewmodelUpload_ = {
            MakeCaptureVertex({1.0f, 2.0f, 3.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f}),
            MakeCaptureVertex({4.0f, 5.0f, 6.0f}, {0.0f, 1.0f, 0.0f}, {0.25f, 0.5f}),
            MakeCaptureVertex({-1.0f, -2.0f, -3.0f}, {1.0f, 0.0f, 0.0f}, {1.0f, 0.0f}),
            MakeCaptureVertex({7.0f, 8.0f, 9.0f}, {0.0f, 0.0f, -1.0f}, {0.125f, 0.875f}),
            MakeCaptureVertex({-4.0f, -5.0f, -6.0f}, {0.0f, -1.0f, 0.0f}, {0.75f, 0.25f}),
            MakeCaptureVertex({10.0f, 11.0f, 12.0f}, {-1.0f, 0.0f, 0.0f}, {0.625f, 0.375f}),
        };
        scene.viewmodelAsset_.vertices = scene.viewmodelUpload_;
        scene.viewmodelAsset_.indices = {0u, 1u, 2u, 2u, 0u, 1u};
        scene.viewmodelAsset_.primitives = {
            {0u, 0u, 3u, 0u, 0u},
            {3u, 3u, 3u, 1u, 0u},
        };
        scene.viewmodelAsset_.materials.clear();
        scene.viewmodelAsset_.materials.push_back({});
        scene.viewmodelAsset_.materials.push_back({});
        scene.viewmodelAsset_.materials[0].name = "ViewmodelSleeves";
        scene.viewmodelAsset_.materials[1].name = "ViewmodelGauntlets";

        scene.playerWorldBodyPoseCurrent_ = poseCurrent;
        scene.playerWorldBodyCaptureTransform_ = {{1.0f, 0.0f, 0.0f, -2.0f,
                                                   0.0f, 1.0f, 0.0f, 0.75f,
                                                   0.0f, 0.0f, 1.0f, -3.0f}};
        scene.skinnedPlayerUpload_ = scene.viewmodelUpload_;
        scene.productionPlayerAsset_.vertices = scene.viewmodelUpload_;
        scene.productionPlayerAsset_.indices = {0u, 1u, 2u, 2u, 0u, 1u};
        scene.productionPlayerAsset_.primitives = {
            {0u, 0u, 3u, 0u, 0u},
            {3u, 3u, 3u, 1u, 0u},
        };
        scene.productionPlayerAsset_.materials.clear();
        scene.productionPlayerAsset_.materials.push_back({});
        scene.productionPlayerAsset_.materials.push_back({});
        scene.productionPlayerAsset_.materials[0].name = "BodyPrimaryVisible";
        scene.productionPlayerAsset_.materials[1].name = "NearFacePrimaryMasked";
    }

    static void SetFirstWorldBodyIndex(PresentableTinyRtScene& scene,
                                       const std::uint32_t index)
    {
        scene.productionPlayerAsset_.indices[0] = index;
    }

    static void SetWorldBodyPrimitives(PresentableTinyRtScene& scene,
                                       const bool present)
    {
        scene.productionPlayerAsset_.primitives = present
            ? std::vector<horde::scene::assets::StaticPrimitiveRecord>{
                  {0u, 0u, 3u, 0u, 0u}, {3u, 3u, 3u, 1u, 0u}}
            : std::vector<horde::scene::assets::StaticPrimitiveRecord>{};
    }

    static void ForceUnsupportedScaledPresentation(
        PresentableTinyRtScene& scene)
    {
        scene.dispatchExtent_ = {1u, 1u};
        scene.scaledBlitSupported_ = false;
    }
#endif
};

struct PresentableTinyRtSceneOutputResizeTestAccess
{
    using Scene = PresentableTinyRtScene;
    using Output = Scene::OutputImageResources;

    enum class CreateProgress : std::uint8_t
    {
        None,
        Image,
        Memory,
        View,
        Complete,
    };

    struct CallbackState
    {
        Scene* scene = nullptr;
        CreateProgress progress = CreateProgress::Complete;
        VkExtent2D requestedExtent{};
        Output oldOutput{};
        Output createdOutput{};
        Output destroyedOutput{};
        std::array<char, 4u> events{};
        std::size_t eventCount = 0u;
        bool eventOverflow = false;
        std::size_t createCount = 0u;
        std::size_t writeCount = 0u;
        std::size_t destroyCount = 0u;
        VkImageView writtenView = VK_NULL_HANDLE;
        bool descriptorSawOldState = false;
        bool destroySawPublishedState = false;
        std::string diagnostic = "transaction failure sentinel";
    };

    static void RecordEvent(CallbackState& state, const char event) noexcept
    {
        if (state.eventCount < state.events.size())
            state.events[state.eventCount] = event;
        else
            state.eventOverflow = true;
        ++state.eventCount;
    }

    static void Configure(Scene& scene)
    {
        PresentableTinyRtSceneObservationTestAccess::Populate(scene);
        scene.device_ = FakeHandle<VkDevice>(0x90000u);
        scene.storageImageView_ = FakeHandle<VkImageView>(0x90001u);
        scene.pipelineBundle_.descriptorSetLayout = FakeHandle<VkDescriptorSetLayout>(0x90002u);
        scene.pipelineBundle_.descriptorPool = FakeHandle<VkDescriptorPool>(0x90003u);
        scene.pipelineBundle_.pipelineLayout = FakeHandle<VkPipelineLayout>(0x90004u);
        scene.materialSampler_ = FakeHandle<VkSampler>(0x90005u);
        scene.dispatchExtent_ = {640u, 360u};
        scene.computeDispatchGroups_ = {80u, 45u, 1u};
        scene.storageImageLayout_ = VK_IMAGE_LAYOUT_GENERAL;
        scene.storageImageFrameRecorded_ = true;
        scene.lastOutputRedBlueSwapApplied_ = true;
        scene.pipelineEvidenceIdentityValid_ = true;
        scene.framePipelineEvidenceValid_ = true;
        scene.pipelineEvidenceIdentity_ = {};
        scene.pipelineEvidenceIdentity_.executionMode =
            horde::telemetry::RtExecutionMode::RayQueryCompute;
        scene.pipelineEvidenceIdentity_.instrumentation =
            horde::telemetry::RtInstrumentationMode::Diagnostic;
        scene.pipelineEvidenceIdentity_.activeStrategy =
            horde::telemetry::RtMaterialStrategy::GenericDielectric;
        (void)horde::telemetry::AssignRtFixedText(
            scene.pipelineEvidenceIdentity_.bundleKey, "resize-test-bundle");
        scene.pipelineEvidenceIdentity_.opaqueFast.key = {};
        (void)horde::telemetry::AssignRtFixedText(
            scene.pipelineEvidenceIdentity_.opaqueFast.key, "opaque-test");
        (void)horde::telemetry::AssignRtFixedText(
            scene.pipelineEvidenceIdentity_.opaqueFast.sha256, "opaque-sha");
        scene.pipelineEvidenceIdentity_.genericDielectric.key = {};
        (void)horde::telemetry::AssignRtFixedText(
            scene.pipelineEvidenceIdentity_.genericDielectric.key, "generic-test");
        (void)horde::telemetry::AssignRtFixedText(
            scene.pipelineEvidenceIdentity_.genericDielectric.sha256, "generic-sha");
        scene.pipelineEvidenceIdentity_.active =
            scene.pipelineEvidenceIdentity_.genericDielectric;
        scene.framePipelineEvidence_ = scene.pipelineEvidenceIdentity_;
    }

    static bool SameIdentity(
        const horde::telemetry::RtPipelineEvidenceIdentity& left,
        const horde::telemetry::RtPipelineEvidenceIdentity& right)
    {
        return left.executionMode == right.executionMode &&
               left.instrumentation == right.instrumentation &&
               left.dielectricQuality == right.dielectricQuality &&
               left.activeStrategy == right.activeStrategy &&
               left.waterQuality == right.waterQuality &&
               left.bundleKey.value == right.bundleKey.value &&
               left.opaqueFast.key.value == right.opaqueFast.key.value &&
               left.opaqueFast.sha256.value == right.opaqueFast.sha256.value &&
               left.genericDielectric.key.value == right.genericDielectric.key.value &&
               left.genericDielectric.sha256.value == right.genericDielectric.sha256.value &&
               left.active.key.value == right.active.key.value &&
               left.active.sha256.value == right.active.sha256.value;
    }

    static bool SameOutput(const Output& left, const Output& right)
    {
        return left.image == right.image && left.memory == right.memory &&
               left.view == right.view && left.allocationSize == right.allocationSize &&
               left.memoryFlags == right.memoryFlags && left.layout == right.layout;
    }

    static std::vector<std::uint64_t> OwnershipSnapshot(const Scene& scene)
    {
        std::vector<std::uint64_t> values;
        const auto addBuffer = [&values](const RtGpuBuffer& buffer) {
            values.push_back(HandleBits(buffer.buffer));
            values.push_back(HandleBits(buffer.memory));
            values.push_back(buffer.address);
            values.push_back(buffer.size);
            values.push_back(buffer.allocationSize);
            values.push_back(buffer.memoryPropertyFlags);
        };
        const auto addAs = [&values, &addBuffer](const RtAccelerationStructure& as) {
            addBuffer(as.backing);
            values.push_back(HandleBits(as.handle));
            values.push_back(as.address);
        };

        for (const RtGpuBuffer* buffer : std::array{
                 &scene.vertexBuffer_, &scene.indexBuffer_, &scene.transformBuffer_,
                 &scene.instanceBuffer_, &scene.heldLightBuffer_, &scene.fireEmitterBuffer_, &scene.qualityControlsBuffer_,
                 &scene.worldSurfaceBuffer_, &scene.staticVertexBuffer_,
                 &scene.worldPlayerVertexBuffer_, &scene.viewmodelVertexBuffer_,
                 &scene.staticIndexBuffer_, &scene.staticGeometryTransformBuffer_,
                 &scene.instanceMetadataBuffer_, &scene.primitiveMetadataBuffer_,
                 &scene.materialMetadataBuffer_, &scene.skinnedPlayerBlasUpdateScratch_,
                 &scene.viewmodelBlasUpdateScratch_, &scene.tlasUpdateScratch_,
                 &scene.pipelineBundle_.diagnosticBuffer})
        {
            addBuffer(*buffer);
        }
        for (const RtAccelerationStructure* as : std::array{
                 &scene.blas_, &scene.waterfallBlas_, &scene.finaleRoofBlas_,
                 &scene.torchBlas_, &scene.swordBlas_, &scene.gothicChestBaseBlas_,
                 &scene.gothicChestLidBlas_, &scene.rewardLanternRingBlas_,
                 &scene.rewardLanternBodyBlas_, &scene.dielectricFixtureBlas_,
                 &scene.playerBodyBlas_, &scene.playerLimbBlas_,
                  &scene.skinnedPlayerBlas_, &scene.viewmodelBlas_, &scene.collapseBlas_,
                  &scene.attackWarningRingBlas_, &scene.healingFlaskBlas_, &scene.tlas_})
        {
            addAs(*as);
        }
        for (std::size_t index = 0u;
             index < CharacterRenderSlot::kMaximumSkeletonPoseBuckets; ++index)
        {
            const auto& skeleton = scene.characterSlot_.SkeletonGpu(index);
            addBuffer(skeleton.vertices);
            addAs(skeleton.accelerationStructure);
            addBuffer(skeleton.updateScratch);
        }
        const auto& lich = scene.characterSlot_.LichGpu();
        addBuffer(lich.vertices);
        addAs(lich.accelerationStructure);
        addBuffer(lich.updateScratch);

        values.push_back(HandleBits(scene.pipelineBundle_.descriptorSetLayout));
        values.push_back(HandleBits(scene.pipelineBundle_.descriptorPool));
        values.push_back(HandleBits(scene.pipelineBundle_.descriptorSet));
        values.push_back(HandleBits(scene.pipelineBundle_.pipelineLayout));
        values.push_back(HandleBits(scene.materialSampler_));
        for (const RtMaterialStrategy strategy : {
                 RtMaterialStrategy::OpaqueFast, RtMaterialStrategy::GenericDielectric})
        {
            const auto& pipeline = scene.pipelineBundle_.Strategy(strategy);
            values.push_back(HandleBits(pipeline.pipeline));
            addBuffer(pipeline.shaderBindingTable);
        }
        for (const Scene::TextureArray* texture : std::array<const Scene::TextureArray*, 9u>{
                 &scene.materialDiffuse_, &scene.materialNormal_, &scene.materialArm_,
                 &scene.lichBaseColor_, &scene.lichEmissive_, &scene.staticBaseColor_,
                 &scene.staticNormal_, &scene.staticOrm_, &scene.staticEmissive_})
        {
            values.push_back(HandleBits(texture->image));
            values.push_back(HandleBits(texture->memory));
            values.push_back(HandleBits(texture->view));
            values.push_back(texture->allocationSize);
            values.push_back(texture->memoryPropertyFlags);
        }
        return values;
    }

    static bool Create(void* user, VkExtent2D extent, Output& output,
                       std::string& diagnostic)
    {
        auto& state = *static_cast<CallbackState*>(user);
        ++state.createCount;
        state.requestedExtent = extent;
        RecordEvent(state, 'C');
        if (state.progress >= CreateProgress::Image)
            output.image = FakeHandle<VkImage>(0xA001u);
        if (state.progress >= CreateProgress::Memory)
            output.memory = FakeHandle<VkDeviceMemory>(0xA002u);
        if (state.progress >= CreateProgress::View)
            output.view = FakeHandle<VkImageView>(0xA003u);
        if (state.progress == CreateProgress::Complete)
        {
            output.allocationSize = 4096u;
            output.memoryFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
            output.layout = VK_IMAGE_LAYOUT_GENERAL;
            state.createdOutput = output;
            diagnostic.clear();
            return true;
        }
        diagnostic = "synthetic partial output allocation failure";
        return false;
    }

    static void WriteDescriptor(void* user, VkImageView view) noexcept
    {
        auto& state = *static_cast<CallbackState*>(user);
        ++state.writeCount;
        RecordEvent(state, 'W');
        state.writtenView = view;
        state.descriptorSawOldState =
            SameOutput(state.scene->OutputImage(), state.oldOutput) &&
            state.scene->dispatchExtent_.width == 640u &&
            state.scene->dispatchExtent_.height == 360u;
    }

    static void Destroy(void* user, Output& output) noexcept
    {
        auto& state = *static_cast<CallbackState*>(user);
        ++state.destroyCount;
        RecordEvent(state, 'D');
        state.destroyedOutput = output;
        if (SameOutput(output, state.oldOutput))
        {
            const horde::telemetry::RtPipelineEvidenceIdentity defaultIdentity{};
            state.destroySawPublishedState =
                SameOutput(state.scene->OutputImage(), state.createdOutput) &&
                state.scene->dispatchExtent_.width == 1280u &&
                state.scene->dispatchExtent_.height == 720u &&
                state.scene->computeDispatchGroups_[0] == 160u &&
                state.scene->computeDispatchGroups_[1] == 90u &&
                state.scene->computeDispatchGroups_[2] == 1u &&
                !state.scene->framePipelineEvidenceValid_ &&
                SameIdentity(state.scene->framePipelineEvidence_, defaultIdentity);
        }
        output = {};
    }

    static bool Resize(Scene& scene, CallbackState& state, VkExtent2D extent,
                       std::array<std::uint32_t, 3u> groups,
                       const bool includeDestroy = true,
                       const bool includeWrite = true)
    {
        state.scene = &scene;
        state.oldOutput = scene.OutputImage();
        Scene::OutputResizeApi api{};
        api.user = &state;
        api.create = Create;
        api.writeDescriptor = includeWrite ? WriteDescriptor : nullptr;
        api.destroy = includeDestroy ? Destroy : nullptr;
        return scene.ResizeOutputWithApi(extent, groups, api, state.diagnostic);
    }

    static bool FailurePreservesScene(const CreateProgress progress)
    {
        Scene scene;
        Configure(scene);
        const auto oldOutput = scene.OutputImage();
        const auto oldExtent = scene.dispatchExtent_;
        const auto oldGroups = scene.computeDispatchGroups_;
        const auto oldPipelineIdentity = scene.pipelineEvidenceIdentity_;
        const auto oldFrameIdentity = scene.framePipelineEvidence_;
        const auto oldOwners = OwnershipSnapshot(scene);
        CallbackState state{};
        state.progress = progress;
        const bool resized = Resize(scene, state, {1280u, 720u}, {160u, 90u, 1u});
        const auto partial = state.destroyedOutput;
        const bool hasExpectedPartialOwnership =
            (progress >= CreateProgress::Image) == (partial.image != VK_NULL_HANDLE) &&
            (progress >= CreateProgress::Memory) == (partial.memory != VK_NULL_HANDLE) &&
            (progress >= CreateProgress::View) == (partial.view != VK_NULL_HANDLE);
        const bool preserved =
            !resized && state.createCount == 1u && state.writeCount == 0u &&
            state.destroyCount == 1u && state.eventCount == 2u && !state.eventOverflow &&
            state.events[0] == 'C' && state.events[1] == 'D' &&
            hasExpectedPartialOwnership &&
            state.diagnostic == "synthetic partial output allocation failure" &&
            SameOutput(scene.OutputImage(), oldOutput) &&
            scene.dispatchExtent_.width == oldExtent.width &&
            scene.dispatchExtent_.height == oldExtent.height &&
            scene.computeDispatchGroups_ == oldGroups && scene.framePipelineEvidenceValid_ &&
            scene.storageImageFrameRecorded_ && scene.lastOutputRedBlueSwapApplied_ &&
            SameIdentity(scene.pipelineEvidenceIdentity_, oldPipelineIdentity) &&
            SameIdentity(scene.framePipelineEvidence_, oldFrameIdentity) &&
            OwnershipSnapshot(scene) == oldOwners;
        scene.device_ = VK_NULL_HANDLE;
        return Require(preserved,
                      "partial output allocation failure must destroy only the partial candidate and preserve the published scene");
    }

    static bool RunTests()
    {
        bool ok = true;
        ok &= FailurePreservesScene(CreateProgress::Image);
        ok &= FailurePreservesScene(CreateProgress::Memory);
        ok &= FailurePreservesScene(CreateProgress::View);

        {
            Scene unready;
            Configure(unready);
            unready.ready_ = false;
            CallbackState state{};
            const bool resized = Resize(unready, state, {1280u, 720u}, {160u, 90u, 1u});
            const bool rejected = !resized && state.createCount == 0u &&
                                  state.writeCount == 0u && state.destroyCount == 0u;
            unready.device_ = VK_NULL_HANDLE;
            ok &= Require(rejected,
                          "an unready scene must reject resize before invoking allocation callbacks");
        }
        {
            Scene zeroExtent;
            Configure(zeroExtent);
            CallbackState state{};
            const bool resized = Resize(zeroExtent, state, {0u, 720u}, {160u, 90u, 1u});
            const bool rejected = !resized && state.createCount == 0u &&
                                  state.writeCount == 0u && state.destroyCount == 0u;
            zeroExtent.device_ = VK_NULL_HANDLE;
            ok &= Require(rejected,
                          "a zero extent must reject resize before invoking allocation callbacks");
        }
        {
            Scene invalidApi;
            Configure(invalidApi);
            CallbackState state{};
            const bool resized = Resize(
                invalidApi, state, {1280u, 720u}, {160u, 90u, 1u}, true, false);
            const bool rejected = !resized && state.createCount == 0u &&
                                  state.writeCount == 0u && state.destroyCount == 0u;
            invalidApi.device_ = VK_NULL_HANDLE;
            ok &= Require(rejected,
                          "an incomplete transaction API must reject before invoking allocation callbacks");
        }
        {
            Scene noOp;
            Configure(noOp);
            const auto oldOutput = noOp.OutputImage();
            const auto oldGroups = noOp.computeDispatchGroups_;
            const auto oldFrameIdentity = noOp.framePipelineEvidence_;
            CallbackState state{};
            const bool resized = Resize(noOp, state, {640u, 360u}, {80u, 45u, 1u});
            const bool unchanged = resized && state.createCount == 0u &&
                                   state.writeCount == 0u && state.destroyCount == 0u &&
                                   state.diagnostic.empty() &&
                                   SameOutput(noOp.OutputImage(), oldOutput) &&
                                   noOp.dispatchExtent_.width == 640u &&
                                   noOp.dispatchExtent_.height == 360u &&
                                   noOp.computeDispatchGroups_ == oldGroups &&
                                   noOp.framePipelineEvidenceValid_ &&
                                   noOp.storageImageFrameRecorded_ && noOp.lastOutputRedBlueSwapApplied_ &&
                                   SameIdentity(noOp.framePipelineEvidence_, oldFrameIdentity);
            noOp.device_ = VK_NULL_HANDLE;
            ok &= Require(unchanged,
                          "an equal extent must be a true no-op, preserving descriptors, groups, and frame evidence");
        }
        {
            Scene scene;
            Configure(scene);
            const auto oldOutput = scene.OutputImage();
            const auto oldPipelineIdentity = scene.pipelineEvidenceIdentity_;
            const auto oldOwners = OwnershipSnapshot(scene);
            CallbackState state{};
            const bool resized = Resize(scene, state, {1280u, 720u}, {160u, 90u, 1u});
            const horde::telemetry::RtPipelineEvidenceIdentity defaultFrameIdentity{};
            const bool committed = resized && state.createCount == 1u &&
                                   state.writeCount == 1u && state.destroyCount == 1u &&
                                   state.eventCount == 3u && state.events[0] == 'C' &&
                                   !state.eventOverflow && state.events[1] == 'W' &&
                                   state.events[2] == 'D' &&
                                   state.requestedExtent.width == 1280u &&
                                   state.requestedExtent.height == 720u &&
                                   state.writtenView == state.createdOutput.view &&
                                   state.descriptorSawOldState && state.destroySawPublishedState &&
                                   SameOutput(state.destroyedOutput, oldOutput) &&
                                   !SameOutput(scene.OutputImage(), oldOutput) &&
                                   SameOutput(scene.OutputImage(), state.createdOutput) &&
                                   scene.dispatchExtent_.width == 1280u &&
                                   scene.dispatchExtent_.height == 720u &&
                                   scene.computeDispatchGroups_ ==
                                       std::array<std::uint32_t, 3u>{160u, 90u, 1u} &&
                                   !scene.framePipelineEvidenceValid_ &&
                                   !scene.storageImageFrameRecorded_ && !scene.lastOutputRedBlueSwapApplied_ &&
                                   SameIdentity(scene.framePipelineEvidence_, defaultFrameIdentity) &&
                                   scene.pipelineEvidenceIdentityValid_ &&
                                   SameIdentity(scene.pipelineEvidenceIdentity_, oldPipelineIdentity) &&
                                   OwnershipSnapshot(scene) == oldOwners;
            Scene::StorageImageCapture unwrittenCapture;
            unwrittenCapture.width = 99u;
            unwrittenCapture.rgba = {1u, 2u, 3u, 4u};
            std::string captureDiagnostic;
            ok &= Require(!scene.CaptureStorageImage(unwrittenCapture, captureDiagnostic) &&
                          unwrittenCapture.width == 0u && unwrittenCapture.rgba.empty() &&
                          captureDiagnostic == "RT storage image is not ready for capture.",
                          "a resized but unwritten output must reject capture before Vulkan readback");
            scene.device_ = VK_NULL_HANDLE;
            ok &= Require(committed,
                          "successful resize must update only output ownership, refresh groups, invalidate old frame evidence, then retire the old image");
        }
        return ok;
    }
};

} // namespace horde::vulkan::raytracing

int main(int argc, char** argv)
{
    using namespace horde::vulkan::raytracing;

#ifdef _MSC_VER
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
#endif
#if HORDE_RT_ACTOR_WORKER_EXPERIMENT
    if (argc == 2 && std::string_view(argv[1]) == "--actor-worker-lifetime-check")
        return PresentableTinyRtSceneObservationTestAccess::CheckActorWorkerRetirement() ? 0 : 1;
    if (!PresentableTinyRtSceneObservationTestAccess::CheckActorWorkerRetirement()) return 1;
#endif
    if (argc == 2 && std::string_view(argv[1]) == "--player-upload-copy-benchmark")
        return PresentableTinyRtSceneObservationTestAccess::CheckPlayerUploadCopy(true) ? 0 : 1;
    if (argc == 2 && std::string_view(argv[1]) == "--player-upload-copy-check")
        return PresentableTinyRtSceneObservationTestAccess::CheckPlayerUploadCopy() ? 0 : 1;
    bool playerUploadOk = Require(PresentableTinyRtSceneObservationTestAccess::CheckPlayerUploadCopy(),
        "player upload must preserve exact pose bytes and asset lifetime across reload/move/failure");
    std::cerr << "Resource integration: existing readback/mist/torch contracts\n";
    bool ok = playerUploadOk;
    ok &= CheckIndexedActorGeometry();
    ok &= Require(PresentableTinyRtSceneObservationTestAccess::CheckPackagedFurnitureModesRetireTogether(),
                  "retiring a packaged Showcase clears only its derived furniture modes before scene reuse");
    ok &= Require(PresentableTinyRtSceneObservationTestAccess::CheckChapterResidentPublication(),
        "chapter residents keep separate GPU references and retry an unsubmitted pose");
    ok &= Require(PresentableTinyRtSceneObservationTestAccess::CheckFlaskPhysicalAliases(),
        "carried flask and world pickup share one valid immutable owner with independent poses, masks and atomic restoration");
    ok &= Require(PresentableTinyRtSceneObservationTestAccess::CheckMillWheelMaskWithCollectedSilver(),
        "mill wheel visibility follows its submitted identity independently of the last pickup");
    ok &= Require(PresentableTinyRtSceneObservationTestAccess::CheckPrivyRagInstancePublication(),
        "privy rag is a real opaque RT instance at the basket/shelf and hidden only while carried");
    ok &= PresentableTinyRtSceneObservationTestAccess::CheckPersistentReadback();
    ok &= Require(PresentableTinyRtSceneObservationTestAccess::CheckProceduralSurfaceReadiness(),
                  "chapter readiness must admit the complete world/lid code buffer and reject missing/misaligned ranges");
    ok &= Require(PresentableTinyRtSceneObservationTestAccess::CheckStaticGroupingSemantics(),
                  "adjacent static grouping must preserve every triangle/material/vertex and reject malformed input atomically");
    ok &= Require(PresentableTinyRtSceneObservationTestAccess::CheckWorldMaterialPaletteSemantics(),
                  "shared authored palette must retain byte-identical material values and every surface/normal classification");
    ok &= Require(PresentableTinyRtSceneObservationTestAccess::CheckDevelopmentStaticAdmission(),
                  "real dressed tomb/forest production registration fits the reviewed resource contracts");
    ok &= Require(PresentableTinyRtSceneObservationTestAccess::CheckMistControlsAndLifetime(),
                  "mist control must preserve default-On/shadow policy and distinguish requested from owned uploaded state");
    ok &= Require(PresentableTinyRtSceneObservationTestAccess::CheckKeeperTorchBodyAliases(),
                  "two physical world torch slots must share dark body geometry and valid static metadata aliases");
    std::cerr << "Resource integration: descriptor contracts\n";
    for (const auto instrumentation : {RtInstrumentation::Diagnostic, RtInstrumentation::Shipping})
    {
        const auto contract = TryMakeRtDescriptorIoContract(instrumentation);
        for (const auto backend : {horde::vulkan::RtExecutionBackend::RayTracingPipeline,
                                  horde::vulkan::RtExecutionBackend::RayQueryCompute})
        {
            const auto policy = TryMakeRtExecutionPolicy(backend);
            const auto layout = TryMakeRtDescriptorSetLayoutBindings(*contract,
                policy->pushConstantStages, policy->shaderStage);
            const auto count = instrumentation == RtInstrumentation::Diagnostic ? 28u : 27u;
            ok &= Require(layout && layout->count == count,
                          "both real backend layouts must fit the full Diagnostic/Shipping rosters");
            if (!layout) continue;
            ok &= Require(layout->values[count - 1u].binding == kRtBindingWaterContactRipple &&
                          layout->values[count - 1u].descriptorType == VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                          "the final owned water-ripple descriptor must survive layout construction");
            for (std::uint32_t i = 0u; i < count; ++i)
                ok &= Require(layout->values[i].binding == contract->bindings[i].binding &&
                              layout->values[i].descriptorCount == 1u &&
                              layout->values[i].stageFlags == (i == 0u ? policy->pushConstantStages : policy->shaderStage),
                              "actual layout roster and backend stage ownership must be preserved");
        }
        auto malformed = *contract;
        malformed.bindingCount = static_cast<std::uint32_t>(malformed.bindings.size() + 1u);
        ok &= Require(!TryMakeRtDescriptorSetLayoutBindings(malformed, VK_SHADER_STAGE_COMPUTE_BIT, VK_SHADER_STAGE_COMPUTE_BIT),
                      "oversized descriptor count must fail before any array access");
        malformed = *contract;
        malformed.bindings[0].kind = static_cast<RtDescriptorResourceKind>(999u);
        ok &= Require(!TryMakeRtDescriptorSetLayoutBindings(malformed, VK_SHADER_STAGE_COMPUTE_BIT, VK_SHADER_STAGE_COMPUTE_BIT),
                      "unknown resource kind must not silently become a storage descriptor");
    }
    std::cerr << "Resource integration: TLAS and water geometry\n";
    ok &= CheckTlasInstanceRefresh();
    ok &= CheckBoundedWaterDropletGeometry();
    std::cerr << "Resource integration: actual tomb intake\n";
    ok &= Require(PresentableTinyRtSceneObservationTestAccess::CheckIntegratedTombIntake(),
                  "actual combined native tomb asset intake retains the reviewed primitive/material capacities");
    std::cerr << "Resource integration: water owner lifetime\n";
    ok &= Require(PresentableTinyRtSceneObservationTestAccess::CheckWaterDropletOwnerLifetime(),
                  "water droplet CPU/GPU owner must transfer and clear through scene move/destroy");
    ok &= Require(PresentableTinyRtSceneObservationTestAccess::CheckJointPresentationOwnerLifetime(),
                  "simultaneous independent ring/flask owners survive move/assignment and clear on full or partial destruction");
    std::cerr << "Resource integration: resize contracts\n";
    ok &= PresentableTinyRtSceneOutputResizeTestAccess::RunTests();
    std::cerr << "Resource integration: command/resource observations\n";
    const auto pipelinePolicy = TryMakeRtExecutionPolicy(
        horde::vulkan::RtExecutionBackend::RayTracingPipeline);
    const auto computePolicy = TryMakeRtExecutionPolicy(
        horde::vulkan::RtExecutionBackend::RayQueryCompute);
    ok &= Require(pipelinePolicy &&
                      pipelinePolicy->shaderPipelineStage == VK_PIPELINE_STAGE_RAY_TRACING_SHADER_BIT_KHR &&
                      pipelinePolicy->shaderStage == VK_SHADER_STAGE_RAYGEN_BIT_KHR &&
                      pipelinePolicy->pushConstantStages ==
                          (VK_SHADER_STAGE_RAYGEN_BIT_KHR | VK_SHADER_STAGE_CLOSEST_HIT_BIT_KHR) &&
                      pipelinePolicy->bindPoint == VK_PIPELINE_BIND_POINT_RAY_TRACING_KHR &&
                      pipelinePolicy->requiresShaderBindingTable,
                  "pipeline execution must retain its exact stage/bind/push/SBT contract");
    ok &= Require(computePolicy &&
                      computePolicy->shaderPipelineStage == VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT &&
                      computePolicy->shaderStage == VK_SHADER_STAGE_COMPUTE_BIT &&
                      computePolicy->pushConstantStages == VK_SHADER_STAGE_COMPUTE_BIT &&
                      computePolicy->bindPoint == VK_PIPELINE_BIND_POINT_COMPUTE &&
                      !computePolicy->requiresShaderBindingTable &&
                      !TryMakeRtExecutionPolicy(horde::vulkan::RtExecutionBackend::Unsupported) &&
                      !TryMakeRtExecutionPolicy(static_cast<horde::vulkan::RtExecutionBackend>(99)),
                  "compute must require only compute stages and unsupported must not become raster");
    VkPhysicalDeviceLimits dispatchLimits{};
    dispatchLimits.maxComputeWorkGroupInvocations = 64u;
    dispatchLimits.maxComputeWorkGroupSize[0] = 8u;
    dispatchLimits.maxComputeWorkGroupSize[1] = 8u;
    dispatchLimits.maxComputeWorkGroupSize[2] = 1u;
    dispatchLimits.maxComputeWorkGroupCount[0] = 65535u;
    dispatchLimits.maxComputeWorkGroupCount[1] = 65535u;
    dispatchLimits.maxComputeWorkGroupCount[2] = 1u;
    const auto oddDispatch = TryMakeRtComputeDispatch({961u, 541u}, dispatchLimits);
    const auto exactDispatch = TryMakeRtComputeDispatch({960u, 540u}, dispatchLimits);
    ok &= Require(oddDispatch && (*oddDispatch == std::array<std::uint32_t, 3u>{121u, 68u, 1u}) &&
                      exactDispatch && (*exactDispatch == std::array<std::uint32_t, 3u>{120u, 68u, 1u}) &&
                      !TryMakeRtComputeDispatch({0u, 540u}, dispatchLimits) &&
                      !TryMakeRtComputeDispatch({UINT32_MAX, 540u}, dispatchLimits),
                  "compute dispatch must round up 8x8 safely and reject zero/unsupported group extents");
    dispatchLimits.maxComputeWorkGroupInvocations = 63u;
    ok &= Require(!TryMakeRtComputeDispatch({960u, 540u}, dispatchLimits),
                  "compute dispatch must reject a device below the fixed workgroup requirement");
    RtPipelineBundlePreflight selectedPreflight{};
    std::string preflightFailure;
    ok &= Require(ResolveCompiledRtPipelineBundlePreflight(
                      selectedPreflight, preflightFailure),
                  "compiled pair must resolve for immutable evidence identity fixture");
    horde::telemetry::RtPipelineEvidenceIdentity fixedPairIdentity{};
    ok &= Require(TryMakeRtPipelineEvidenceIdentity(
                      selectedPreflight.request,
                      selectedPreflight.strategies[0],
                      selectedPreflight.strategies[1],
                      fixedPairIdentity) &&
                      !horde::telemetry::RtFixedTextView(
                           fixedPairIdentity.bundleKey).empty() &&
                      horde::telemetry::RtFixedTextView(
                           fixedPairIdentity.opaqueFast.key) ==
                          selectedPreflight.strategies[0].canonicalKey &&
                      horde::telemetry::RtFixedTextView(
                           fixedPairIdentity.genericDielectric.key) ==
                          selectedPreflight.strategies[1].canonicalKey,
                  "fixed pair identity must retain both exact selected artifacts without truncation");
    const std::string oversizedKey(96u, 'x');
    RtPipelineBundlePreflight computePreflight{};
    horde::telemetry::RtPipelineEvidenceIdentity computeIdentity{};
    ok &= Require(ResolveCompiledRtPipelineBundlePreflight(
                      computePreflight, preflightFailure,
                      horde::vulkan::RtExecutionBackend::RayQueryCompute) &&
                      TryMakeRtPipelineEvidenceIdentity(
                          computePreflight.request, computePreflight.strategies[0],
                          computePreflight.strategies[1], computeIdentity) &&
                      computeIdentity.executionMode == horde::telemetry::RtExecutionMode::RayQueryCompute &&
                      horde::telemetry::RtFixedTextView(computeIdentity.bundleKey).starts_with("rayquery_compute_") &&
                      horde::telemetry::RtFixedTextView(computeIdentity.opaqueFast.key).starts_with("rayquery_compute_"),
                  "scene evidence must identify the actual compute backend and exact selected pair");
    horde::telemetry::RtPipelineEvidenceIdentity crossBackendIdentity{};
    ok &= Require(!TryMakeRtPipelineEvidenceIdentity(
                      computePreflight.request, selectedPreflight.strategies[0],
                      selectedPreflight.strategies[1], crossBackendIdentity),
                  "scene evidence must reject an artifact pair from the other backend");
    RtPipelineVariantArtifact oversizedArtifact = selectedPreflight.strategies[0];
    oversizedArtifact.canonicalKey = oversizedKey;
    horde::telemetry::RtPipelineEvidenceIdentity rejectedIdentity{};
    ok &= Require(!TryMakeRtPipelineEvidenceIdentity(
                      selectedPreflight.request,
                      oversizedArtifact,
                      selectedPreflight.strategies[1],
                      rejectedIdentity) &&
                      horde::telemetry::RtFixedTextView(
                          rejectedIdentity.bundleKey).empty(),
                  "identity construction must reject rather than truncate an oversized key");
    std::cerr << "Resource integration: command execution fixtures\n";
    const auto executeFixedCommands = [](
        RtSceneRecordObservation& observation,
        RtCommandExecutionLog& execution,
        const std::array<bool, 4u>& dynamicBlasWork) {
        ExecuteObservedRtSceneCommand(
            &observation, RtSceneCommandEvent::HostWriteBarrier,
            [&execution]() { execution.Push(ExecutedRtCommand::HostWriteBarrier); });
        std::uint64_t completedBlasCommands = 0u;
        const std::uint64_t blasCount = ExecuteObservedDynamicBlasCommands(
            &observation, dynamicBlasWork,
            [&observation, &execution, &completedBlasCommands](const std::size_t index) {
                static constexpr std::array<ExecutedRtCommand, 4u> commands{{
                    ExecutedRtCommand::PlayerBlas,
                    ExecutedRtCommand::SkeletonBlas0,
                    ExecutedRtCommand::SkeletonBlas1,
                    ExecutedRtCommand::LichBlas,
                }};
                execution.observationsFollowCommands =
                    execution.observationsFollowCommands &&
                    observation.commands->BlasUpdateCount() == completedBlasCommands;
                execution.Push(commands[index]);
                ++completedBlasCommands;
            },
            [&execution]() {
                execution.Push(ExecutedRtCommand::BlasToTlasBarrier);
            });
        ExecuteObservedTlasUpdateCommands(
            &observation,
            [&observation, &execution]() {
                execution.observationsFollowCommands =
                    execution.observationsFollowCommands &&
                    observation.commands->TlasUpdateCount() == 0u;
                execution.Push(ExecutedRtCommand::TlasUpdate);
            },
            [&observation, &execution]() {
                execution.observationsFollowCommands =
                    execution.observationsFollowCommands &&
                    observation.commands->TlasUpdateCount() == 1u;
                execution.Push(ExecutedRtCommand::TlasToTraceBarrier);
            });
        ExecuteObservedTraceCopyCommands(
            &observation,
            [&observation, &execution]() {
                execution.observationsFollowCommands =
                    execution.observationsFollowCommands &&
                    observation.commands->TraceCount() == 0u;
                execution.Push(ExecutedRtCommand::Trace);
            },
            [&observation, &execution]() {
                execution.observationsFollowCommands =
                    execution.observationsFollowCommands &&
                    observation.commands->TraceCount() == 1u &&
                    observation.commands->CopyCount() == 0u;
                execution.Push(ExecutedRtCommand::CopyOrBlit);
            });
        return blasCount;
    };

    RtSceneCommandObservation zeroBlasCommands{};
    RtSceneRecordObservation zeroBlasObservation{};
    zeroBlasObservation.commands = &zeroBlasCommands;
    RtCommandExecutionLog zeroBlasExecution{};
    const std::uint64_t zeroBlasCount = executeFixedCommands(
        zeroBlasObservation, zeroBlasExecution, {false, false, false, false});
    constexpr std::array<ExecutedRtCommand, 5u> expectedZeroBlas{{
        ExecutedRtCommand::HostWriteBarrier,
        ExecutedRtCommand::TlasUpdate,
        ExecutedRtCommand::TlasToTraceBarrier,
        ExecutedRtCommand::Trace,
        ExecutedRtCommand::CopyOrBlit,
    }};
    ok &= Require(zeroBlasObservation.healthy && zeroBlasCommands.ValidCompleted() &&
                      zeroBlasCount == 0u && zeroBlasCommands.BlasUpdateCount() == 0u &&
                      zeroBlasExecution.observationsFollowCommands &&
                      zeroBlasExecution.count == expectedZeroBlas.size() &&
                      std::equal(expectedZeroBlas.begin(), expectedZeroBlas.end(),
                                 zeroBlasExecution.commands.begin()),
                  "production command routing must execute no BLAS work/barrier for a zero-work frame");

    RtSceneCommandObservation fourBlasCommands{};
    RtSceneRecordObservation fourBlasObservation{};
    fourBlasObservation.commands = &fourBlasCommands;
    RtCommandExecutionLog fourBlasExecution{};
    const std::uint64_t fourBlasCount = executeFixedCommands(
        fourBlasObservation, fourBlasExecution, {true, true, true, true});
    constexpr std::array<ExecutedRtCommand, 10u> expectedFourBlas{{
        ExecutedRtCommand::HostWriteBarrier,
        ExecutedRtCommand::PlayerBlas,
        ExecutedRtCommand::SkeletonBlas0,
        ExecutedRtCommand::SkeletonBlas1,
        ExecutedRtCommand::LichBlas,
        ExecutedRtCommand::BlasToTlasBarrier,
        ExecutedRtCommand::TlasUpdate,
        ExecutedRtCommand::TlasToTraceBarrier,
        ExecutedRtCommand::Trace,
        ExecutedRtCommand::CopyOrBlit,
    }};
    ok &= Require(fourBlasObservation.healthy && fourBlasCommands.ValidCompleted() &&
                      fourBlasCount == 4u && fourBlasCommands.BlasUpdateCount() == 4u &&
                      fourBlasCommands.TlasUpdateCount() == 1u &&
                      fourBlasCommands.TraceCount() == 1u &&
                      fourBlasCommands.CopyCount() == 1u &&
                      fourBlasExecution.observationsFollowCommands &&
                      fourBlasExecution.count == expectedFourBlas.size() &&
                      fourBlasExecution.commands == expectedFourBlas,
                  "production command routing must execute and observe each BLAS, one dependency barrier, TLAS, trace, and copy in order");

    const std::string sceneSource = ReadCompactSource(
        std::filesystem::path(HORDE_RT_SOURCE_DIR) /
        "src/vulkan/raytracing/PresentableTinyRtScene.cpp");
    constexpr std::string_view diagnosticResetPrefix =
        "!WriteBuffer(pipelineBundle_.diagnosticBuffer,&clearedDielectricDiagnostics,"
        "sizeof(clearedDielectricDiagnostics),\"dielectricdiagnosticsreset\",diagnostic";
    ok &= Require(
        sceneSource.find(std::string(diagnosticResetPrefix) + ",observation") ==
            std::string::npos &&
            sceneSource.find(std::string(diagnosticResetPrefix) + "))") !=
                std::string::npos,
        "Diagnostic reset must not change the observed DynamicUpload set");
    const std::size_t updateStart = sceneSource.find(
        "boolPresentableTinyRtScene::UpdateDynamicInstances(");
    const std::size_t recordStart = sceneSource.find(
        "boolPresentableTinyRtScene::RecordTraceAndCopy(");
    ok &= Require(updateStart != std::string::npos &&
                      recordStart > updateStart &&
                      sceneSource.substr(updateStart, recordStart - updateStart).find(
                          "ReadBuffer(pipelineBundle_.diagnosticBuffer") ==
                          std::string::npos,
                  "dynamic recording must not read the prior Diagnostic submission");

    std::cerr << "Resource integration: not-ready rejection\n";
    PresentableTinyRtScene notReadyScene;
    PresentableTinyRtSceneObservationTestAccess::MarkTlasDefinitions(notReadyScene);
    PresentableTinyRtSceneObservationTestAccess::MarkPendingTlasDefinitions(notReadyScene);
    ok &= Require(PresentableTinyRtSceneObservationTestAccess::HasTlasDefinitions(notReadyScene),
                  "recorded-but-unsubmitted BUILD must not change the committed definition baseline");
    horde::telemetry::RtStageAccumulator notReadyStages;
    NoWorkClock noWorkClock;
    RtSceneRecordObservation notReadyObservation{
        &notReadyStages, &noWorkClock, ReadNoWorkClock};
    VkImageLayout notReadyLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    std::string notReadyDiagnostic;
    ok &= Require(notReadyStages.Begin(),
                  "not-ready record observation attempt did not begin");
    ok &= Require(
        !notReadyScene.RecordTraceAndCopy(
            VK_NULL_HANDLE, VK_NULL_HANDLE, notReadyLayout, VkExtent2D{},
            RtSceneFrameInputs{}, notReadyDiagnostic, &notReadyObservation) &&
            noWorkClock.reads == 0u,
        "record rejection before renderer work must not sample observation clocks");
    notReadyScene.NotifyFrameSubmitted();
    ok &= Require(PresentableTinyRtSceneObservationTestAccess::HasTlasDefinitions(notReadyScene),
                  "new/rejected recording must discard a prior unsubmitted definition change");
    ok &= Require(notReadyStages.Abort(),
                  "not-ready record observation attempt did not abort");

    std::cerr << "Resource integration: preview inventory\n";
    PresentableTinyRtScene previewInventoryScene;
    ok &= Require(PresentableTinyRtSceneObservationTestAccess::CheckGlassVisibility(previewInventoryScene, true),
                  "Glass On must preserve fixture, mixed lantern body and procedural arm ray admission");
    ok &= Require(PresentableTinyRtSceneObservationTestAccess::CheckGlassVisibility(previewInventoryScene, false),
                  "Glass Off masks the fixture on all ray bits for either profile and repeated frame requests");
    PresentableTinyRtSceneObservationTestAccess::AdmitPreviewInventoryFixture(previewInventoryScene);
    const auto previewInventory = previewInventoryScene.ResourceInventory();
    ok &= Require(previewInventory.tlasInstanceCount == 7u &&
                      previewInventory.topLevelAccelerationStructureCount == 1u &&
                      previewInventory.bufferCount == 0u && previewInventory.memoryAllocationCount == 1u &&
                      previewInventory.deviceLocalBytes == 768u && previewInventory.hostVisibleBytes == 0u,
                  "preview evidence must use admitted topology and actual environment allocation");
    PresentableTinyRtScene movedPreview(std::move(previewInventoryScene));
    ok &= Require(movedPreview.IsReady() && !movedPreview.GlassEnabled() && previewInventoryScene.GlassEnabled() &&
                      movedPreview.Profile() == RtSceneProfile::GraphicsPreview && movedPreview.TlasInstanceCount() == 7u &&
                      movedPreview.ResourceInventory().tlasInstanceCount == previewInventory.tlasInstanceCount &&
                      movedPreview.ResourceInventory().memoryAllocationCount == previewInventory.memoryAllocationCount &&
                      movedPreview.ResourceInventory().deviceLocalBytes == previewInventory.deviceLocalBytes &&
                      !previewInventoryScene.IsReady() && previewInventoryScene.TlasInstanceCount() == 0u &&
                      previewInventoryScene.ResourceInventory().topLevelAccelerationStructureCount == 0u &&
                      previewInventoryScene.ResourceInventory().memoryAllocationCount == 0u,
                  "preview topology and panorama allocation must move to exactly one owner");
    PresentableTinyRtScene assignedPreview;
    assignedPreview = std::move(movedPreview);
    ok &= Require(assignedPreview.IsReady() && !assignedPreview.GlassEnabled() && movedPreview.GlassEnabled() &&
                      assignedPreview.Profile() == RtSceneProfile::GraphicsPreview &&
                      assignedPreview.TlasInstanceCount() == 7u &&
                      assignedPreview.ResourceInventory().tlasInstanceCount == previewInventory.tlasInstanceCount &&
                      assignedPreview.ResourceInventory().memoryAllocationCount == previewInventory.memoryAllocationCount &&
                      assignedPreview.ResourceInventory().deviceLocalBytes == previewInventory.deviceLocalBytes &&
                      !movedPreview.IsReady() && movedPreview.TlasInstanceCount() == 0u &&
                      movedPreview.ResourceInventory().topLevelAccelerationStructureCount == 0u &&
                      movedPreview.ResourceInventory().memoryAllocationCount == 0u,
                  "preview move assignment must retain one ready topology and panorama allocation owner");

    PresentableTinyRtScene scene;
    PresentableTinyRtSceneObservationTestAccess::Populate(scene);
#ifndef NDEBUG
    const auto originalHandles = scene.CaptureResourceHandles();
    ok &= Require(originalHandles.ready &&
                      originalHandles.bottomLevelAccelerationStructures.size() == 23u &&
                      originalHandles.topLevelAccelerationStructures.size() == 1u &&
                      originalHandles.pipelines.size() == 2u &&
                      originalHandles.shaderBindingTableBuffers.size() == 2u &&
                      originalHandles.descriptorSets.size() == 1u &&
                      originalHandles.textureImages.size() == 9u &&
                      originalHandles.outputImage != 0u &&
                      originalHandles.outputMemory != 0u &&
                      originalHandles.outputView != 0u &&
                      scene.CaptureResourceHandles() == originalHandles,
                  "Debug identity snapshot must include all actual owners and be read-only");
#endif
    RtDiagnosticCounterPayload completedDiagnostic{};
    for (std::size_t index = 0u; index < completedDiagnostic.counters.size(); ++index)
    {
        completedDiagnostic.counters[index] = static_cast<std::uint32_t>(index + 1u);
    }
    scene.PublishCompletedDiagnostic(completedDiagnostic);
    ok &= Require(scene.DielectricTransportOverflowCount() == 1u &&
                      scene.PrimaryPlayerPixelCount() == 39u &&
                      scene.PrimaryRewardBodyPixelCount() == 41u,
                  "legacy getters must project one explicitly published completed record");
    const auto diagnostic = scene.ResourceInventory();
    ok &= Require(diagnostic.bufferCount == 54u &&
                      diagnostic.memoryAllocationCount == 64u &&
                      diagnostic.bottomLevelAccelerationStructureCount == 23u &&
                      scene.BlasCount() == 23u &&
                      diagnostic.topLevelAccelerationStructureCount == 1u &&
                      diagnostic.tlasInstanceCount == PresentableTinyRtScene::kOrdinaryTlasInstanceCount &&
                      diagnostic.pipelineCount == 2u &&
                      diagnostic.shaderBindingTableCount == 2u &&
                      diagnostic.descriptorSetCount == 1u,
                  "live inventory must include direct, character, image, and both SBT owners");
    ok &= Require(diagnostic.hostVisibleBytes == 3584u &&
                      diagnostic.deviceLocalBytes == 4736u,
                  "host-visible and device-local bytes must use inclusive allocation classes");

    PresentableTinyRtSceneObservationTestAccess::RemoveDiagnosticBuffer(scene);
    const auto shipping = scene.ResourceInventory();
    ok &= Require(shipping.bufferCount == 53u &&
                      shipping.memoryAllocationCount == 63u &&
                      shipping.hostVisibleBytes == 3520u &&
                      shipping.deviceLocalBytes == 4672u,
                  "inventory must count only a genuinely live Diagnostic buffer");

    PresentableTinyRtSceneObservationTestAccess::MarkTlasDefinitions(scene);
    PresentableTinyRtSceneObservationTestAccess::MarkPendingTlasDefinitions(scene);
    PresentableTinyRtScene moved(std::move(scene));
#ifndef NDEBUG
    const auto movedHandles = moved.CaptureResourceHandles();
    const auto relinquishedHandles = scene.CaptureResourceHandles();
    ok &= Require(movedHandles == originalHandles &&
                      !relinquishedHandles.ready &&
                      relinquishedHandles.bottomLevelAccelerationStructures.empty() &&
                      relinquishedHandles.topLevelAccelerationStructures.empty() &&
                      relinquishedHandles.pipelines.empty() &&
                      relinquishedHandles.shaderBindingTableBuffers.empty() &&
                      relinquishedHandles.descriptorSets.empty() &&
                      relinquishedHandles.textureImages.empty() &&
                      relinquishedHandles.outputImage == 0u &&
                      relinquishedHandles.outputMemory == 0u &&
                      relinquishedHandles.outputView == 0u,
                  "Debug opaque identities must transfer to exactly one owner on move");
#endif
    ok &= Require(!PresentableTinyRtSceneObservationTestAccess::HasTlasDefinitions(scene) &&
                      PresentableTinyRtSceneObservationTestAccess::HasTlasDefinitions(moved),
                  "TLAS definition cache must follow its sole scene owner on move");
    moved.NotifyFrameSubmitted();
    scene.NotifyFrameSubmitted();
    ok &= Require(PresentableTinyRtSceneObservationTestAccess::HasTlasDefinitions(moved, 99u) &&
                      !PresentableTinyRtSceneObservationTestAccess::HasTlasDefinitions(scene, 99u),
                  "only the moved owner may commit its pending BUILD after successful submission");
    moved.NotifyFrameSubmitted();
    ok &= Require(PresentableTinyRtSceneObservationTestAccess::HasTlasDefinitions(moved, 99u),
                  "submission notification with no pending BUILD must be idempotent");
    std::cerr << "Resource integration: populated inventory\n";
    PresentableTinyRtScene emptyScene;
    PresentableTinyRtSceneObservationTestAccess::MarkTlasDefinitions(emptyScene);
    PresentableTinyRtSceneObservationTestAccess::MarkPendingTlasDefinitions(emptyScene);
    PresentableTinyRtSceneObservationTestAccess::MarkFireUpload(emptyScene);
    emptyScene.Destroy();
    ok &= Require(!emptyScene.HasUploadedFireEmitters() && emptyScene.UploadedFireEmitters().activeCount == 0u,
                  "no-device destruction must invalidate and clear the last raw fire upload");
    emptyScene.NotifyFrameSubmitted();
    ok &= Require(!PresentableTinyRtSceneObservationTestAccess::HasTlasDefinitions(emptyScene),
                  "even partial/no-device destruction must invalidate cached TLAS definitions");
    const auto movedFrom = scene.ResourceInventory();
    const auto movedTo = moved.ResourceInventory();
    ok &= Require(moved.HasUploadedFireEmitters() && !scene.HasUploadedFireEmitters() &&
                      moved.UploadedFireEmitters().activeCount == 2u &&
                      moved.UploadedFireEmitters().selectedStableIds[0] == 3u &&
                      moved.UploadedFireEmitters().selectedStableIds[1] == 4u &&
                      scene.UploadedFireEmitters().activeCount == 0u,
                  "packed raw fire upload must move to exactly one owner without becoming a frame ACK");
    ok &= Require(moved.HasUploadedQualityControls() && !scene.HasUploadedQualityControls() &&
                      moved.QualityControls().controls == std::array<std::uint32_t, 4u>{{2u, 4u, 2u, 0u}} &&
                      moved.UploadedFireQuality() == horde::vulkan::raytracing::FireEmitterQuality::Low,
                  "actual uploaded policy must transfer to exactly one owner with its buffer");
    ok &= Require(scene.BlasCount() == 0u && moved.BlasCount() == 23u &&
                      movedFrom.bufferCount == 0u &&
                      movedFrom.memoryAllocationCount == 0u &&
                      movedFrom.hostVisibleBytes == 0u &&
                      movedFrom.deviceLocalBytes == 0u,
                  "scene move must clear resource handles and allocation facts from the source");
    ok &= Require(movedTo.bufferCount == shipping.bufferCount &&
                      movedTo.memoryAllocationCount == shipping.memoryAllocationCount &&
                      movedTo.hostVisibleBytes == shipping.hostVisibleBytes &&
                      movedTo.deviceLocalBytes == shipping.deviceLocalBytes,
                  "scene move must preserve one live inventory owner");

#ifndef NDEBUG
    const auto captureBase = std::filesystem::absolute(
        std::filesystem::temp_directory_path()).lexically_normal();
    auto normalizedCaptureBase = captureBase;
    if (!normalizedCaptureBase.has_filename())
        normalizedCaptureBase = normalizedCaptureBase.parent_path();
    const auto captureRoot = normalizedCaptureBase /
        ("horde-rt-viewmodel-capture-tests-" +
         std::to_string(reinterpret_cast<std::uintptr_t>(&ok)));
    const bool captureRootSafe = captureRoot.parent_path().lexically_normal() ==
            normalizedCaptureBase &&
        captureRoot.filename().string().starts_with("horde-rt-viewmodel-capture-tests-");
    std::error_code captureError;
    bool captureRootCreated = false;
    if (captureRootSafe)
        captureRootCreated = std::filesystem::create_directory(captureRoot, captureError);
    if (!(captureRootSafe && captureRootCreated && !captureError))
    {
        std::cerr << "FAIL: viewmodel capture test directory creation failed: base='"
                  << normalizedCaptureBase.string() << "' root='" << captureRoot.string()
                  << "' safe=" << captureRootSafe << " created=" << captureRootCreated
                  << " error='" << captureError.message() << "'\n";
        ok = false;
    }
    if (captureRootSafe && captureRootCreated && !captureError)
    {
        const auto notReadyPath = captureRoot / "not-ready.obj";
        std::string captureDiagnostic;
        PresentableTinyRtScene notReady;
        ok &= Require(!notReady.CaptureViewmodelMesh(
                          notReadyPath.string(), captureDiagnostic) &&
                          !std::filesystem::exists(notReadyPath),
                      "viewmodel capture must reject a scene that is not ready");
        const auto worldNotReadyPath = captureRoot / "world-not-ready.obj";
        captureDiagnostic.clear();
        ok &= Require(!notReady.CapturePlayerWorldBodyMesh(
                          worldNotReadyPath.string(), captureDiagnostic) &&
                          !std::filesystem::exists(worldNotReadyPath),
                      "world-body capture must reject a scene that is not ready");

        const auto notCurrentPath = captureRoot / "not-current.obj";
        PresentableTinyRtScene notCurrent;
        PresentableTinyRtSceneObservationTestAccess::ConfigureCaptureFixture(
            notCurrent, true, false);
        captureDiagnostic.clear();
        ok &= Require(!notCurrent.CaptureViewmodelMesh(
                          notCurrentPath.string(), captureDiagnostic) &&
                          !std::filesystem::exists(notCurrentPath),
                      "viewmodel capture must reject a non-current pose");
        const auto worldNotCurrentPath = captureRoot / "world-not-current.obj";
        captureDiagnostic.clear();
        ok &= Require(!notCurrent.CapturePlayerWorldBodyMesh(
                          worldNotCurrentPath.string(), captureDiagnostic) &&
                          !std::filesystem::exists(worldNotCurrentPath),
                      "world-body capture must reject a stale or absent upload");

        PresentableTinyRtScene rejectedRecord;
        PresentableTinyRtSceneObservationTestAccess::ConfigureCaptureFixture(
            rejectedRecord, true, true);
        PresentableTinyRtSceneObservationTestAccess::ForceUnsupportedScaledPresentation(
            rejectedRecord);
        VkImageLayout rejectedLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        captureDiagnostic.clear();
        ok &= Require(!rejectedRecord.RecordTraceAndCopy(
                          VK_NULL_HANDLE, VK_NULL_HANDLE, rejectedLayout,
                          VkExtent2D{2u, 2u}, RtSceneFrameInputs{},
                          captureDiagnostic) &&
                          captureDiagnostic.find("cannot linearly upscale") !=
                              std::string::npos,
                      "unsupported scaled presentation must return before renderer/Vulkan work");
        const auto afterRejectedRecordPath =
            captureRoot / "world-after-rejected-record.obj";
        captureDiagnostic.clear();
        ok &= Require(!rejectedRecord.CapturePlayerWorldBodyMesh(
                          afterRejectedRecordPath.string(), captureDiagnostic) &&
                          !std::filesystem::exists(afterRejectedRecordPath),
                      "early RecordTraceAndCopy failure must invalidate prior world-body capture evidence");

        const auto outputPath = captureRoot / "synthetic.obj";
        PresentableTinyRtScene synthetic;
        PresentableTinyRtSceneObservationTestAccess::ConfigureCaptureFixture(
            synthetic, true, true);
        captureDiagnostic.clear();
        ok &= Require(synthetic.CaptureViewmodelMesh(
                          outputPath.string(), captureDiagnostic) &&
                          captureDiagnostic.empty(),
                      "viewmodel capture must write a current synthetic upload");
        std::ifstream output(outputPath, std::ios::binary);
        const std::string outputText((std::istreambuf_iterator<char>(output)),
                                     std::istreambuf_iterator<char>());
        const std::string expectedText =
            "# Exact CPU viewmodel upload, model-space metres; not GPU readback.\n"
            "# model_to_world_row_major_3x4 -1 0 0 2 0 1 0 -0.75 0 0 -1 3\n"
            "v 1 2 3\nv 4 5 6\nv -1 -2 -3\nv 7 8 9\nv -4 -5 -6\nv 10 11 12\n"
            "vt 0 0\nvt 0.25 0.5\nvt 1 0\nvt 0.125 0.875\nvt 0.75 0.25\nvt 0.625 0.375\n"
            "vn 0 0 1\nvn 0 1 0\nvn 1 0 0\nvn 0 0 -1\nvn 0 -1 0\nvn -1 0 0\n"
            "g ViewmodelSleeves\n"
            "f 1/1/1 2/2/2 3/3/3\n"
            "g ViewmodelGauntlets\n"
            "f 6/6/6 4/4/4 5/5/5\n";
        ok &= Require(outputText == expectedText,
                      "viewmodel capture must preserve exact upload attributes, groups, and indices");

        const auto worldOutputPath = captureRoot / "synthetic-world-body.obj";
        captureDiagnostic.clear();
        ok &= Require(synthetic.CapturePlayerWorldBodyMesh(
                          worldOutputPath.string(), captureDiagnostic) &&
                          captureDiagnostic.empty(),
                      "world-body capture must write the current skinned upload");
        std::ifstream worldOutput(worldOutputPath, std::ios::binary);
        const std::string worldOutputText((std::istreambuf_iterator<char>(worldOutput)),
                                          std::istreambuf_iterator<char>());
        const std::string expectedWorldText =
            "# Exact CPU PlayerWorldBody upload, model-space metres; not GPU readback.\n"
            "# model_to_world_row_major_3x4 1 0 0 -2 0 1 0 0.75 0 0 1 -3\n"
            "v 1 2 3\nv 4 5 6\nv -1 -2 -3\nv 7 8 9\nv -4 -5 -6\nv 10 11 12\n"
            "vt 0 0\nvt 0.25 0.5\nvt 1 0\nvt 0.125 0.875\nvt 0.75 0.25\nvt 0.625 0.375\n"
            "vn 0 0 1\nvn 0 1 0\nvn 1 0 0\nvn 0 0 -1\nvn 0 -1 0\nvn -1 0 0\n"
            "g BodyPrimaryVisible\nf 1/1/1 2/2/2 3/3/3\n"
            "g NearFacePrimaryMasked\nf 6/6/6 4/4/4 5/5/5\n";
        ok &= Require(worldOutputText == expectedWorldText,
                      "world-body capture must preserve uploaded pose, TLAS transform, ranges and indices");

        const auto worldBadIndexPath = captureRoot / "world-bad-index.obj";
        PresentableTinyRtSceneObservationTestAccess::SetFirstWorldBodyIndex(
            synthetic, 3u);
        captureDiagnostic.clear();
        ok &= Require(!synthetic.CapturePlayerWorldBodyMesh(
                          worldBadIndexPath.string(), captureDiagnostic) &&
                          !std::filesystem::exists(worldBadIndexPath),
                      "world-body capture must reject indices outside the primitive vertex range");
        PresentableTinyRtSceneObservationTestAccess::SetFirstWorldBodyIndex(
            synthetic, 0u);
        const auto worldEmptyRosterPath = captureRoot / "world-empty-roster.obj";
        PresentableTinyRtSceneObservationTestAccess::SetWorldBodyPrimitives(
            synthetic, false);
        captureDiagnostic.clear();
        ok &= Require(!synthetic.CapturePlayerWorldBodyMesh(
                          worldEmptyRosterPath.string(), captureDiagnostic) &&
                          !std::filesystem::exists(worldEmptyRosterPath),
                      "world-body capture must reject an empty primitive roster");
        PresentableTinyRtSceneObservationTestAccess::SetWorldBodyPrimitives(
            synthetic, true);

        const std::string sentinel = "do-not-overwrite\n";
        {
            std::ofstream existing(outputPath, std::ios::binary | std::ios::trunc);
            existing << sentinel;
        }
        captureDiagnostic.clear();
        ok &= Require(!synthetic.CaptureViewmodelMesh(
                          outputPath.string(), captureDiagnostic),
                      "viewmodel capture must reject an existing output path");
        std::ifstream preserved(outputPath, std::ios::binary);
        const std::string preservedText((std::istreambuf_iterator<char>(preserved)),
                                         std::istreambuf_iterator<char>());
        ok &= Require(preservedText == sentinel,
                      "existing viewmodel capture output must remain unchanged");

        const std::string worldSentinel = "do-not-overwrite-world\n";
        {
            std::ofstream existing(worldOutputPath, std::ios::binary | std::ios::trunc);
            existing << worldSentinel;
        }
        captureDiagnostic.clear();
        ok &= Require(!synthetic.CapturePlayerWorldBodyMesh(
                          worldOutputPath.string(), captureDiagnostic),
                      "world-body capture must reject an existing output path");
        std::ifstream worldPreserved(worldOutputPath, std::ios::binary);
        const std::string preservedWorldText(
            (std::istreambuf_iterator<char>(worldPreserved)),
            std::istreambuf_iterator<char>());
        ok &= Require(preservedWorldText == worldSentinel,
                      "existing world-body capture output must remain unchanged");
    }
    if (captureRootCreated)
        std::filesystem::remove_all(captureRoot, captureError);
#endif

    return ok ? 0 : 1;
}

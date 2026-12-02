#include "scene/assets/SkinnedPbrActorWorker.h"
#include "scene/CompanionPose.h"
#include "scene/CompanionAnimationAsset.h"
#include "graphics/TemporalGeometryHistory.h"
#include "vulkan/raytracing/PlayerRenderSlot.h"
#include "vulkan/raytracing/RtReconstructionPoseHistory.h"
#include <chrono>
#include <cstring>
#include <cstdlib>
#include <iostream>

namespace
{
using namespace horde::scene;
using namespace horde::scene::assets;
using Worker = SkinnedPbrActorWorker;
using Clock = std::chrono::steady_clock;
int checks = 0;
void Check(bool pass, const char* description)
{
    ++checks;
    if (!pass) { std::cerr << "FAIL: " << description << '\n'; std::exit(1); }
}
SkinnedClipSet Clips()
{
    SkinnedClipSet clips;
    clips.clips[0] = {"Warden|idle", true, true};
    clips.clips[1] = {"Warden|walk", true, true};
    clips.clips[2] = {"", false, false}; clips.clips[3] = {"", false, false};
    return clips;
}
void Load(SkinnedPbrActor& actor,const std::filesystem::path& candidate={})
{
    std::string error;
    const auto path=candidate.empty()?std::filesystem::path(HORDE_RT_SOURCE_DIR) /
        "assets/models/characters/runtime/kit-warden-v1/kit-warden-lod0.runtime.glb":candidate;
    const auto filename=path.filename().string();
    Check(actor.Load(path.parent_path(),filename.c_str(), Clips(), error),
        error.c_str());
}
Worker::Request Request(unsigned tick)
{
    Worker::Request request;
    request.identity = tick + 1; request.generation = tick / 27;
    request.time = float(tick) / 60;
    request.hasBlend = true;
    request.blend = {SkinnedClip::Walking, request.time, float(tick % 3) * .5f};
    horde::gameplay::dialogue::CompanionActingPose acting;
    acting.headPitch = .03f * std::sin(request.time * 5);
    acting.headYaw = .025f * std::sin(request.time * 2.3f);
    acting.chestPitch = .012f * std::sin(request.time * 3.1f);
    const auto rotations = CompanionUpperBodyRotations(acting);
    Check(request.SetRotations(rotations), "bounded owned rotation request");
    return request;
}
bool Serial(SkinnedPbrActor& actor, const Worker::Request& request, std::string& error,
            SkinWorkMetrics* work = nullptr)
{
    std::array<SkinnedNodeRotation, 8> rotations;
    for (std::size_t i = 0; i < request.rotationCount; ++i)
        rotations[i] = {request.rotations[i].name.data(), request.rotations[i].value};
    return actor.Pose(request.clip, request.time, error, std::span(rotations).first(request.rotationCount),
        request.hasBlend ? &request.blend : nullptr, work);
}
bool Same(const SkinnedPbrActor& a, const SkinnedPbrActor& b)
{
    return a.Asset().vertices.size() == b.Asset().vertices.size() &&
        std::memcmp(a.Asset().vertices.data(), b.Asset().vertices.data(),
            a.Asset().vertices.size() * sizeof(StaticRtVertex)) == 0 &&
        a.Asset().bounds.minimum == b.Asset().bounds.minimum &&
        a.Asset().bounds.maximum == b.Asset().bounds.maximum;
}
std::uint64_t Hash(std::uint64_t value, const void* data, std::size_t bytes)
{
    const auto* source = static_cast<const unsigned char*>(data);
    for (std::size_t i = 0; i < bytes; ++i) { value ^= source[i]; value *= 1099511628211ull; }
    return value;
}
std::uint64_t Ns(Clock::time_point start)
{
    return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
}

void VerifyKitHistory(SkinnedPbrActor& actor)
{
    using namespace horde::vulkan::raytracing;
    using namespace horde::graphics::temporal;
    constexpr auto slot = static_cast<std::size_t>(RtReconstructionPoseSlot::Kit);
    constexpr std::uint32_t lane = 27u;
    constexpr std::uint32_t packedVertexBase = 10300u;
    std::string error;
    Check(actor.Pose(SkinnedClip::Walking, 0.12f, error), error.c_str());
    const auto before = actor.Asset().vertices;
    const auto topology = actor.Asset().indices;
    const auto& asset = actor.Asset();
    const RtReconstructionPoseKey key{918u, lane, 25u, 925u, 5u, 14u,
        static_cast<std::uint32_t>(asset.primitives.size()), packedVertexBase, 235u,
        static_cast<std::uint32_t>(before.size())};
    RtReconstructionPoseHistory::Capacities capacities{};
    capacities[0] = 64u; // Exercise a nonzero pose slab offset.
    capacities[slot] = key.vertexCount;
    RtReconstructionPoseHistory history;
    history.Allocate(capacities);
    history.Stage(slot, key, asset.vertices, true);
    Check(!history.FindPrevious(lane), "a recorded pose alone cannot become reconstruction history");
    history.CommitSubmitted();
    Check(actor.Pose(SkinnedClip::Walking, 0.32f, error) && actor.Asset().indices == topology, error.c_str());
    history.Stage(slot, key, asset.vertices, true);
    const auto prior = history.FindPrevious(lane);
    Check(prior && prior->positions.size() == before.size() && prior->needsUpload &&
        prior->packedVertexBase == packedVertexBase && prior->positionOffset == capacities[0],
        "the same Kit TLAS lane and topology recover its exact submitted pose and private offset");

    // Select a moving triangle from the real game rig. The expected position
    // comes from the independently retained previous CPU skin, not its history slab.
    constexpr std::array<float, 3u> weights{{0.24f, 0.31f, 0.45f}};
    const auto asVector = [](const auto& p) { return Vec3{p[0], p[1], p[2]}; };
    const Camera camera{{0, 1, 3}, {0, 0, -1}, {1, 0, 0}, {0, 1, 0}, 960u, 540u};
    float largestShiftPixels = 0.0f;
    for (const auto& primitive : asset.primitives) {
        for (std::size_t index = 0; index < primitive.indexCount; index += 3u) {
            Vec3 actual{}, expected{}, current{};
            for (std::size_t corner = 0u; corner < 3u; ++corner) {
                const auto localIndex = primitive.vertexOffset + topology[primitive.indexOffset + index + corner];
                const auto packed = packedVertexBase + localIndex;
                const auto historyIndex = packed - prior->packedVertexBase;
                Check(historyIndex < prior->positions.size(), "packed ray triangle stays within Kit's pose slab");
                actual = actual + asVector(prior->positions[historyIndex]) * weights[corner];
                expected = expected + asVector(before[localIndex].position) * weights[corner];
                current = current + asVector(asset.vertices[localIndex].position) * weights[corner];
            }
            Check(actual.x == expected.x && actual.y == expected.y && actual.z == expected.z,
                  "prior triangle barycentrics reproduce the previous authored Kit deformation exactly");
            const auto previousProjection = Project(camera, actual);
            const auto currentProjection = Project(camera, current);
            if (previousProjection && currentProjection && Inside(*previousProjection) && Inside(*currentProjection)) {
                const float dx = (previousProjection->u - currentProjection->u) * float(camera.width);
                const float dy = (previousProjection->v - currentProjection->v) * float(camera.height);
                largestShiftPixels = std::max(largestShiftPixels, std::hypot(dx, dy));
            }
        }
    }
    Check(largestShiftPixels > 0.25f, "the Kit walk produces nonzero projected motion with an unchanged camera and TLAS transform");
    std::cout << "Kit reconstruction correspondence at 960x540, largest fixed-camera triangle displacement: "
              << largestShiftPixels << " pixels\n";

    history.MarkUploaded(slot);
    Check(!history.FindPrevious(lane)->needsUpload, "a submitted pose is transferred once");
    auto other = key;
    other.indexBase += 3u;
    history.Stage(slot, other, asset.vertices, true);
    Check(!history.FindPrevious(lane), "reused TLAS lane rejects a changed triangle registration");
    other = key;
    other.stableObject += 1u;
    history.Stage(slot, other, asset.vertices, true);
    Check(!history.FindPrevious(lane), "reused TLAS lane rejects another actor");
    history.Stage(slot, key, asset.vertices, true);
    history.AbandonStaged();
    history.Stage(slot, key, asset.vertices, false);
    Check(!history.FindPrevious(lane), "abandoned skin update cannot be used as a submitted pose");
}

int Contracts()
{
    SkinnedPbrActor serial, threaded;
    Load(serial); Load(threaded);
    Worker worker(threaded);
    for (unsigned tick = 0; tick < 81; ++tick)
    {
        auto request = Request(tick);
        const auto expected = request;
        request.measure = true;
        Worker::Job job, duplicate;
        Check(job.Start(worker, request), "start exclusive job");
        Check(!duplicate.Start(worker, request), "reject second job while outstanding, even if completed");
        request.time += 99; request.rotations[0].name.fill('x'); request.blend.weight = 0;
        std::string error;
        SkinWorkMetrics serialWork;
        Check(Serial(serial, expected, error, &serialWork), error.c_str());
        const auto result = job.Wait();
        Check(result.success && result.identity == expected.identity && result.generation == expected.generation,
            "result retains owned input identity and generation");
        Check(Same(serial, threaded), "exact actual-rig vertex and grounded bounds parity");
        Check(result.work.vertices > 0 && result.work.vertices == serialWork.vertices &&
            result.work.joints == serialWork.joints && result.work.copies == serialWork.copies &&
            result.work.copyBytes == serialWork.copyBytes && result.poseNanoseconds > 0,
            "worker-local metrics are returned only after joining");
        Check(!job.Active(), "joined ticket releases actor ownership");
    }
    const auto request = Request(99);
    {
        Worker::Job earlyReturn;
        Check(earlyReturn.Start(worker, request), "early-return job started");
        // Destructor is the same guard used by owner paths that return before upload.
    }
    std::string error;
    Check(Serial(serial, request, error) && Same(serial, threaded), "early-return guard joins before actor access");
    Worker::Job retirement;
    Check(retirement.Start(worker, Request(100)), "retirement with admitted job");
    worker.Stop(); worker.Stop();
    Check(retirement.Wait().success, "stop drains job and preserves joined result");
    Worker::Job stopped;
    Check(!stopped.Start(worker, request), "retired worker rejects new work");
    Load(threaded); // No thread can retain this actor's old scratch.
    {
        Worker replacement(threaded);
        Worker::Job job;
        Check(job.Start(replacement, request), "reload gets a new exclusive worker");
        Check(job.Wait().success && Same(serial, threaded), "reload preserves output");
        auto invalid = request;
        invalid.rotationCount = invalid.rotations.size() + 1;
        Check(!job.Start(replacement, invalid), "invalid bounded request rejected before access");
    }
    SkinnedPbrActor empty;
    Worker failureWorker(empty);
    Worker::Job failure;
    Check(failure.Start(failureWorker, request), "failure job admitted");
    const auto failed = failure.Wait();
    Check(!failed.success && !failed.diagnostic.empty(), "pose failure returned without owner diagnostic mutation");
    // Same actor alternates lanes only after the previous owned ticket joins.
    // Cover serial -> worker -> serial retirement/recreation with actual bytes.
    SkinnedPbrActor switched;Load(switched);
    std::unique_ptr<Worker> switchedWorker;
    for(unsigned tick=0;tick<18;++tick) {
        const auto r=Request(200+tick);
        const bool useWorker=(tick/3)%2!=0;
        if(useWorker) {
            if(!switchedWorker)switchedWorker=std::make_unique<Worker>(switched);
            Worker::Job job;
            Check(job.Start(*switchedWorker,r),"mode switch admits one owned actor job");
            Check(job.Wait().success,"mode switch joins before actor read");
        } else {
            switchedWorker.reset();
            Check(Serial(switched,r,error),error.c_str());
        }
        Check(Serial(serial,r,error) && Same(serial,switched),"serial/worker switches preserve exact pose bytes and grounded bounds");
    }
    switchedWorker.reset();
    // The production companion now has authored turns; old idle/walk parity
    // alone does not certify the current accepted animation set.
    SkinnedPbrActor turnSerial,turnThreaded;
    const auto turnRoot=std::filesystem::path(HORDE_RT_SOURCE_DIR)/"assets/models/characters/runtime/kit-warden-v1";
    const auto turnBindings=horde::scene::CompanionTurnClipBindings();
    Check(turnSerial.Load(turnRoot,horde::scene::kCompanionTurnRuntimeFile,turnBindings,error),error.c_str());
    Check(turnThreaded.Load(turnRoot,horde::scene::kCompanionTurnRuntimeFile,turnBindings,error),error.c_str());
    Worker turnWorker(turnThreaded);
    for(const auto clip:{SkinnedClip::TurnLeft,SkinnedClip::TurnRight})
        for(const float fraction:{2.f/45.f,10.f/45.f,.5f,1.f})
            for(const float phase:{0.f,.2f,.5f,.8f,1.f}) {
                auto r=Request(400+unsigned(checks));
                r.clip=SkinnedClip::Idle;r.time=0;r.hasBlend=true;
                r.blend={clip,phase*turnSerial.Duration(clip),fraction};
                Worker::Job job;
                Check(job.Start(turnWorker,r),"current partial/directional turn request admitted");
                Check(Serial(turnSerial,r,error),error.c_str());
                const auto result=job.Wait();
                Check(result.success && result.identity==r.identity && Same(turnSerial,turnThreaded),
                    "current turn palette, vertices and grounded bounds match byte-for-byte after joining");
            }
    VerifyKitHistory(turnSerial);
    std::cout << checks << " actor worker contracts passed\n";
    return 0;
}
int Benchmark(bool threaded, unsigned samples, const std::filesystem::path& worldCandidate = {},
              const std::filesystem::path& kitCandidate = {})
{
    using namespace horde::vulkan::raytracing;
    using namespace horde::gameplay::animation;
    SkinnedPbrActor actor; Load(actor,kitCandidate);
    const auto root = std::filesystem::path(HORDE_RT_SOURCE_DIR);
    PlayerRenderSlot player;
    SkinnedMeshAsset viewmodel;
    std::string error;
    const auto worldPath = worldCandidate.empty()
        ? root / "assets/models/player/runtime/gothic-traveller-lod0.runtime.glb" : worldCandidate;
    Check(player.LoadAsset(worldPath.string(), error), error.c_str());
    Check(viewmodel.LoadClips((root / "assets/models/player/viewmodel/runtime/gothic-traveller-viewmodel.runtime.glb").string(),
        PlayerLocomotionClipSet(), error), error.c_str());
    std::unique_ptr<Worker> worker;
    if (threaded) worker = std::make_unique<Worker>(actor);
    std::vector<TexturedSkinnedRtVertex> viewVertices;
    std::vector<SkinnedPbrTangent> viewTangents;
    std::vector<std::uint64_t> critical, dispatch, join, actorWork, playerWork, worldWork, viewWork;
    std::uint64_t digest = 14695981039346656037ull;
    std::uint64_t viewDigest = 14695981039346656037ull;
    constexpr unsigned warmup = 30;
    for (unsigned tick = 0; tick < warmup + samples; ++tick)
    {
        auto request = Request(tick);
        PlayerAnimationSnapshot animation;
        animation.locomotionClip = PlayerLocomotionClip::Walk;
        animation.locomotionBlend = 1; animation.locomotionTime = float(tick) / 60;
        // Exact anatomical fixture targets used by the existing skin benchmark.
        for (auto* arm : {&animation.leftIk, &animation.rightIk})
        { arm->gripX = {{1,0,0}}; arm->gripY = {{0,1,0}}; arm->gripZ = {{0,0,1}}; }
        std::array<float, 3> center{};
        Check(player.ShoulderCenter(animation, center, error), error.c_str());
        for (unsigned axis = 0; axis < 3; ++axis)
            animation.leftIk.shoulder[axis] = animation.rightIk.shoulder[axis] = center[axis];
        animation.leftIk.shoulder[0] -= .36f; animation.rightIk.shoulder[0] += .36f;
        animation.leftIk.target = {{.16f,1.10f,.35f}}; animation.leftIk.pole = {{1,0,1}};
        animation.rightIk.target = {{-.16f,1.10f,.35f}}; animation.rightIk.pole = {{-1,0,1}};
        Worker::Job job;
        const auto begin = Clock::now();
        auto stage = begin;
        if (worker) Check(job.Start(*worker, request), "benchmark dispatch");
        else Check(Serial(actor, request, error), error.c_str());
        const auto dispatchNs = Ns(stage);
        stage = Clock::now();
        bool updated = false;
        Check(player.PreparePose(animation, tick + 1, PlayerCpuSkinCadence::Hz60, updated, error) && updated, error.c_str());
        const auto worldNs = Ns(stage);
        const auto viewStart = Clock::now();
        Check(viewmodel.SkinPlayerPoseUniqueTextured(player.SolvedPose(), viewVertices, viewTangents, error), error.c_str());
        const auto viewNs = Ns(viewStart);
        const auto playerNs = Ns(stage);
        stage = Clock::now();
        Worker::Result result;
        if (worker)
        {
            result = job.Wait();
            Check(result.success && result.identity == request.identity && result.generation == request.generation,
                "benchmark joined current identity");
        }
        const auto joinNs = Ns(stage), totalNs = Ns(begin);
        if (tick < warmup) continue;
        critical.push_back(totalNs); dispatch.push_back(dispatchNs); join.push_back(joinNs);
        actorWork.push_back(worker ? result.poseNanoseconds : dispatchNs); playerWork.push_back(playerNs);
        worldWork.push_back(worldNs); viewWork.push_back(viewNs);
        // Outside critical timer, identical verification cost in both modes.
        digest = Hash(digest, actor.Asset().vertices.data(), actor.Asset().vertices.size() * sizeof(StaticRtVertex));
        digest = Hash(digest, &actor.Asset().bounds, sizeof(actor.Asset().bounds));
        digest = Hash(digest, player.UniqueVertices().data(), player.UniqueVertices().size() * sizeof(TexturedSkinnedRtVertex));
        digest = Hash(digest, viewVertices.data(), viewVertices.size() * sizeof(TexturedSkinnedRtVertex));
        viewDigest = Hash(viewDigest, viewVertices.data(), viewVertices.size() * sizeof(TexturedSkinnedRtVertex));
        viewDigest = Hash(viewDigest, viewTangents.data(), viewTangents.size() * sizeof(SkinnedPbrTangent));
    }
    const auto array = [](const char* name, const auto& values)
    { std::cout << ",\"" << name << "\":["; for (std::size_t i=0;i<values.size();++i) { if(i)std::cout<<',';std::cout<<values[i]; } std::cout<<']'; };
    std::cout << "{\"mode\":\"" << (threaded ? "worker" : "serial") << "\",\"scope\":\"actual Kit pose plus player world/viewmodel CPU preparation; dispatch/join included; no upload/AS/GPU/frame\",\"samples\":"
        << samples << ",\"warmup\":" << warmup << ",\"worldVertices\":" << player.UniqueVertices().size()
        << ",\"kitVertices\":" << actor.Asset().vertices.size()
        << ",\"viewmodelVertices\":" << viewVertices.size() << ",\"outputFnv1a64\":\"" << std::hex << digest
        << "\",\"viewmodelFnv1a64\":\"" << viewDigest << std::dec << '"';
    array("criticalNs", critical); array("dispatchNs", dispatch); array("joinNs", join);
    array("actorPoseNs", actorWork); array("playerNs", playerWork);
    array("worldPrepareNs", worldWork); array("viewmodelSkinNs", viewWork); std::cout << "}\n";
    return 0;
}
}
int main(int argc, char** argv)
{
    if ((argc >= 3 && argc <= 5) && (std::string_view(argv[1]) == "serial" || std::string_view(argv[1]) == "worker"))
    {
        const auto samples = std::stoul(argv[2]);
        if (samples < 30 || samples > 300) return 2;
        // Explicit experimental file only; the runtime and default fixture keep
        // loading the admitted world asset. This does not select a worker.
        return Benchmark(std::string_view(argv[1]) == "worker", unsigned(samples),
            argc >= 4 ? std::filesystem::path(argv[3]) : std::filesystem::path{},
            argc == 5 ? std::filesystem::path(argv[4]) : std::filesystem::path{});
    }
    return Contracts();
}

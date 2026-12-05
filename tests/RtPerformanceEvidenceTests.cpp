#include "telemetry/RtPerformanceEvidence.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <locale>
#include <new>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#if defined(_MSC_VER)
#include <malloc.h>
#endif

namespace
{

std::uint64_t gAllocationCount = 0u;
bool gCountAllocations = false;

void CountAllocation()
{
    if (gCountAllocations)
    {
        ++gAllocationCount;
    }
}

void* Allocate(const std::size_t size)
{
    CountAllocation();
    if (void* value = std::malloc(std::max<std::size_t>(size, 1u)))
    {
        return value;
    }
    throw std::bad_alloc{};
}

void* AllocateNoThrow(const std::size_t size) noexcept
{
    try
    {
        return Allocate(size);
    }
    catch (...)
    {
        return nullptr;
    }
}

void* AllocateAligned(const std::size_t size, const std::size_t alignment)
{
    CountAllocation();
#if defined(_MSC_VER)
    if (void* value = _aligned_malloc(std::max<std::size_t>(size, 1u), alignment))
    {
        return value;
    }
#else
    void* value = nullptr;
    if (posix_memalign(&value, alignment, std::max<std::size_t>(size, 1u)) == 0)
    {
        return value;
    }
#endif
    throw std::bad_alloc{};
}

void* AllocateAlignedNoThrow(const std::size_t size, const std::size_t alignment) noexcept
{
    try
    {
        return AllocateAligned(size, alignment);
    }
    catch (...)
    {
        return nullptr;
    }
}

void FreeAligned(void* value) noexcept
{
#if defined(_MSC_VER)
    _aligned_free(value);
#else
    std::free(value);
#endif
}

} // namespace

void* operator new(const std::size_t size) { return Allocate(size); }
void* operator new[](const std::size_t size) { return Allocate(size); }
void* operator new(const std::size_t size, const std::nothrow_t&) noexcept
{
    return AllocateNoThrow(size);
}
void* operator new[](const std::size_t size, const std::nothrow_t&) noexcept
{
    return AllocateNoThrow(size);
}
void* operator new(const std::size_t size, const std::align_val_t alignment)
{
    return AllocateAligned(size, static_cast<std::size_t>(alignment));
}
void* operator new[](const std::size_t size, const std::align_val_t alignment)
{
    return AllocateAligned(size, static_cast<std::size_t>(alignment));
}
void* operator new(const std::size_t size,
                   const std::align_val_t alignment,
                   const std::nothrow_t&) noexcept
{
    return AllocateAlignedNoThrow(size, static_cast<std::size_t>(alignment));
}
void* operator new[](const std::size_t size,
                     const std::align_val_t alignment,
                     const std::nothrow_t&) noexcept
{
    return AllocateAlignedNoThrow(size, static_cast<std::size_t>(alignment));
}
void operator delete(void* value) noexcept { std::free(value); }
void operator delete[](void* value) noexcept { std::free(value); }
// Clang's builtin deallocation lookup rejects TU-local replacement sized
// deletes when libstdc++ instantiates its allocator. Let Clang's standard
// runtime sized-delete overloads forward to the matching unsized free path.
#if defined(__cpp_sized_deallocation) && !defined(__clang__)
void operator delete(void* value, const std::size_t) noexcept { std::free(value); }
void operator delete[](void* value, const std::size_t) noexcept { std::free(value); }
#endif
void operator delete(void* value, const std::nothrow_t&) noexcept { std::free(value); }
void operator delete[](void* value, const std::nothrow_t&) noexcept { std::free(value); }
void operator delete(void* value, const std::align_val_t) noexcept { FreeAligned(value); }
void operator delete[](void* value, const std::align_val_t) noexcept { FreeAligned(value); }
#if defined(__cpp_sized_deallocation) && !defined(__clang__)
void operator delete(void* value, const std::size_t, const std::align_val_t) noexcept
{
    FreeAligned(value);
}
void operator delete[](void* value, const std::size_t, const std::align_val_t) noexcept
{
    FreeAligned(value);
}
#endif
void operator delete(void* value, const std::align_val_t, const std::nothrow_t&) noexcept
{
    FreeAligned(value);
}
void operator delete[](void* value, const std::align_val_t, const std::nothrow_t&) noexcept
{
    FreeAligned(value);
}

namespace
{

using namespace horde::telemetry;

class GroupedNumberPunct final : public std::numpunct<char>
{
protected:
    [[nodiscard]] char do_thousands_sep() const override { return ','; }
    [[nodiscard]] std::string do_grouping() const override { return "\3"; }
};

class ScopedGlobalLocale final
{
public:
    explicit ScopedGlobalLocale(const std::locale& replacement)
        : previous_(std::locale())
    {
        std::locale::global(replacement);
    }

    ~ScopedGlobalLocale() { std::locale::global(previous_); }

    ScopedGlobalLocale(const ScopedGlobalLocale&) = delete;
    ScopedGlobalLocale& operator=(const ScopedGlobalLocale&) = delete;

private:
    std::locale previous_;
};

static_assert(kRtEvidenceSampleCapacity == 128u);
static_assert(kRtDielectricCounterCount == 41u);
static_assert(std::is_trivially_copyable_v<RtFixedText<65u>>);
static_assert(std::is_standard_layout_v<RtFixedText<65u>>);
static_assert(std::is_trivially_copyable_v<RtFrameToken>);
static_assert(std::is_standard_layout_v<RtFrameToken>);
static_assert(std::is_trivially_copyable_v<RtSubmittedFrameIdentity>);
static_assert(std::is_standard_layout_v<RtSubmittedFrameIdentity>);
static_assert(std::is_trivially_copyable_v<RtCompletedFrameIdentity>);
static_assert(std::is_standard_layout_v<RtCompletedFrameIdentity>);
static_assert(std::is_trivially_copyable_v<RtPipelineEvidenceIdentity>);
static_assert(std::is_standard_layout_v<RtPipelineEvidenceIdentity>);
static_assert(std::is_trivially_copyable_v<RtResourceInventory>);
static_assert(std::is_standard_layout_v<RtResourceInventory>);
static_assert(std::is_trivially_copyable_v<RtPlayerDiagnostics>);
static_assert(std::is_standard_layout_v<RtPlayerDiagnostics>);
static_assert(std::is_trivially_copyable_v<RtStageFrameSample>);
static_assert(std::is_standard_layout_v<RtStageFrameSample>);
static_assert(std::is_trivially_copyable_v<RtDiagnosticEvidence>);
static_assert(std::is_standard_layout_v<RtDiagnosticEvidence>);
static_assert(std::is_trivially_copyable_v<RtGpuTimingEvidence>);
static_assert(std::is_standard_layout_v<RtGpuTimingEvidence>);
static_assert(std::is_trivially_copyable_v<RtSceneFrameEvidence>);
static_assert(std::is_standard_layout_v<RtSceneFrameEvidence>);
static_assert(std::is_trivially_copyable_v<RtPerformanceEvidenceSnapshot>);
static_assert(std::is_standard_layout_v<RtPerformanceEvidenceSnapshot>);
static_assert(std::is_trivially_copyable_v<RtLifecyclePublishedState>);
static_assert(std::is_standard_layout_v<RtLifecyclePublishedState>);
static_assert(std::is_trivially_copyable_v<RtRecordedSceneEvidence>);
static_assert(std::is_standard_layout_v<RtRecordedSceneEvidence>);
static_assert(std::is_trivially_copyable_v<RtSubmittedStageSample>);
static_assert(std::is_standard_layout_v<RtSubmittedStageSample>);
static_assert(std::is_trivially_copyable_v<RtStageAccumulator>);
static_assert(std::is_standard_layout_v<RtStageAccumulator>);
static_assert(std::is_trivially_copyable_v<RtStageSampleCollectionCore>);
static_assert(std::is_standard_layout_v<RtStageSampleCollectionCore>);
static_assert(std::is_trivially_copyable_v<RtStageSampleCollector>);
static_assert(std::is_standard_layout_v<RtStageSampleCollector>);
static_assert(std::is_trivially_copyable_v<RtEvidenceLifecycle>);
static_assert(std::is_standard_layout_v<RtEvidenceLifecycle>);
static_assert(sizeof(RtFrameToken) <= 64u);
static_assert(sizeof(RtPerformanceEvidenceSnapshot) < 4096u);

struct TestContext
{
    int failures = 0;

    void Check(const bool condition, const std::string_view message)
    {
        if (!condition)
        {
            std::cerr << "FAIL: " << message << '\n';
            ++failures;
        }
    }
};

template <std::size_t Capacity>
void SetText(TestContext& context,
             RtFixedText<Capacity>& destination,
             const std::string_view value,
             const std::string_view label)
{
    context.Check(AssignRtFixedText(destination, value), label);
}

RtStageFrameSample MakeStageFrame(const std::uint64_t baseNanoseconds = 0u)
{
    RtStageFrameSample frame{};
    frame.status = RtSampleStatus::Valid;
    for (std::size_t index = 0u; index < kRtStageCount; ++index)
    {
        frame.values[index].durationNanoseconds = baseNanoseconds + index;
        frame.values[index].workInvocationCount = index == 0u ? 1u : 0u;
        frame.values[index].byteCount = index == RtStageIndex(RtStage::DynamicUpload) ? 64u : 0u;
        frame.values[index].operationCount = index == RtStageIndex(RtStage::DynamicUpload) ? 2u : 0u;
    }
    const RtStageValue& player = frame.values[RtStageIndex(RtStage::PlayerSkin)];
    const RtStageValue& character = frame.values[RtStageIndex(RtStage::CharacterSkin)];
    RtStageValue& total = frame.values[RtStageIndex(RtStage::Skin)];
    total.durationNanoseconds = player.durationNanoseconds + character.durationNanoseconds;
    total.workInvocationCount = player.workInvocationCount + character.workInvocationCount;
    total.byteCount = player.byteCount + character.byteCount;
    total.operationCount = player.operationCount + character.operationCount;
    return frame;
}

RtPipelineEvidenceIdentity MakePipelineIdentity(TestContext& context,
                                                const RtInstrumentationMode instrumentation,
                                                const RtMaterialStrategy strategy,
                                                const char sentinel)
{
    RtPipelineEvidenceIdentity identity{};
    identity.instrumentation = instrumentation;
    identity.dielectricQuality = RtDielectricQuality::High;
    identity.activeStrategy = strategy;
    identity.waterQuality = RtWaterQuality::High;
    SetText(context,
            identity.bundleKey,
            instrumentation == RtInstrumentationMode::Shipping
                ? "shipping_high_pair"
                : "diagnostic_high_pair",
            "bundle key must fit");
    SetText(context, identity.opaqueFast.key, "opaque_fast", "opaque key must fit");
    SetText(context, identity.genericDielectric.key, "generic_dielectric", "generic key must fit");
    const std::string opaqueHash(64u, sentinel);
    const std::string genericHash(64u, sentinel == 'a' ? 'b' : 'd');
    SetText(context, identity.opaqueFast.sha256, opaqueHash, "opaque hash must fit");
    SetText(context, identity.genericDielectric.sha256, genericHash, "generic hash must fit");
    identity.active = strategy == RtMaterialStrategy::OpaqueFast
        ? identity.opaqueFast
        : identity.genericDielectric;
    return identity;
}

RtSceneFrameEvidence MakeSceneEvidence(TestContext& context,
                                       const RtInstrumentationMode instrumentation,
                                       const RtMaterialStrategy strategy,
                                       const char sentinel,
                                       const std::uint64_t durationSentinel)
{
    RtSceneFrameEvidence evidence{};
    evidence.pipeline = MakePipelineIdentity(context, instrumentation, strategy, sentinel);
    evidence.resources.bufferCount = static_cast<std::uint32_t>(sentinel);
    evidence.resources.memoryAllocationCount = 3u;
    evidence.resources.bottomLevelAccelerationStructureCount = 9u;
    evidence.resources.topLevelAccelerationStructureCount = 1u;
    evidence.resources.tlasInstanceCount = 20u;
    evidence.resources.pipelineCount = 2u;
    evidence.resources.shaderBindingTableCount = 2u;
    evidence.resources.descriptorSetCount = 1u;
    evidence.resources.hostVisibleBytes = 4096u;
    evidence.resources.deviceLocalBytes = 8192u;
    evidence.player.skinCadenceHz = 60u;
    evidence.player.skinUpdateCount = durationSentinel;
    evidence.player.maximumSocketErrorMicrometres = durationSentinel + 10u;
    evidence.player.primaryPixelCountAvailable = true;
    evidence.player.primaryPixelCount = static_cast<std::uint32_t>(sentinel);
    evidence.player.primaryVisible = evidence.player.primaryPixelCount != 0u;
    evidence.stages = MakeStageFrame(durationSentinel);
    evidence.dispatch.sceneReady = true;
    evidence.dispatch.rtDispatchRecorded = true;
    evidence.dispatch.swapchainCopyRecorded = true;
    return evidence;
}

RtRecordedSceneEvidence MakeRecordedScene(const RtSceneFrameEvidence& evidence)
{
    RtRecordedSceneEvidence recorded{};
    recorded.dimensions = evidence.dimensions;
    recorded.pipeline = evidence.pipeline;
    recorded.resources = evidence.resources;
    recorded.shadowQuality = evidence.shadowQuality;
    recorded.fireQuality = evidence.fireQuality;
    recorded.fireLighting = evidence.fireLighting;
    recorded.actualUploadedMistEnabled = evidence.actualUploadedMistEnabled;
    recorded.actualUploadedDustQuality = evidence.actualUploadedDustQuality;
    recorded.player = evidence.player;
    recorded.player.primaryPixelCountAvailable = false;
    recorded.player.primaryPixelCount = 0u;
    recorded.player.primaryVisible = false;
    recorded.dispatch = evidence.dispatch;
    return recorded;
}

RtSubmittedStageSample MakeSubmittedStages(const RtSubmittedFrameIdentity& submitted,
                                           const RtStageFrameSample& stages)
{
    RtSubmittedStageSample sample{};
    sample.identity = submitted;
    sample.stages = stages;
    return sample;
}

RtDiagnosticEvidence MakeDiagnostic(const RtInstrumentationMode instrumentation,
                                    const RtSampleStatus status,
                                    const std::uint64_t submissionSerial,
                                    const std::uint64_t sentinel)
{
    RtDiagnosticEvidence diagnostic{};
    diagnostic.status = status;
    diagnostic.compiled = instrumentation == RtInstrumentationMode::Diagnostic;
    if (status == RtSampleStatus::Valid)
    {
        diagnostic.hasCounters = true;
        diagnostic.completedSubmissionSerial = submissionSerial;
        diagnostic.readCount = 1u;
        diagnostic.resetCount = 1u;
        for (std::size_t index = 0u; index < diagnostic.counters.size(); ++index)
        {
            diagnostic.counters[index] =
                static_cast<std::uint32_t>(sentinel + static_cast<std::uint64_t>(index));
        }
    }
    else if (status == RtSampleStatus::Error)
    {
        diagnostic.completedSubmissionSerial = submissionSerial;
        diagnostic.readCount = 1u;
        diagnostic.resetCount = 1u;
        (void)AssignRtFixedText(diagnostic.detail, "diagnostic-read-error");
    }
    return diagnostic;
}

RtGpuTimingEvidence MakeGpu(const RtSampleStatus status,
                            const std::uint64_t submissionSerial,
                            const std::uint64_t durationNanoseconds)
{
    RtGpuTimingEvidence gpu{};
    gpu.status = status;
    gpu.timestampValidBits = 64u;
    gpu.timestampPeriodPicoseconds = 1000u;
    if (status == RtSampleStatus::Valid)
    {
        gpu.hasDuration = true;
        gpu.durationNanoseconds = durationNanoseconds;
        gpu.completedSubmissionSerial = submissionSerial;
        gpu.sampleCount = 1u;
    }
    else if (status == RtSampleStatus::Error)
    {
        gpu.completedSubmissionSerial = submissionSerial;
        gpu.errorCount = 1u;
        (void)AssignRtFixedText(gpu.detail, "gpu-query-error");
    }
    return gpu;
}

RtPerformanceEvidenceSnapshot MakeSnapshot(TestContext& context,
                                           const RtInstrumentationMode instrumentation,
                                           const RtSampleStatus gpuStatus = RtSampleStatus::Disabled)
{
    RtPerformanceEvidenceSnapshot snapshot{};
    snapshot.schema = kRtPerformanceEvidenceSchema;
    snapshot.identity.submitted.frame.sceneEpoch = 11u;
    snapshot.identity.submitted.frame.measurementGeneration = 20u;
    snapshot.identity.submitted.frame.recordAttemptSerial = 1u;
    snapshot.identity.submitted.frame.recordSerial = 1u;
    snapshot.identity.submitted.frame.simulationTick = 101u;
    snapshot.identity.submitted.frame.frameSlot = 0u;
    snapshot.identity.submitted.submissionSerial = 1u;
    snapshot.identity.completionSerial = 1u;
    snapshot.scene = MakeSceneEvidence(
        context, instrumentation, RtMaterialStrategy::OpaqueFast, 'a', 0u);
    snapshot.dielectric = instrumentation == RtInstrumentationMode::Shipping
        ? MakeDiagnostic(instrumentation, RtSampleStatus::CompiledOut, 0u, 0u)
        : MakeDiagnostic(instrumentation, RtSampleStatus::Valid, 1u, 1u);
    snapshot.scene.player.primaryPixelCountAvailable =
        snapshot.dielectric.status == RtSampleStatus::Valid;
    snapshot.scene.player.primaryPixelCount =
        snapshot.scene.player.primaryPixelCountAvailable
            ? snapshot.dielectric.counters[kRtPrimaryPlayerPixelCounterIndex]
            : 0u;
    snapshot.scene.player.primaryVisible =
        snapshot.scene.player.primaryPixelCountAvailable &&
        snapshot.scene.player.primaryPixelCount != 0u;
    snapshot.gpu = MakeGpu(gpuStatus,
                           gpuStatus == RtSampleStatus::Valid || gpuStatus == RtSampleStatus::Error
                               ? 1u
                               : 0u,
                           0u);
    snapshot.presentation.outcome = RtPresentationOutcome::Presented;
    snapshot.presentation.lastSuccessfulPresentSubmissionSerial = 1u;
    snapshot.cpuBenchmarkEligible = true;
    snapshot.benchmarkEligible = true;
    return snapshot;
}

void TestExecutionModeEvidence(TestContext& context)
{
    auto compute = MakeSnapshot(context, RtInstrumentationMode::Shipping);
    compute.scene.pipeline.executionMode = RtExecutionMode::RayQueryCompute;
    std::string json;
    std::string text;
    RtEvidenceValidationError error{};
    context.Check(SerializeRtPerformanceEvidenceJson(compute, json, error) &&
                      json.find("\"executionBackend\":\"RayQueryCompute\"") != std::string::npos &&
                      SerializeRtPerformanceEvidenceText(compute, text, error) &&
                      text.find("RayQueryCompute") != std::string::npos,
                  "compute frame evidence must explicitly identify its real execution backend");
    compute.scene.pipeline.executionMode = static_cast<RtExecutionMode>(99);
    context.Check(!ValidateRtPerformanceEvidence(compute, error),
                  "unknown execution backend must not become plausible frame evidence");
}

bool SameBytes(const RtEvidenceLifecycle& left, const RtEvidenceLifecycle& right)
{
    return std::memcmp(&left, &right, sizeof(left)) == 0;
}

std::string ReadFile(const std::filesystem::path& path)
{
    std::ifstream input(path, std::ios::binary);
    std::ostringstream contents;
    contents << input.rdbuf();
    return contents.str();
}

void TestFixedTextAndEnums(TestContext& context)
{
    RtFixedText<8u> text{};
    context.Check(AssignRtFixedText(text, "seven"), "bounded text must accept a fitting value");
    const RtFixedText<8u> before = text;
    context.Check(!AssignRtFixedText(text, "12345678"),
                  "bounded text must reject a value without room for its terminator");
    context.Check(std::memcmp(&before, &text, sizeof(text)) == 0,
                  "bounded text overflow rejection must be transactional");
    context.Check(RtFixedTextView(text) == "seven", "bounded text must retain exact content");
    const std::string embeddedNull("ab\0cd", 5u);
    context.Check(!AssignRtFixedText(text, embeddedNull) &&
                      std::memcmp(&before, &text, sizeof(text)) == 0,
                  "bounded identity text must reject embedded nulls transactionally");

    context.Check(std::string_view(RtSampleStatusName(RtSampleStatus::NotReady)) == "not-ready",
                  "NotReady must have one canonical name");
    context.Check(std::string_view(RtSampleStatusName(RtSampleStatus::CompiledOut)) == "compiled-out",
                  "CompiledOut must have one canonical name");
    context.Check(std::string_view(RtPresentationOutcomeName(
                      RtPresentationOutcome::NotPresentedNeedsRecreate)) ==
                      "not-presented-needs-recreate",
                  "presentation outcomes must have canonical Vulkan-free names");
    context.Check(RtSampleAvailable(RtSampleStatus::Valid),
                  "only Valid status must project as available");
    context.Check(!RtSampleAvailable(RtSampleStatus::Pending),
                  "Pending must not project as available");
    context.Check(RtSampleStatusName(static_cast<RtSampleStatus>(255u)) == nullptr,
                  "unknown sample status must not acquire a plausible name");
}

void TestStageAccumulatorAndConversion(TestContext& context)
{
    constexpr std::array<RtStage, 13u> originalStageOrder{{
        RtStage::SimulationStep, RtStage::Skin, RtStage::PlayerSkin,
        RtStage::CharacterSkin, RtStage::DynamicUpload, RtStage::BlasRefitRecord,
        RtStage::TlasUpdateRecord, RtStage::TraceCopyRecord, RtStage::FrameFenceWait,
        RtStage::ImageAcquire, RtStage::QueueSubmit, RtStage::PresentCall,
        RtStage::WholeFrameCycle}};
    for (std::size_t index = 0u; index < originalStageOrder.size(); ++index)
        context.Check(RtStageIndex(originalStageOrder[index]) == index,
                      "appended pose-copy stage must preserve every existing count-array index");
    context.Check(RtStageIndex(RtStage::PoseCopy) == originalStageOrder.size() &&
                      RtStageIndex(RtStage::PlayerPose) == originalStageOrder.size() + 1u &&
                      std::string_view(RtStageMetricName(RtStage::PoseCopy)) == "poseCopyCpuMs",
                  "pose-copy metric must append one named stage after the original roster");
    constexpr std::array<RtStage,6> skinSubstages{{RtStage::PlayerPose,RtStage::PlayerVertices,
        RtStage::ViewmodelVertices,RtStage::CharacterAnimation,RtStage::CharacterVertices,RtStage::CharacterCopy}};
    for(std::size_t i=0;i<skinSubstages.size();++i)
        context.Check(RtStageIndex(skinSubstages[i])==14u+i && RtStageMetricName(skinSubstages[i])!=nullptr,
                      "skin substage names append without changing any saved count-array index");
    context.Check(kRtStageCount==20u,"appended skin attribution roster has exactly six new phases");
    std::uint64_t nanoseconds = 0u;
    context.Check(CheckedMillisecondsToNanoseconds(1.25, nanoseconds) &&
                      nanoseconds == 1'250'000u,
                  "finite injected milliseconds must convert to integer nanoseconds");
    context.Check(CheckedMillisecondsToNanoseconds(0.0, nanoseconds) && nanoseconds == 0u,
                  "measured zero must remain a valid integer zero");
    context.Check(!CheckedMillisecondsToNanoseconds(-0.01, nanoseconds),
                  "negative injected durations must be rejected");
    context.Check(!CheckedMillisecondsToNanoseconds(
                      std::numeric_limits<double>::quiet_NaN(), nanoseconds),
                  "NaN injected durations must be rejected");
    context.Check(!CheckedMillisecondsToNanoseconds(
                      std::numeric_limits<double>::infinity(), nanoseconds),
                  "infinite injected durations must be rejected");
    context.Check(!CheckedMillisecondsToNanoseconds(
                      std::numeric_limits<double>::max(), nanoseconds),
                  "out-of-range injected durations must be rejected");

    const double roundedExclusiveMilliseconds =
        std::ldexp(1.0, std::numeric_limits<std::uint64_t>::digits) / 1'000'000.0;
    const double adjacentAcceptedMilliseconds =
        std::nextafter(roundedExclusiveMilliseconds, 0.0);
    const double adjacentRejectedMilliseconds =
        std::nextafter(roundedExclusiveMilliseconds,
                       std::numeric_limits<double>::infinity());
    nanoseconds = 0x1234u;
#if defined(_MSC_VER)
    context.Check(!CheckedMillisecondsToNanoseconds(roundedExclusiveMilliseconds, nanoseconds) &&
                      nanoseconds == 0x1234u,
                  "MSVC conversion rounded to the exact 2^64 boundary must reject transactionally");
#endif
    context.Check(CheckedMillisecondsToNanoseconds(adjacentAcceptedMilliseconds, nanoseconds) &&
                      nanoseconds < std::numeric_limits<std::uint64_t>::max(),
                  "the adjacent representable duration below the exclusive boundary must convert");
    nanoseconds = 0x5678u;
    context.Check(!CheckedMillisecondsToNanoseconds(adjacentRejectedMilliseconds, nanoseconds) &&
                      nanoseconds == 0x5678u,
                  "the adjacent representable duration above the exclusive boundary must reject transactionally");

    RtStageAccumulator accumulator;
    context.Check(accumulator.Begin(), "first stage attempt must begin");
    context.Check(!accumulator.Begin(), "a second stage attempt cannot overwrite active scratch");
    context.Check(accumulator.Accumulate(RtStage::SimulationStep, 100u, 1u, 0u, 1u),
                  "first simulation contribution must accumulate");
    context.Check(accumulator.Accumulate(RtStage::SimulationStep, 200u, 2u, 0u, 1u),
                  "multiple simulation calls must accumulate in one submitted frame");
    context.Check(accumulator.Accumulate(RtStage::DynamicUpload, 400u, 2u, 4096u, 2u),
                  "upload timing and volume metadata must accumulate together");
    context.Check(accumulator.Accumulate(RtStage::PlayerSkin, 50u, 1u, 0u, 1u) &&
                      accumulator.Accumulate(RtStage::CharacterSkin, 70u, 2u, 0u, 2u),
                  "player and character skin contributions must accumulate independently");
    context.Check(accumulator.Accumulate(RtStage::PoseCopy, 20u, 1u, 1024u, 1u) &&
                      accumulator.Accumulate(RtStage::PoseCopy, 30u, 1u, 512u, 1u),
                  "world-body and viewmodel repacks must retain independent contributions");
    context.Check(!accumulator.Accumulate(RtStage::Skin, 999u, 1u, 0u, 1u),
                  "derived total skin timing must reject direct contributions that could double count");
    RtStageFrameSample committed{};
    context.Check(accumulator.Commit(committed), "finite stage scratch must commit");
    context.Check(committed.status == RtSampleStatus::Valid,
                  "finite committed stages must be Valid");
    const RtStageValue& simulation = committed.values[RtStageIndex(RtStage::SimulationStep)];
    context.Check(simulation.durationNanoseconds == 300u &&
                      simulation.workInvocationCount == 3u &&
                      simulation.operationCount == 2u,
                  "multiple simulation contributions must retain exact totals");
    const RtStageValue& upload = committed.values[RtStageIndex(RtStage::DynamicUpload)];
    context.Check(upload.durationNanoseconds == 400u && upload.byteCount == 4096u &&
                      upload.operationCount == 2u,
                  "dynamic upload scope must retain duration, bytes and operations");
    const RtStageValue& poseCopy = committed.values[RtStageIndex(RtStage::PoseCopy)];
    context.Check(poseCopy.durationNanoseconds == 50u &&
                      poseCopy.workInvocationCount == 2u && poseCopy.byteCount == 1536u &&
                      poseCopy.operationCount == 2u,
                  "pose repacks must count output bytes without changing skin or GPU upload totals");
    const RtStageValue& playerSkin = committed.values[RtStageIndex(RtStage::PlayerSkin)];
    const RtStageValue& characterSkin = committed.values[RtStageIndex(RtStage::CharacterSkin)];
    const RtStageValue& totalSkin = committed.values[RtStageIndex(RtStage::Skin)];
    context.Check(playerSkin.durationNanoseconds == 50u &&
                      characterSkin.durationNanoseconds == 70u &&
                      totalSkin.durationNanoseconds == 120u &&
                      totalSkin.workInvocationCount == 3u &&
                      totalSkin.operationCount == 3u,
                  "aggregate skin stage must exactly equal its player and character components");
    const RtStageValue& optional = committed.values[RtStageIndex(RtStage::BlasRefitRecord)];
    context.Check(optional.durationNanoseconds == 0u && optional.workInvocationCount == 0u,
                  "optional no-work stages must commit legitimate zero samples");

    const RtStageAggregateSet aggregates = accumulator.AggregatesByValue();
    for (const RtStageAggregate& aggregate : aggregates.values)
    {
        context.Check(aggregate.sampleCount == 1u,
                      "every successfully committed frame must add one denominator sample per stage");
    }
    context.Check(aggregates.values[RtStageIndex(RtStage::SimulationStep)].latestNanoseconds == 300u &&
                      aggregates.values[RtStageIndex(RtStage::SimulationStep)].sumNanoseconds == 300u &&
                      aggregates.values[RtStageIndex(RtStage::SimulationStep)].maxNanoseconds == 300u,
                  "stage aggregate latest/sum/max must be exact");

    context.Check(accumulator.Begin(),
                  "mid-frame generation fixture must begin with historical aggregates");
    context.Check(accumulator.Accumulate(RtStage::FrameFenceWait, 17u, 1u, 0u, 1u) &&
                      accumulator.Accumulate(RtStage::ImageAcquire, 23u, 1u, 0u, 1u),
                  "mid-frame generation fixture must retain already-observed host intervals");
    context.Check(!accumulator.ResetAggregates(),
                  "ordinary aggregate reset must keep rejecting active scratch");
    context.Check(accumulator.ResetAggregatesPreservingActive(),
                  "owned generation reset must clear history without discarding active scratch");
    RtStageFrameSample firstNewGeneration{};
    context.Check(accumulator.Commit(firstNewGeneration) &&
                      firstNewGeneration.values[RtStageIndex(RtStage::FrameFenceWait)]
                              .durationNanoseconds == 17u &&
                      firstNewGeneration.values[RtStageIndex(RtStage::ImageAcquire)]
                              .durationNanoseconds == 23u,
                  "the first new-generation sample must retain pre-event fence/acquire intervals");
    const RtStageAggregateSet newGenerationAggregates = accumulator.AggregatesByValue();
    context.Check(newGenerationAggregates.values[RtStageIndex(RtStage::FrameFenceWait)]
                              .sampleCount == 1u &&
                      newGenerationAggregates.values[RtStageIndex(RtStage::FrameFenceWait)]
                              .sumNanoseconds == 17u &&
                      newGenerationAggregates.values[RtStageIndex(RtStage::ImageAcquire)]
                              .sampleCount == 1u &&
                      newGenerationAggregates.values[RtStageIndex(RtStage::ImageAcquire)]
                              .sumNanoseconds == 23u,
                  "owned active reset must remove old history and commit current scratch as sample one");
    context.Check(accumulator.Begin() &&
                      accumulator.Accumulate(RtStage::FrameFenceWait, 999u, 1u, 0u, 1u) &&
                      accumulator.Abort(),
                  "a subsequent unhealthy observer attempt must remain abortable");
    const RtStageAggregateSet afterNewGenerationAbort = accumulator.AggregatesByValue();
    context.Check(std::memcmp(&newGenerationAggregates,
                              &afterNewGenerationAbort,
                              sizeof(newGenerationAggregates)) == 0,
                  "a subsequent aborted observer attempt must not commit invalid scratch");

    context.Check(accumulator.Begin(), "a new attempt must begin after commit");
    context.Check(accumulator.Accumulate(RtStage::TraceCopyRecord, 999u, 1u, 0u, 1u),
                  "aborted attempt may collect scratch");
    context.Check(accumulator.Abort(), "active attempt must abort");
    const RtStageAggregateSet afterAbort = accumulator.AggregatesByValue();
    context.Check(std::memcmp(&newGenerationAggregates, &afterAbort,
                              sizeof(newGenerationAggregates)) == 0,
                  "abort must discard scratch without changing aggregates");
    context.Check(accumulator.ResetAggregates(),
                  "idle accumulator must reset its lifetime aggregates");
    for (const RtStageAggregate& aggregate : accumulator.AggregatesByValue().values)
    {
        context.Check(aggregate.sampleCount == 0u && aggregate.sumNanoseconds == 0u &&
                          aggregate.statisticsValid && !aggregate.overflowed,
                      "aggregate reset must restore an empty valid denominator");
    }

    RtStageAggregate saturated{};
    saturated.sumNanoseconds = std::numeric_limits<std::uint64_t>::max();
    saturated.sampleCount = std::numeric_limits<std::uint64_t>::max();
    saturated.workInvocationCount = std::numeric_limits<std::uint64_t>::max();
    saturated.byteCount = std::numeric_limits<std::uint64_t>::max();
    saturated.operationCount = std::numeric_limits<std::uint64_t>::max();
    RtStageValue one{};
    one.durationNanoseconds = 1u;
    one.workInvocationCount = 1u;
    one.byteCount = 1u;
    one.operationCount = 1u;
    context.Check(!AccumulateCommittedStage(saturated, one),
                  "aggregate overflow must return failure instead of a plausible statistic");
    context.Check(saturated.sumNanoseconds == std::numeric_limits<std::uint64_t>::max() &&
                      saturated.sampleCount == std::numeric_limits<std::uint64_t>::max() &&
                      saturated.workInvocationCount == std::numeric_limits<std::uint64_t>::max() &&
                      saturated.byteCount == std::numeric_limits<std::uint64_t>::max() &&
                      saturated.operationCount == std::numeric_limits<std::uint64_t>::max() &&
                      saturated.overflowed && !saturated.statisticsValid,
                  "all aggregate fields must saturate and invalidate statistics on overflow");

    RtStageAccumulator overflowAccumulator;
    context.Check(overflowAccumulator.Begin(), "overflow fixture must begin");
    context.Check(overflowAccumulator.Accumulate(
                      RtStage::DynamicUpload,
                      std::numeric_limits<std::uint64_t>::max(),
                      std::numeric_limits<std::uint64_t>::max(),
                      std::numeric_limits<std::uint64_t>::max(),
                      std::numeric_limits<std::uint64_t>::max()),
                  "maximum first contribution is representable");
    context.Check(!overflowAccumulator.Accumulate(RtStage::DynamicUpload, 1u, 1u, 1u, 1u),
                  "scratch overflow must be explicit");
    RtStageFrameSample overflowFrame{};
    context.Check(!overflowAccumulator.Commit(overflowFrame) &&
                      overflowFrame.status == RtSampleStatus::Error &&
                      overflowFrame.values[RtStageIndex(RtStage::DynamicUpload)].overflowed,
                  "overflowing scratch must commit only as invalid evidence");
}

RtCompletedStageSample MakeCollectedSample(const std::uint64_t completionSerial,
                                           const std::uint64_t durationNanoseconds,
                                           const std::uint64_t sceneEpoch = 11u,
                                           const std::uint64_t generation = 20u)
{
    RtCompletedStageSample sample{};
    sample.identity.submitted.frame.sceneEpoch = sceneEpoch;
    sample.identity.submitted.frame.measurementGeneration = generation;
    sample.identity.submitted.frame.recordAttemptSerial = completionSerial;
    sample.identity.submitted.frame.recordSerial = completionSerial;
    sample.identity.submitted.frame.simulationTick = 100u + completionSerial;
    sample.identity.submitted.frame.frameSlot = 0u;
    sample.identity.submitted.submissionSerial = completionSerial;
    sample.identity.completionSerial = completionSerial;
    sample.stages = MakeStageFrame(durationNanoseconds);
    sample.benchmarkEligible = true;
    return sample;
}

bool SameStageStatistics(const RtStageStatistics& left,
                         const RtStageStatistics& right)
{
    return left.valid == right.valid &&
           left.sampleCount == right.sampleCount &&
           left.meanMilliseconds == right.meanMilliseconds &&
           left.medianMilliseconds == right.medianMilliseconds &&
           left.p90Milliseconds == right.p90Milliseconds &&
           left.p95Milliseconds == right.p95Milliseconds &&
           left.slowestOnePercentMeanMilliseconds ==
               right.slowestOnePercentMeanMilliseconds &&
           left.onePercentLowFps == right.onePercentLowFps;
}

void TestSharedDurationStatistics(TestContext& context)
{
    std::array<std::uint64_t, 5u> oddDurations{{
        9'000'000u, 1'000'000u, 5'000'000u, 3'000'000u, 7'000'000u}};
    RtStageStatistics odd{};
    context.Check(ComputeRtDurationStatistics(oddDurations, odd),
                  "shared duration statistics must accept caller-owned writable scratch");
    context.Check(odd.valid && odd.sampleCount == 5u &&
                      std::abs(odd.meanMilliseconds - 5.0) < 1.0e-12 &&
                      std::abs(odd.medianMilliseconds - 5.0) < 1.0e-12 &&
                      std::abs(odd.p90Milliseconds - 9.0) < 1.0e-12 &&
                      std::abs(odd.p95Milliseconds - 9.0) < 1.0e-12 &&
                      std::abs(odd.slowestOnePercentMeanMilliseconds - 9.0) < 1.0e-12 &&
                      std::abs(odd.onePercentLowFps - (1'000.0 / 9.0)) < 1.0e-12,
                  "shared duration statistics must preserve odd median, nearest ranks and slow-tail FPS");

    std::array<std::uint64_t, 200u> slowTail{};
    slowTail.fill(10'000'000u);
    slowTail[198u] = 20'000'000u;
    slowTail[199u] = 100'000'000u;
    RtStageStatistics slowTailStatistics{};
    context.Check(ComputeRtDurationStatistics(slowTail, slowTailStatistics) &&
                      std::abs(slowTailStatistics.meanMilliseconds - 10.5) < 1.0e-12 &&
                      std::abs(slowTailStatistics.medianMilliseconds - 10.0) < 1.0e-12 &&
                      std::abs(slowTailStatistics.p90Milliseconds - 10.0) < 1.0e-12 &&
                      std::abs(slowTailStatistics.p95Milliseconds - 10.0) < 1.0e-12 &&
                      std::abs(slowTailStatistics.slowestOnePercentMeanMilliseconds - 60.0) <
                          1.0e-12 &&
                      std::abs(slowTailStatistics.onePercentLowFps - (50.0 / 3.0)) < 1.0e-12 &&
                      std::abs(slowTailStatistics.onePercentLowFps - 100.0) > 1.0,
                  "one-percent low must use the mean of the slowest ceil one percent, not inverse P99");

    RtStageStatistics empty{true, 7u, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0};
    context.Check(!ComputeRtDurationStatistics({}, empty) && !empty.valid &&
                      empty.sampleCount == 0u,
                  "empty shared duration scratch must fail without stale statistics");
}

void TestExternalStageSampleCollectionCore(TestContext& context)
{
    constexpr std::size_t routeSampleCount = 1'838u;
    std::vector<RtCompletedStageSample> routeStorage(routeSampleCount);
    std::vector<std::uint64_t> routeScratch(routeSampleCount);
    RtStageSampleCollectionCore route;

    gAllocationCount = 0u;
    gCountAllocations = true;
    bool routeAccepted = route.Start(routeStorage, 31u, 41u);
    for (std::uint64_t serial = 1u; serial <= routeSampleCount; ++serial)
    {
        routeAccepted = route.Append(
            routeStorage,
            MakeCollectedSample(serial,
                                (8u + serial % 17u) * 1'000'000u,
                                31u,
                                41u)) && routeAccepted;
    }
    RtStageStatistics insufficient{true, 99u, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0};
    const bool insufficientRejected = !route.Statistics(
        routeStorage,
        RtStage::SimulationStep,
        std::span<std::uint64_t>{routeScratch}.first(routeSampleCount - 1u),
        insufficient);
    RtStageStatistics routeStatistics{};
    const bool routeStatisticsAccepted = route.Statistics(
        routeStorage, RtStage::SimulationStep, routeScratch, routeStatistics);
    gCountAllocations = false;

    context.Check(routeAccepted && route.Size() == routeSampleCount &&
                      route.CompleteReportEligible(),
                  "external core must retain the actual 1838-frame measured route without truncation");
    context.Check(insufficientRejected && !insufficient.valid &&
                      insufficient.sampleCount == 0u && route.CompleteReportEligible(),
                  "external core must reject insufficient caller scratch without corrupting a valid run");
    context.Check(routeStatisticsAccepted && routeStatistics.valid &&
                      routeStatistics.sampleCount == routeSampleCount,
                  "external core must calculate statistics over every retained route sample");
    context.Check(gAllocationCount == 0u,
                  "external core Start, Append and Statistics must allocate zero bytes");

    std::array<RtCompletedStageSample, 20u> externalStorage{};
    std::array<std::uint64_t, 20u> externalScratch{};
    RtStageSampleCollectionCore external;
    RtStageSampleCollector fixed;
    bool matchingCollectors = external.Start(externalStorage, 51u, 61u) &&
                              fixed.Start(51u, 61u);
    for (std::uint64_t milliseconds = 1u; milliseconds <= 19u; ++milliseconds)
    {
        const RtCompletedStageSample sample = MakeCollectedSample(
            milliseconds, milliseconds * 1'000'000u, 51u, 61u);
        matchingCollectors = external.Append(externalStorage, sample) &&
                             fixed.Append(sample) && matchingCollectors;
    }
    const RtCompletedStageSample outlier = MakeCollectedSample(
        20u, 100'000'000u, 51u, 61u);
    matchingCollectors = external.Append(externalStorage, outlier) &&
                         fixed.Append(outlier) && matchingCollectors;
    RtStageStatistics externalStatistics{};
    RtStageStatistics fixedStatistics{};
    matchingCollectors = external.Statistics(
                             externalStorage,
                             RtStage::SimulationStep,
                             externalScratch,
                             externalStatistics) &&
                         fixed.Statistics(RtStage::SimulationStep, fixedStatistics) &&
                         matchingCollectors;
    context.Check(matchingCollectors &&
                      SameStageStatistics(externalStatistics, fixedStatistics),
                  "fixed and external collectors must share exact identity and statistics behavior");

    constexpr std::size_t maximumLapSamples = 4'000u;
    std::vector<RtCompletedStageSample> maximumStorage(maximumLapSamples);
    std::vector<std::uint64_t> maximumScratch(maximumLapSamples);
    RtStageSampleCollectionCore maximum;
    bool maximumAccepted = maximum.Start(maximumStorage, 71u, 81u);
    for (std::uint64_t serial = 1u; serial <= maximumLapSamples; ++serial)
    {
        maximumAccepted = maximum.Append(
            maximumStorage,
            MakeCollectedSample(serial, serial * 1'000u, 71u, 81u)) &&
                          maximumAccepted;
    }
    RtStageStatistics maximumStatistics{};
    maximumAccepted = maximum.Statistics(
                          maximumStorage,
                          RtStage::SimulationStep,
                          maximumScratch,
                          maximumStatistics) &&
                      maximumAccepted;
    context.Check(maximumAccepted && maximumStatistics.sampleCount == maximumLapSamples &&
                      maximumStorage.back().identity.completionSerial == maximumLapSamples,
                  "external core must retain and report every sample at exact 4000-frame capacity");
    const RtCompletedStageSample overflow = MakeCollectedSample(
        maximumLapSamples + 1u, 99'000u, 71u, 81u);
    context.Check(!maximum.Append(maximumStorage, overflow) &&
                      maximum.Size() == maximumLapSamples &&
                      maximum.OverflowCount() == 1u && maximum.InvalidRun() &&
                      maximumStorage.back().identity.completionSerial == maximumLapSamples,
                  "sample after exact external capacity must be rejected and invalidate without truncation");

    std::array<RtCompletedStageSample, 2u> identityStorage{};
    RtStageSampleCollectionCore identity;
    context.Check(identity.Start(identityStorage, 91u, 101u) &&
                      identity.Append(
                          identityStorage,
                          MakeCollectedSample(1u, 1'000'000u, 91u, 101u)),
                  "external identity fixture must accept its first exact sample");
    context.Check(!identity.Append(
                      identityStorage,
                      MakeCollectedSample(2u, 2'000'000u, 92u, 101u)) &&
                      identity.Size() == 1u && identity.IdentityRejectCount() == 1u &&
                      identity.InvalidRun(),
                  "external core must reject mismatched identity and preserve retained samples");

    RtStageSampleCollector movable;
    context.Check(movable.Start(111u, 121u) &&
                      movable.Append(MakeCollectedSample(1u, 1'000'000u, 111u, 121u)) &&
                      movable.Append(MakeCollectedSample(2u, 3'000'000u, 111u, 121u)),
                  "movable fixed collector fixture must contain valid samples");
    RtStageSampleCollector moved = std::move(movable);
    context.Check(movable.Start(211u, 221u),
                  "moved-from fixed collector must be independently restartable");
    RtStageStatistics movedStatistics{};
    context.Check(moved.Append(MakeCollectedSample(3u, 5'000'000u, 111u, 121u)) &&
                      moved.Statistics(RtStage::SimulationStep, movedStatistics) &&
                      movedStatistics.sampleCount == 3u &&
                      std::abs(movedStatistics.medianMilliseconds - 3.0) < 1.0e-12,
                  "moved fixed collector must address its own storage and remain valid");
}

void TestBoundedCollector(TestContext& context)
{
    RtStageSampleCollector collector;
    context.Check(collector.Start(11u, 20u), "collector must start for a non-zero identity");
    for (std::uint64_t milliseconds = 1u; milliseconds <= 19u; ++milliseconds)
    {
        context.Check(collector.Append(MakeCollectedSample(milliseconds, milliseconds * 1'000'000u)),
                      "ordered matching stage sample must append");
    }
    context.Check(collector.Append(MakeCollectedSample(20u, 100'000'000u)),
                  "skewed twentieth sample must append");
    RtStageStatistics statistics{};
    context.Check(collector.Statistics(RtStage::SimulationStep, statistics),
                  "valid bounded samples must produce statistics");
    context.Check(statistics.valid && statistics.sampleCount == 20u,
                  "statistics must retain the exact bounded denominator");
    context.Check(std::abs(statistics.meanMilliseconds - 14.5) < 1.0e-12,
                  "mean must include every sample");
    context.Check(std::abs(statistics.medianMilliseconds - 10.5) < 1.0e-12,
                  "even median must use the midpoint of the two central samples");
    context.Check(std::abs(statistics.p90Milliseconds - 18.0) < 1.0e-12,
                  "P90 must use sorted nearest-rank ceil(p*N)-1");
    context.Check(std::abs(statistics.p95Milliseconds - 19.0) < 1.0e-12,
                  "P95 continuity must use sorted nearest rank");
    context.Check(std::abs(statistics.onePercentLowFps - 10.0) < 1.0e-12,
                  "one-percent low must average the slowest ceil(1%*N) samples");

    RtStageSampleCollector serialCollector;
    context.Check(serialCollector.Start(11u, 20u) &&
                      serialCollector.Append(MakeCollectedSample(1u, 1'000'000u)),
                  "serial-rejection collector must accept its first complete identity");
    RtCompletedStageSample duplicateSubmission = MakeCollectedSample(2u, 2'000'000u);
    duplicateSubmission.identity.submitted.submissionSerial = 1u;
    context.Check(!serialCollector.Append(duplicateSubmission) &&
                      serialCollector.Size() == 1u && serialCollector.InvalidRun(),
                  "collector must reject a duplicate submitted identity even with a new completion");

    RtStageSampleCollector malformedCollector;
    context.Check(malformedCollector.Start(11u, 20u),
                  "malformed-stage collector must start");
    RtCompletedStageSample malformedStages = MakeCollectedSample(1u, 1'000'000u);
    ++malformedStages.stages.values[RtStageIndex(RtStage::Skin)].durationNanoseconds;
    context.Check(!malformedCollector.Append(malformedStages) &&
                      malformedCollector.Size() == 0u && malformedCollector.InvalidRun(),
                  "collector must reject a stage sample that violates the shared stage contract");

    const std::size_t retainedCount = collector.Size();
    RtCompletedStageSample mismatched = MakeCollectedSample(21u, 21'000'000u, 12u, 20u);
    context.Check(!collector.Append(mismatched), "collector must reject a stale/mismatched epoch");
    context.Check(collector.Size() == retainedCount && collector.InvalidRun() &&
                      collector.IdentityRejectCount() == 1u,
                  "identity rejection must preserve samples and explicitly invalidate the run");
    context.Check(!collector.Statistics(RtStage::SimulationStep, statistics),
                  "an identity-invalid run must not emit complete statistics");

    context.Check(collector.Start(11u, 21u), "collector restart must clear prior invalid state");
    for (std::size_t index = 0u; index < kRtEvidenceSampleCapacity; ++index)
    {
        context.Check(collector.Append(MakeCollectedSample(
                          index + 1u, index, 11u, 21u)),
                      "collector must retain every sample through its fixed capacity");
    }
    const RtCompletedStageSample overflow = MakeCollectedSample(
        kRtEvidenceSampleCapacity + 1u, 999u, 11u, 21u);
    context.Check(!collector.Append(overflow), "capacity overflow must return failure");
    context.Check(collector.Size() == kRtEvidenceSampleCapacity &&
                      collector.OverflowCount() == 1u && collector.InvalidRun(),
                  "capacity overflow must retain the first set and invalidate the run");
}

void TestLifecycleAssociationAndTransactions(TestContext& context)
{
    RtEvidenceLifecycle lifecycle;
    RtLifecycleSeeds seeds{};
    seeds.sceneEpoch = 10u;
    seeds.measurementGeneration = 20u;
    RtLifecycleResetEffects effects{};
    context.Check(lifecycle.Initialise(
                      seeds, 2u, RtSampleStatus::Pending, RtSampleStatus::Disabled, effects),
                  "lifecycle must initialise from preserved non-zero seeds");
    context.Check(effects.epochChanged && effects.pendingSubmissionsInvalidated &&
                      effects.collectorInvalidated && effects.nextSampleEligible,
                  "initialise must implement the binding reset table");
    const RtLifecyclePublishedState initial = lifecycle.PublishedStateByValue();
    context.Check(initial.sceneEpoch == 11u && initial.measurementGeneration == 20u &&
                      initial.diagnosticStatus == RtSampleStatus::Pending &&
                      initial.gpuStatus == RtSampleStatus::Disabled && initial.running &&
                      !initial.presented && !initial.hasCompletedEvidence,
                  "first frame must publish Pending/no stale completed evidence");

    RtFrameToken attemptA{};
    context.Check(lifecycle.BeginRecord(0u, 101u, attemptA), "record A must begin");
    context.Check(attemptA.recordAttemptSerial == 1u && attemptA.recordSerial == 0u,
                  "Begin must allocate a unique attempt but no successful-record serial");
    RtSceneFrameEvidence sceneA = MakeSceneEvidence(
        context, RtInstrumentationMode::Diagnostic, RtMaterialStrategy::OpaqueFast, 'a', 1'000u);
    sceneA.shadowQuality = RtShadowQualityEvidence{RtShadowMode::Lower, 1u, 1u, 0u};
    sceneA.fireQuality = RtFireQualityEvidence{RtFireQuality::Low, 2u, 1u};
    sceneA.actualUploadedMistEnabled = true;
    sceneA.actualUploadedDustQuality = horde::graphics::DustQuality::Low;
    sceneA.dimensions = RtFrameDimensionsEvidence{640,360,1280,720,0,640.0f/360,false,true};
    sceneA.fireLighting = RtFireLightingEvidence{};
    sceneA.fireLighting->count = 2u;
    sceneA.fireLighting->emitters[0] = {3u, {{-32.5f, 0.85f, -16.5f, 0.5f}}, {{1.0f, 0.5f, 0.25f, 0.5f}}};
    sceneA.fireLighting->emitters[1] = {4u, {{-31.5f, 0.85f, -13.5f, 0.75f}}, {{1.0f, 0.5f, 0.25f, 0.75f}}};
    RtFrameToken recordedA{};
    context.Check(lifecycle.FinishRecord(attemptA, MakeRecordedScene(sceneA), recordedA),
                  "record A must finish");
    context.Check(recordedA.recordSerial == 1u,
                  "successful recording must allocate a distinct monotonic identity");
    RtSubmittedFrameIdentity submittedA{};
    context.Check(lifecycle.Submit(recordedA, submittedA), "record A must submit");
    context.Check(submittedA.submissionSerial == 1u,
                  "successful submission must allocate a monotonic submission identity");
    context.Check(lifecycle.AttachPresentation(submittedA, RtPresentationOutcome::Presented),
                  "record A must attach its exact present result");

    RtFrameToken attemptB{};
    context.Check(lifecycle.BeginRecord(1u, 202u, attemptB),
                  "record B may begin in another fixed slot while A awaits completion");
    RtSceneFrameEvidence sceneB = MakeSceneEvidence(
        context, RtInstrumentationMode::Diagnostic, RtMaterialStrategy::GenericDielectric, 'c', 2'000u);
    sceneB.shadowQuality = RtShadowQualityEvidence{RtShadowMode::Higher, 4u, 2u, 0u};
    sceneB.fireQuality = RtFireQualityEvidence{RtFireQuality::High, 10u, 2u};
    sceneB.actualUploadedMistEnabled = false;
    sceneB.actualUploadedDustQuality = horde::graphics::DustQuality::Standard;
    sceneB.dimensions = RtFrameDimensionsEvidence{720,1280,720,1280,1,1280.0f/720,false,false};
    sceneB.fireLighting = RtFireLightingEvidence{}; // actual empty upload, not legacy absence
    RtFrameToken recordedB{};
    context.Check(lifecycle.FinishRecord(attemptB, MakeRecordedScene(sceneB), recordedB),
                  "record B must finish");

    RtSubmittedStageSample mismatchedStages = MakeSubmittedStages(submittedA, sceneB.stages);
    mismatchedStages.identity.frame.recordAttemptSerial = recordedB.recordAttemptSerial;
    mismatchedStages.identity.frame.recordSerial = recordedB.recordSerial;
    const RtEvidenceLifecycle beforeMismatchedStages = lifecycle;
    RtPerformanceEvidenceSnapshot rejectedMismatchedStages{};
    context.Check(!lifecycle.CompleteFence(
                      submittedA,
                      mismatchedStages,
                      MakeDiagnostic(RtInstrumentationMode::Diagnostic,
                                     RtSampleStatus::Valid,
                                     submittedA.submissionSerial,
                                     1u),
                      MakeGpu(RtSampleStatus::Valid, submittedA.submissionSerial, 11'000'000u),
                      rejectedMismatchedStages) &&
                      SameBytes(beforeMismatchedStages, lifecycle),
                  "stage evidence tagged with record B must not join completed record A");

    RtPerformanceEvidenceSnapshot completedA{};
    context.Check(lifecycle.CompleteFence(
                      submittedA,
                      MakeSubmittedStages(submittedA, sceneA.stages),
                      MakeDiagnostic(RtInstrumentationMode::Diagnostic,
                                     RtSampleStatus::Valid,
                                     submittedA.submissionSerial,
                                     1u),
                      MakeGpu(RtSampleStatus::Valid, submittedA.submissionSerial, 11'000'000u),
                      completedA),
                  "matching completed fence must publish record A");
    context.Check(completedA.identity.submitted.frame.simulationTick == 101u &&
                      completedA.identity.submitted.frame.recordAttemptSerial == 1u &&
                      completedA.identity.submitted.submissionSerial == 1u &&
                      completedA.scene.pipeline.activeStrategy == RtMaterialStrategy::OpaqueFast &&
                      completedA.scene.resources.bufferCount == static_cast<std::uint32_t>('a') &&
                      completedA.scene.player.skinUpdateCount == 1'000u &&
                      completedA.scene.player.primaryPixelCountAvailable &&
                      completedA.scene.player.primaryPixelCount == 39u &&
                      completedA.scene.player.primaryVisible &&
                      completedA.scene.stages.values[0].durationNanoseconds == 1'000u &&
                      completedA.dielectric.counters[0] == 1u &&
                      completedA.gpu.durationNanoseconds == 11'000'000u,
                  "completed A must contain only A identity, scene, diagnostic and GPU sentinels");
    context.Check(completedA.scene.shadowQuality == sceneA.shadowQuality &&
                      completedA.scene.fireQuality == sceneA.fireQuality &&
                      completedA.scene.actualUploadedMistEnabled == sceneA.actualUploadedMistEnabled &&
                      completedA.scene.actualUploadedDustQuality == sceneA.actualUploadedDustQuality &&
                      completedA.scene.actualUploadedMistEnabled != sceneB.actualUploadedMistEnabled &&
                      completedA.scene.fireLighting == sceneA.fireLighting &&
                      completedA.scene.fireLighting != sceneB.fireLighting &&
                      completedA.scene.shadowQuality != sceneB.shadowQuality &&
                      completedA.scene.fireQuality != sceneB.fireQuality,
                  "record B uploaded quality must not contaminate A owning completion");
    context.Check(completedA.scene.dimensions == sceneA.dimensions && completedA.scene.dimensions != sceneB.dimensions,
                  "later recording cannot replace completed A's submitted dimensions/aspect/DRS tuple");
    context.Check(completedA.scene.pipeline.activeStrategy != sceneB.pipeline.activeStrategy &&
                      completedA.scene.resources.bufferCount != sceneB.resources.bufferCount &&
                      completedA.scene.player.primaryPixelCount != sceneB.player.primaryPixelCount &&
                      completedA.scene.stages.values[0].durationNanoseconds !=
                          sceneB.stages.values[0].durationNanoseconds,
                  "record B sentinels must not leak into completed A");
    const RtPerformanceEvidenceSnapshot stableA = lifecycle.CompletedEvidenceByValue();
    context.Check(std::memcmp(&completedA, &stableA, sizeof(completedA)) == 0,
                  "owner-thread publication must return a stable completed value copy");

    RtSubmittedFrameIdentity submittedB{};
    context.Check(lifecycle.Submit(recordedB, submittedB), "record B must submit after A completes");
    RtEvidenceLifecycle beforeInvalid = lifecycle;
    RtSubmittedFrameIdentity stale = submittedB;
    ++stale.frame.sceneEpoch;
    context.Check(!lifecycle.AttachPresentation(stale, RtPresentationOutcome::Presented) &&
                      SameBytes(beforeInvalid, lifecycle),
                  "stale epoch rejection must leave lifecycle bytes unchanged");
    beforeInvalid = lifecycle;
    stale = submittedB;
    stale.frame.frameSlot = 3u;
    context.Check(!lifecycle.AttachPresentation(stale, RtPresentationOutcome::Presented) &&
                      SameBytes(beforeInvalid, lifecycle),
                  "wrong-slot rejection must leave lifecycle bytes unchanged");
    context.Check(lifecycle.AttachPresentation(submittedB, RtPresentationOutcome::Failed),
                  "failed present remains an explicit outcome on its submitted token");
    beforeInvalid = lifecycle;
    context.Check(!lifecycle.AttachPresentation(submittedB, RtPresentationOutcome::Presented) &&
                      SameBytes(beforeInvalid, lifecycle),
                  "duplicate present attachment must be transactionally rejected");
    RtLifecyclePublishedState dustPublication{};
    dustPublication.running=true;dustPublication.presented=true;dustPublication.hasCompletedEvidence=true;
    dustPublication.sceneEpoch=submittedA.frame.sceneEpoch;
    dustPublication.measurementGeneration=submittedA.frame.measurementGeneration;
    dustPublication.completedEvidence=completedA;
    dustPublication.completedEvidence.presentation.outcome=RtPresentationOutcome::Presented;
    dustPublication.completedEvidence.presentation.lastSuccessfulPresentSubmissionSerial=submittedA.submissionSerial;
    context.Check(CurrentCompletedDustQuality(dustPublication)==horde::graphics::DustQuality::Low,
        "Dust ACK is owned by the completed and presented A submission");
    auto staleDust=dustPublication;++staleDust.sceneEpoch;
    context.Check(!CurrentCompletedDustQuality(staleDust),"stale scene cannot ACK Dust");
    staleDust=dustPublication;staleDust.completedEvidence.identity.completionSerial=0;
    context.Check(!CurrentCompletedDustQuality(staleDust),"uncompleted upload cannot ACK Dust");
    staleDust=dustPublication;staleDust.completedEvidence.scene.actualUploadedDustQuality=static_cast<horde::graphics::DustQuality>(3);
    context.Check(!CurrentCompletedDustQuality(staleDust),"invalid owning Dust enum rejected");
    RtPerformanceEvidenceSnapshot completedB{};
    context.Check(lifecycle.CompleteFence(
                      submittedB,
                      MakeSubmittedStages(submittedB, sceneB.stages),
                      MakeDiagnostic(RtInstrumentationMode::Diagnostic,
                                     RtSampleStatus::Valid,
                                     submittedB.submissionSerial,
                                     2u),
                      MakeGpu(RtSampleStatus::Disabled, 0u, 0u),
                      completedB),
                  "failed-present submission may still publish matching completed diagnostics");
    context.Check(completedB.presentation.outcome == RtPresentationOutcome::Failed &&
                      completedB.scene.actualUploadedMistEnabled == sceneB.actualUploadedMistEnabled &&
                      completedB.scene.actualUploadedDustQuality == sceneB.actualUploadedDustQuality &&
                      completedB.scene.fireLighting == sceneB.fireLighting &&
                      !completedB.benchmarkEligible &&
                      completedB.presentation.lastSuccessfulPresentSubmissionSerial ==
                          submittedA.submissionSerial,
                  "failed present must not advance success identity or enter benchmark samples");
    beforeInvalid = lifecycle;
    context.Check(!lifecycle.CompleteFence(
                      submittedB,
                      MakeSubmittedStages(submittedB, sceneB.stages),
                      MakeDiagnostic(RtInstrumentationMode::Diagnostic,
                                     RtSampleStatus::Valid,
                                     submittedB.submissionSerial,
                                     2u),
                      MakeGpu(RtSampleStatus::Disabled, 0u, 0u),
                      completedB) &&
                      SameBytes(beforeInvalid, lifecycle),
                  "duplicate fence completion must be transactionally rejected");

    RtFrameToken abortedAttempt{};
    context.Check(lifecycle.BeginRecord(0u, 303u, abortedAttempt),
                  "aborted record fixture must begin");
    context.Check(lifecycle.AbortRecord(abortedAttempt), "active record must abort");
    RtFrameToken nextAttempt{};
    context.Check(lifecycle.BeginRecord(0u, 304u, nextAttempt) &&
                      nextAttempt.recordAttemptSerial > abortedAttempt.recordAttemptSerial,
                  "aborted attempt serial must be consumed and never reused");
    RtFrameToken recordedForFailedSubmit{};
    context.Check(lifecycle.FinishRecord(nextAttempt, MakeRecordedScene(sceneA),
                                         recordedForFailedSubmit),
                  "failed-submit fixture must finish recording");
    const std::uint64_t submissionBeforeFailure = lifecycle.SeedsByValue().submissionSerial;
    context.Check(lifecycle.FailSubmit(recordedForFailedSubmit),
                  "explicit failed submit must release the recorded slot");
    context.Check(lifecycle.SeedsByValue().submissionSerial == submissionBeforeFailure,
                  "failed submit must not allocate or advance a successful submission identity");

    RtFrameToken shutdownAttempt{};
    RtFrameToken shutdownRecorded{};
    RtSubmittedFrameIdentity shutdownSubmitted{};
    context.Check(lifecycle.BeginRecord(0u, 404u, shutdownAttempt) &&
                      lifecycle.FinishRecord(
                          shutdownAttempt, MakeRecordedScene(sceneA), shutdownRecorded) &&
                      lifecycle.Submit(shutdownRecorded, shutdownSubmitted),
                  "shutdown fixture must reach submitted state");
    RtPerformanceEvidenceSnapshot shutdownEvidence{};
    context.Check(lifecycle.CompleteFinalIdle(
                      shutdownSubmitted,
                      MakeSubmittedStages(shutdownSubmitted, sceneA.stages),
                      MakeDiagnostic(RtInstrumentationMode::Diagnostic,
                                     RtSampleStatus::Valid,
                                     shutdownSubmitted.submissionSerial,
                                     4u),
                      MakeGpu(RtSampleStatus::Disabled, 0u, 0u),
                      shutdownEvidence),
                  "final idle completion may explicitly use NotAttempted presentation");
    context.Check(shutdownEvidence.presentation.outcome == RtPresentationOutcome::NotAttempted &&
                      shutdownEvidence.presentation.finalIdleCompletion &&
                      !shutdownEvidence.benchmarkEligible,
                  "NotAttempted finalisation must never become benchmark eligible");
}

void TestLifecycleResetTableAndExhaustion(TestContext& context)
{
    RtEvidenceLifecycle lifecycle;
    RtLifecycleSeeds seeds{};
    seeds.sceneEpoch = 40u;
    seeds.measurementGeneration = 50u;
    RtLifecycleResetEffects effects{};
    context.Check(lifecycle.Initialise(
                      seeds, 1u, RtSampleStatus::CompiledOut, RtSampleStatus::Disabled, effects),
                  "shipping lifecycle must initialise");
    const std::uint64_t initialEpoch = lifecycle.PublishedStateByValue().sceneEpoch;

    RtFrameToken retainedAttempt{};
    RtFrameToken retainedRecord{};
    RtSubmittedFrameIdentity retainedSubmit{};
    const RtSceneFrameEvidence shippingScene = MakeSceneEvidence(
        context, RtInstrumentationMode::Shipping, RtMaterialStrategy::OpaqueFast, 'a', 10u);
    context.Check(lifecycle.BeginRecord(0u, 1u, retainedAttempt) &&
                      lifecycle.FinishRecord(
                          retainedAttempt, MakeRecordedScene(shippingScene), retainedRecord) &&
                      lifecycle.Submit(retainedRecord, retainedSubmit) &&
                      lifecycle.AttachPresentation(retainedSubmit, RtPresentationOutcome::Presented),
                  "pending general-evidence submission must be retained across generation changes");

    const std::array<RtLifecycleEvent, 5u> clearingEvents{{
        RtLifecycleEvent::BenchmarkStart,
        RtLifecycleEvent::WarmupToMeasure,
        RtLifecycleEvent::RouteReset,
        RtLifecycleEvent::Retry,
        RtLifecycleEvent::CheckpointChange,
    }};
    std::uint64_t expectedGeneration = 50u;
    for (const RtLifecycleEvent event : clearingEvents)
    {
        context.Check(lifecycle.ApplyEvent(event, effects),
                      "measurement-reset event must succeed");
        ++expectedGeneration;
        const bool nextSampleEligible = event != RtLifecycleEvent::BenchmarkStart;
        context.Check(effects.measurementGenerationChanged && effects.collectorCleared &&
                          !effects.pendingSubmissionsInvalidated &&
                          effects.nextSampleEligible == nextSampleEligible &&
                          lifecycle.PublishedStateByValue().measurementGeneration == expectedGeneration,
                      "measurement-reset event must follow the exact reset table");
    }
    RtPerformanceEvidenceSnapshot oldGenerationEvidence{};
    context.Check(lifecycle.CompleteFence(
                      retainedSubmit,
                      MakeSubmittedStages(retainedSubmit, shippingScene.stages),
                      MakeDiagnostic(RtInstrumentationMode::Shipping,
                                     RtSampleStatus::CompiledOut,
                                     0u,
                                     0u),
                      MakeGpu(RtSampleStatus::Disabled, 0u, 0u),
                      oldGenerationEvidence),
                  "old-generation submission remains valid for general evidence");
    context.Check(!oldGenerationEvidence.benchmarkEligible && !oldGenerationEvidence.cpuBenchmarkEligible,
                  "old-generation completion must be benchmark-ineligible");

    context.Check(lifecycle.ApplyEvent(RtLifecycleEvent::Pause, effects), "pause must succeed");
    context.Check(!effects.epochChanged && !effects.measurementGenerationChanged &&
                      !effects.collectorCleared && !effects.nextSampleEligible &&
                      lifecycle.PublishedStateByValue().paused,
                  "pause must retain identities and suspend sample eligibility");
    RtFrameToken pausedAttempt{};
    RtFrameToken pausedRecord{};
    RtSubmittedFrameIdentity pausedSubmit{};
    RtPerformanceEvidenceSnapshot pausedEvidence{};
    context.Check(lifecycle.BeginRecord(0u, 2u, pausedAttempt) &&
                      lifecycle.FinishRecord(
                          pausedAttempt, MakeRecordedScene(shippingScene), pausedRecord) &&
                      lifecycle.Submit(pausedRecord, pausedSubmit) &&
                      lifecycle.AttachPresentation(
                          pausedSubmit, RtPresentationOutcome::Presented) &&
                      lifecycle.CompleteFence(
                          pausedSubmit,
                          MakeSubmittedStages(pausedSubmit, shippingScene.stages),
                          MakeDiagnostic(RtInstrumentationMode::Shipping,
                                         RtSampleStatus::CompiledOut,
                                         0u,
                                         0u),
                          MakeGpu(RtSampleStatus::Disabled, 0u, 0u),
                          pausedEvidence),
                  "paused RT rendering must retain submission/completion identity");
    context.Check(!pausedEvidence.benchmarkEligible &&
                      pausedEvidence.presentation.outcome == RtPresentationOutcome::Presented &&
                      pausedEvidence.identity.submitted.frame.measurementGeneration ==
                          expectedGeneration,
                  "paused RT completion must remain presented but benchmark-ineligible");
    context.Check(lifecycle.ApplyEvent(RtLifecycleEvent::Resume, effects), "resume must succeed");
    ++expectedGeneration;
    context.Check(effects.measurementGenerationChanged && effects.collectorCleared &&
                      effects.restartFrameCycleClock && effects.nextSampleEligible &&
                      !lifecycle.PublishedStateByValue().paused,
                  "resume must change generation and tell the caller to restart frame-cycle timing");

    context.Check(lifecycle.ApplyEvent(RtLifecycleEvent::GpuTimingEnabled, effects),
                  "GPU timing enable must succeed");
    ++expectedGeneration;
    context.Check(lifecycle.PublishedStateByValue().gpuStatus == RtSampleStatus::Pending &&
                      effects.clearGpuAggregates && effects.collectorCleared,
                  "GPU timing enable must start Pending in a fresh generation");
    context.Check(lifecycle.ApplyEvent(RtLifecycleEvent::GpuTimingDisabled, effects),
                  "GPU timing disable must succeed");
    ++expectedGeneration;
    context.Check(lifecycle.PublishedStateByValue().gpuStatus == RtSampleStatus::Disabled &&
                      effects.clearGpuAggregates && effects.collectorCleared,
                  "GPU timing disable must be a non-error null state in a fresh generation");

    RtFrameToken staleAttempt{};
    RtFrameToken staleRecord{};
    RtSubmittedFrameIdentity staleSubmit{};
    context.Check(lifecycle.BeginRecord(0u, 3u, staleAttempt) &&
                      lifecycle.FinishRecord(
                          staleAttempt, MakeRecordedScene(shippingScene), staleRecord) &&
                      lifecycle.Submit(staleRecord, staleSubmit),
                  "recreate fixture must retain a pending submission");
    context.Check(lifecycle.Recreate(RtResourceResetReason::SwapchainRecreate,
                                     RtSampleStatus::CompiledOut,
                                     RtSampleStatus::Disabled,
                                     effects),
                  "resource recreation must succeed");
    context.Check(lifecycle.PublishedStateByValue().sceneEpoch == initialEpoch + 1u &&
                      lifecycle.PublishedStateByValue().measurementGeneration == expectedGeneration &&
                      effects.epochChanged && effects.pendingSubmissionsInvalidated &&
                      effects.collectorInvalidated && !lifecycle.PublishedStateByValue().presented &&
                      !lifecycle.PublishedStateByValue().hasCompletedEvidence,
                  "recreate must invalidate pending work and stale published values without changing generation");
    context.Check(lifecycle.PublishedStateByValue().lastResourceReset ==
                      RtResourceResetReason::SwapchainRecreate,
                  "recreate must retain its semantic reset reason without platform types");
    const RtEvidenceLifecycle beforeStaleCompletion = lifecycle;
    RtPerformanceEvidenceSnapshot rejected{};
    context.Check(!lifecycle.CompleteFinalIdle(
                      staleSubmit,
                      MakeSubmittedStages(staleSubmit, shippingScene.stages),
                      MakeDiagnostic(RtInstrumentationMode::Shipping,
                                     RtSampleStatus::CompiledOut,
                                     0u,
                                     0u),
                      MakeGpu(RtSampleStatus::Disabled, 0u, 0u),
                      rejected) &&
                      SameBytes(beforeStaleCompletion, lifecycle),
                  "completion from a prior epoch must be rejected transactionally");

    for (const RtResourceResetReason reason : {
             RtResourceResetReason::RenderScaleChange,
             RtResourceResetReason::SurfaceReplacement,
             RtResourceResetReason::DeviceReplacement,
             RtResourceResetReason::DiagnosticResourceReplacement,
             RtResourceResetReason::TimestampResourceReplacement})
    {
        const std::uint64_t epochBefore = lifecycle.PublishedStateByValue().sceneEpoch;
        context.Check(lifecycle.Recreate(reason,
                                         RtSampleStatus::CompiledOut,
                                         RtSampleStatus::Disabled,
                                         effects) &&
                          lifecycle.PublishedStateByValue().sceneEpoch == epochBefore + 1u &&
                          lifecycle.PublishedStateByValue().lastResourceReset == reason &&
                          effects.pendingSubmissionsInvalidated &&
                          effects.collectorInvalidated &&
                          !lifecycle.PublishedStateByValue().presented,
                      "every resource/surface/device replacement must apply the same epoch reset contract");
    }

    context.Check(lifecycle.Destroy(effects), "destroy/surface-stop must succeed");
    context.Check(effects.epochChanged && effects.pendingSubmissionsInvalidated &&
                      effects.collectorInvalidated && !effects.nextSampleEligible &&
                      !lifecycle.PublishedStateByValue().running &&
                      lifecycle.PublishedStateByValue().diagnosticStatus == RtSampleStatus::NotReady &&
                      !lifecycle.PublishedStateByValue().presented &&
                      !lifecycle.PublishedStateByValue().hasCompletedEvidence,
                  "destroy must publish an explicit not-running, no-stale-evidence state");
    context.Check(lifecycle.PublishedStateByValue().lastResourceReset ==
                      RtResourceResetReason::DestroyOrSurfaceStop,
                  "destroy must retain an explicit surface-stop reset reason");
    const RtEvidenceLifecycle stoppedLifecycle = lifecycle;
    context.Check(!lifecycle.Recreate(RtResourceResetReason::SurfaceReplacement,
                                      RtSampleStatus::CompiledOut,
                                      RtSampleStatus::Disabled,
                                      effects) &&
                      SameBytes(stoppedLifecycle, lifecycle),
                  "destroyed lifecycle must require explicit reinitialisation before new samples");
    context.Check(!lifecycle.Initialise(seeds,
                                        1u,
                                        RtSampleStatus::CompiledOut,
                                        RtSampleStatus::Disabled,
                                        effects) &&
                      SameBytes(stoppedLifecycle, lifecycle),
                  "reinitialisation must reject stale caller-owned identity seeds transactionally");
    const RtLifecycleSeeds restartSeeds = lifecycle.SeedsByValue();
    const std::uint64_t stoppedEpoch = restartSeeds.sceneEpoch;
    context.Check(lifecycle.Initialise(restartSeeds,
                                       1u,
                                       RtSampleStatus::CompiledOut,
                                       RtSampleStatus::Disabled,
                                       effects) &&
                      lifecycle.PublishedStateByValue().running &&
                      lifecycle.PublishedStateByValue().sceneEpoch == stoppedEpoch + 1u,
                  "explicit reinitialisation must preserve and advance every caller-owned identity seed");

    RtEvidenceLifecycle exhausted;
    RtLifecycleSeeds exhaustedSeeds{};
    exhaustedSeeds.sceneEpoch = std::numeric_limits<std::uint64_t>::max();
    exhaustedSeeds.measurementGeneration = 1u;
    const RtEvidenceLifecycle beforeExhausted = exhausted;
    context.Check(!exhausted.Initialise(exhaustedSeeds,
                                        1u,
                                        RtSampleStatus::Pending,
                                        RtSampleStatus::Disabled,
                                        effects) &&
                      SameBytes(beforeExhausted, exhausted),
                  "epoch exhaustion must fail closed without wrapping or mutation");

    RtEvidenceLifecycle initialGpuError;
    exhaustedSeeds = {};
    exhaustedSeeds.sceneEpoch = 1u;
    exhaustedSeeds.measurementGeneration = 1u;
    context.Check(initialGpuError.Initialise(exhaustedSeeds,
                                             1u,
                                             RtSampleStatus::CompiledOut,
                                             RtSampleStatus::Error,
                                             effects) &&
                      initialGpuError.PublishedStateByValue().gpuStatus ==
                          RtSampleStatus::Error,
                  "optional query-pool setup failure must initialise as honest GPU Error");

    RtEvidenceLifecycle attemptExhausted;
    exhaustedSeeds.sceneEpoch = 1u;
    exhaustedSeeds.measurementGeneration = 1u;
    exhaustedSeeds.recordAttemptSerial = std::numeric_limits<std::uint64_t>::max();
    context.Check(attemptExhausted.Initialise(exhaustedSeeds,
                                              1u,
                                              RtSampleStatus::Pending,
                                              RtSampleStatus::Disabled,
                                              effects),
                  "attempt-exhaustion fixture must initialise without consuming attempt identity");
    const RtEvidenceLifecycle beforeAttempt = attemptExhausted;
    RtFrameToken impossible{};
    context.Check(!attemptExhausted.BeginRecord(0u, 1u, impossible) &&
                      SameBytes(beforeAttempt, attemptExhausted),
                  "record-attempt exhaustion must fail closed without wrapping");

    RtEvidenceLifecycle generationExhausted;
    exhaustedSeeds = {};
    exhaustedSeeds.sceneEpoch = 1u;
    exhaustedSeeds.measurementGeneration = std::numeric_limits<std::uint64_t>::max();
    context.Check(generationExhausted.Initialise(exhaustedSeeds,
                                                 1u,
                                                 RtSampleStatus::Pending,
                                                 RtSampleStatus::Disabled,
                                                 effects),
                  "generation-exhaustion fixture must initialise");
    const RtEvidenceLifecycle beforeGeneration = generationExhausted;
    context.Check(!generationExhausted.ApplyEvent(RtLifecycleEvent::BenchmarkStart, effects) &&
                      SameBytes(beforeGeneration, generationExhausted),
                  "measurement-generation exhaustion must fail closed without wrapping");

    RtEvidenceLifecycle recordExhausted;
    exhaustedSeeds = {};
    exhaustedSeeds.sceneEpoch = 1u;
    exhaustedSeeds.measurementGeneration = 1u;
    exhaustedSeeds.successfulRecordSerial = std::numeric_limits<std::uint64_t>::max();
    context.Check(recordExhausted.Initialise(exhaustedSeeds,
                                             1u,
                                             RtSampleStatus::CompiledOut,
                                             RtSampleStatus::Disabled,
                                             effects),
                  "successful-record exhaustion fixture must initialise independent serial spaces");
    RtFrameToken recordAttempt{};
    context.Check(recordExhausted.BeginRecord(0u, 1u, recordAttempt),
                  "successful-record exhaustion fixture must begin an attempt");
    const RtEvidenceLifecycle beforeRecordFinish = recordExhausted;
    RtFrameToken impossibleRecord{};
    context.Check(!recordExhausted.FinishRecord(
                      recordAttempt, MakeRecordedScene(shippingScene), impossibleRecord) &&
                      SameBytes(beforeRecordFinish, recordExhausted),
                  "successful-record identity exhaustion must fail closed without wrapping");

    RtEvidenceLifecycle submissionExhausted;
    exhaustedSeeds = {};
    exhaustedSeeds.sceneEpoch = 1u;
    exhaustedSeeds.measurementGeneration = 1u;
    exhaustedSeeds.submissionSerial = std::numeric_limits<std::uint64_t>::max();
    context.Check(submissionExhausted.Initialise(exhaustedSeeds,
                                                 1u,
                                                 RtSampleStatus::CompiledOut,
                                                 RtSampleStatus::Disabled,
                                                 effects),
                  "submission exhaustion fixture must initialise independent serial spaces");
    RtFrameToken submissionAttempt{};
    RtFrameToken submissionRecord{};
    context.Check(submissionExhausted.BeginRecord(0u, 1u, submissionAttempt) &&
                      submissionExhausted.FinishRecord(
                          submissionAttempt, MakeRecordedScene(shippingScene), submissionRecord),
                  "submission exhaustion fixture must finish a record");
    const RtEvidenceLifecycle beforeSubmit = submissionExhausted;
    RtSubmittedFrameIdentity impossibleSubmit{};
    context.Check(!submissionExhausted.Submit(submissionRecord, impossibleSubmit) &&
                      SameBytes(beforeSubmit, submissionExhausted),
                  "submission identity exhaustion must fail closed without wrapping");

    RtEvidenceLifecycle completionExhausted;
    exhaustedSeeds = {};
    exhaustedSeeds.sceneEpoch = 1u;
    exhaustedSeeds.measurementGeneration = 1u;
    exhaustedSeeds.completionSerial = std::numeric_limits<std::uint64_t>::max();
    context.Check(completionExhausted.Initialise(exhaustedSeeds,
                                                 1u,
                                                 RtSampleStatus::CompiledOut,
                                                 RtSampleStatus::Disabled,
                                                 effects),
                  "completion exhaustion fixture must initialise independent serial spaces");
    RtFrameToken completionAttempt{};
    RtFrameToken completionRecord{};
    RtSubmittedFrameIdentity completionSubmit{};
    context.Check(completionExhausted.BeginRecord(0u, 1u, completionAttempt) &&
                      completionExhausted.FinishRecord(
                          completionAttempt, MakeRecordedScene(shippingScene), completionRecord) &&
                      completionExhausted.Submit(completionRecord, completionSubmit) &&
                      completionExhausted.AttachPresentation(
                          completionSubmit, RtPresentationOutcome::Presented),
                  "completion exhaustion fixture must reach presented submission");
    const RtEvidenceLifecycle beforeCompletion = completionExhausted;
    RtPerformanceEvidenceSnapshot impossibleCompletion{};
    context.Check(!completionExhausted.CompleteFence(
                      completionSubmit,
                      MakeSubmittedStages(completionSubmit, shippingScene.stages),
                      MakeDiagnostic(RtInstrumentationMode::Shipping,
                                     RtSampleStatus::CompiledOut,
                                     0u,
                                     0u),
                      MakeGpu(RtSampleStatus::Disabled, 0u, 0u),
                      impossibleCompletion) &&
                      SameBytes(beforeCompletion, completionExhausted),
                  "completion identity exhaustion must fail closed without wrapping");
}

void TestGpuToggleRetainedCompletionStatus(TestContext& context)
{
    RtEvidenceLifecycle lifecycle;
    RtLifecycleSeeds seeds{};
    seeds.sceneEpoch = 21u;
    seeds.measurementGeneration = 30u;
    RtLifecycleResetEffects effects{};
    context.Check(lifecycle.Initialise(
                      seeds, 1u, RtSampleStatus::CompiledOut, RtSampleStatus::Disabled, effects),
                  "GPU-toggle retained-completion lifecycle must initialise");
    const RtSceneFrameEvidence scene = MakeSceneEvidence(
        context, RtInstrumentationMode::Shipping, RtMaterialStrategy::OpaqueFast, 'a', 100u);

    const auto submitPresented = [&](const std::uint64_t tick,
                                     RtSubmittedFrameIdentity& submitted) {
        RtFrameToken attempt{};
        RtFrameToken recorded{};
        return lifecycle.BeginRecord(0u, tick, attempt) &&
               lifecycle.FinishRecord(attempt, MakeRecordedScene(scene), recorded) &&
               lifecycle.Submit(recorded, submitted) &&
               lifecycle.AttachPresentation(submitted, RtPresentationOutcome::Presented);
    };

    RtSubmittedFrameIdentity disabledSubmission{};
    context.Check(submitPresented(1u, disabledSubmission),
                  "pre-enable Disabled frame must remain outstanding");
    context.Check(lifecycle.ApplyEvent(RtLifecycleEvent::GpuTimingEnabled, effects) &&
                      lifecycle.PublishedStateByValue().gpuStatus == RtSampleStatus::Pending,
                  "GPU enable must publish Pending before old work completes");
    RtPerformanceEvidenceSnapshot oldDisabled{};
    context.Check(lifecycle.CompleteFence(
                      disabledSubmission,
                      MakeSubmittedStages(disabledSubmission, scene.stages),
                      MakeDiagnostic(RtInstrumentationMode::Shipping,
                                     RtSampleStatus::CompiledOut,
                                     0u,
                                     0u),
                      MakeGpu(RtSampleStatus::Disabled, 0u, 0u),
                      oldDisabled) &&
                      oldDisabled.gpu.status == RtSampleStatus::Disabled &&
                      lifecycle.CompletedEvidenceByValue().gpu.status == RtSampleStatus::Disabled &&
                      lifecycle.PublishedStateByValue().gpuStatus == RtSampleStatus::Pending,
                  "old Disabled evidence must publish without clobbering the enabled Pending state");

    RtSubmittedFrameIdentity enabledSubmission{};
    context.Check(submitPresented(2u, enabledSubmission),
                  "current enabled frame must submit");
    RtPerformanceEvidenceSnapshot currentValid{};
    context.Check(lifecycle.CompleteFence(
                      enabledSubmission,
                      MakeSubmittedStages(enabledSubmission, scene.stages),
                      MakeDiagnostic(RtInstrumentationMode::Shipping,
                                     RtSampleStatus::CompiledOut,
                                     0u,
                                     0u),
                      MakeGpu(RtSampleStatus::Valid,
                              enabledSubmission.submissionSerial,
                              7'000'000u),
                      currentValid) &&
                      lifecycle.PublishedStateByValue().gpuStatus == RtSampleStatus::Valid,
                  "matching enabled-generation completion must publish its Valid GPU state");

    RtSubmittedFrameIdentity validSubmission{};
    context.Check(submitPresented(3u, validSubmission),
                  "pre-disable Valid frame must remain outstanding");
    context.Check(lifecycle.ApplyEvent(RtLifecycleEvent::GpuTimingDisabled, effects) &&
                      lifecycle.PublishedStateByValue().gpuStatus == RtSampleStatus::Disabled,
                  "GPU disable must publish Disabled before old enabled work completes");
    RtPerformanceEvidenceSnapshot oldValid{};
    context.Check(lifecycle.CompleteFence(
                      validSubmission,
                      MakeSubmittedStages(validSubmission, scene.stages),
                      MakeDiagnostic(RtInstrumentationMode::Shipping,
                                     RtSampleStatus::CompiledOut,
                                     0u,
                                     0u),
                      MakeGpu(RtSampleStatus::Valid,
                              validSubmission.submissionSerial,
                              9'000'000u),
                      oldValid) &&
                      oldValid.gpu.status == RtSampleStatus::Valid &&
                      lifecycle.CompletedEvidenceByValue().gpu.status == RtSampleStatus::Valid &&
                      lifecycle.PublishedStateByValue().gpuStatus == RtSampleStatus::Disabled,
                  "old Valid evidence must publish without clobbering the disabled current state");
}

void TestMeasurementEligibility(TestContext& context)
{
    RtEvidenceLifecycle lifecycle;
    RtLifecycleSeeds seeds{};
    seeds.sceneEpoch = 7u;
    seeds.measurementGeneration = 9u;
    RtLifecycleResetEffects effects{};
    context.Check(lifecycle.Initialise(
                      seeds, 1u, RtSampleStatus::CompiledOut, RtSampleStatus::Disabled, effects),
                  "measurement-eligibility lifecycle must initialise");
    const RtSceneFrameEvidence scene = MakeSceneEvidence(
        context, RtInstrumentationMode::Shipping, RtMaterialStrategy::OpaqueFast, 'a', 100u);

    const auto completePresentedFrame = [&](const std::uint64_t tick,
                                            RtPerformanceEvidenceSnapshot& completed,
                                            const RtSampleStatus gpuStatus = RtSampleStatus::Disabled) {
        RtFrameToken attempt{};
        RtFrameToken recorded{};
        RtSubmittedFrameIdentity submitted{};
        return lifecycle.BeginRecord(0u, tick, attempt) &&
               lifecycle.FinishRecord(attempt, MakeRecordedScene(scene), recorded) &&
               lifecycle.Submit(recorded, submitted) &&
               lifecycle.AttachPresentation(submitted, RtPresentationOutcome::Presented) &&
               lifecycle.CompleteFence(
                   submitted,
                   MakeSubmittedStages(submitted, scene.stages),
                   MakeDiagnostic(RtInstrumentationMode::Shipping,
                                  RtSampleStatus::CompiledOut,
                                  0u,
                                  0u),
                   MakeGpu(gpuStatus,
                           gpuStatus == RtSampleStatus::Valid || gpuStatus == RtSampleStatus::Error
                               ? submitted.submissionSerial : 0u, 0u),
                   completed);
    };

    context.Check(lifecycle.ApplyEvent(RtLifecycleEvent::BenchmarkStart, effects) &&
                      !effects.nextSampleEligible,
                  "benchmark start must enter an explicit warm-up-ineligible generation");
    RtPerformanceEvidenceSnapshot warmup{};
    context.Check(completePresentedFrame(1u, warmup) && !warmup.benchmarkEligible &&
                      !warmup.cpuBenchmarkEligible,
                  "a presented completion during benchmark warm-up must remain ineligible");

    context.Check(lifecycle.ApplyEvent(RtLifecycleEvent::WarmupToMeasure, effects) &&
                      effects.nextSampleEligible,
                  "warm-up transition must enable the new measurement generation");
    RtPerformanceEvidenceSnapshot measured{};
    context.Check(completePresentedFrame(2u, measured) && measured.benchmarkEligible &&
                      measured.cpuBenchmarkEligible,
                  "a matching presented completion after warm-up must become eligible");

    RtFrameToken prePauseAttempt{};
    RtFrameToken prePauseRecorded{};
    RtSubmittedFrameIdentity prePauseSubmitted{};
    context.Check(lifecycle.BeginRecord(0u, 3u, prePauseAttempt) &&
                      lifecycle.FinishRecord(
                          prePauseAttempt, MakeRecordedScene(scene), prePauseRecorded) &&
                      lifecycle.Submit(prePauseRecorded, prePauseSubmitted) &&
                      lifecycle.AttachPresentation(
                          prePauseSubmitted, RtPresentationOutcome::Presented) &&
                      lifecycle.ApplyEvent(RtLifecycleEvent::Pause, effects),
                  "pause fixture must retain one exact submitted frame");
    RtPerformanceEvidenceSnapshot pausedCompletion{};
    context.Check(lifecycle.CompleteFence(
                      prePauseSubmitted,
                      MakeSubmittedStages(prePauseSubmitted, scene.stages),
                      MakeDiagnostic(RtInstrumentationMode::Shipping,
                                     RtSampleStatus::CompiledOut,
                                     0u,
                                     0u),
                      MakeGpu(RtSampleStatus::Disabled, 0u, 0u),
                      pausedCompletion) &&
                      !pausedCompletion.benchmarkEligible && !pausedCompletion.cpuBenchmarkEligible,
                  "a retained submission completed while paused must not enter benchmark data");

    context.Check(lifecycle.ApplyEvent(RtLifecycleEvent::Resume, effects) &&
                      effects.nextSampleEligible && effects.restartFrameCycleClock,
                  "resume must start a fresh eligible generation and frame-cycle clock");
    RtPerformanceEvidenceSnapshot resumed{};
    context.Check(completePresentedFrame(4u, resumed) && resumed.benchmarkEligible,
                  "a matching presented completion after resume must become eligible");
    std::uint64_t gpuCaseTick = 5u;
    for (const auto status : {RtSampleStatus::Valid, RtSampleStatus::Pending,
                              RtSampleStatus::Error, RtSampleStatus::Disabled,
                              RtSampleStatus::Unsupported})
    {
        RtPerformanceEvidenceSnapshot gpuCase{};
        const bool gpuUsable = status == RtSampleStatus::Valid ||
            status == RtSampleStatus::Disabled || status == RtSampleStatus::Unsupported;
        context.Check(completePresentedFrame(gpuCaseTick++, gpuCase, status) &&
                          gpuCase.cpuBenchmarkEligible && gpuCase.benchmarkEligible == gpuUsable,
                      "GPU-only availability must not discard independently valid owning CPU timings");
    }
}

void TestDiagnosticFirstSubmittedCompletion(TestContext& context)
{
    RtEvidenceLifecycle lifecycle;
    RtLifecycleSeeds seeds{};
    seeds.sceneEpoch = 3u;
    seeds.measurementGeneration = 5u;
    RtLifecycleResetEffects effects{};
    context.Check(lifecycle.Initialise(
                      seeds, 1u, RtSampleStatus::Pending, RtSampleStatus::Disabled, effects),
                  "Diagnostic Pending lifecycle must initialise");
    context.Check(lifecycle.PublishedStateByValue().diagnosticStatus == RtSampleStatus::Pending &&
                      !lifecycle.PublishedStateByValue().hasCompletedEvidence,
                  "initial signalled-fence state must be Pending without a completed token");
    const RtSceneFrameEvidence scene = MakeSceneEvidence(
        context, RtInstrumentationMode::Diagnostic, RtMaterialStrategy::OpaqueFast, 'a', 100u);

    RtFrameToken firstAttempt{};
    RtFrameToken firstRecord{};
    RtSubmittedFrameIdentity firstSubmission{};
    context.Check(lifecycle.BeginRecord(0u, 1u, firstAttempt) &&
                      lifecycle.FinishRecord(
                          firstAttempt, MakeRecordedScene(scene), firstRecord) &&
                      lifecycle.Submit(firstRecord, firstSubmission) &&
                      lifecycle.AttachPresentation(
                          firstSubmission, RtPresentationOutcome::Presented),
                  "first Diagnostic submission must reach matching presentation");
    const RtEvidenceLifecycle beforePendingCompletion = lifecycle;
    RtPerformanceEvidenceSnapshot rejectedPending{};
    context.Check(!lifecycle.CompleteFence(
                      firstSubmission,
                      MakeSubmittedStages(firstSubmission, scene.stages),
                      MakeDiagnostic(
                          RtInstrumentationMode::Diagnostic, RtSampleStatus::Pending, 0u, 0u),
                      MakeGpu(RtSampleStatus::Disabled, 0u, 0u),
                      rejectedPending) &&
                      SameBytes(beforePendingCompletion, lifecycle),
                  "a token-bearing Diagnostic fence completion must reject Pending transactionally");

    RtPerformanceEvidenceSnapshot valid{};
    context.Check(lifecycle.CompleteFence(
                      firstSubmission,
                      MakeSubmittedStages(firstSubmission, scene.stages),
                      MakeDiagnostic(RtInstrumentationMode::Diagnostic,
                                     RtSampleStatus::Valid,
                                     firstSubmission.submissionSerial,
                                     9u),
                      MakeGpu(RtSampleStatus::Disabled, 0u, 0u),
                      valid) &&
                      valid.dielectric.status == RtSampleStatus::Valid &&
                      valid.dielectric.completedSubmissionSerial ==
                          firstSubmission.submissionSerial &&
                      valid.dielectric.counters[0] == 9u && valid.benchmarkEligible,
                  "the first real submitted completion must become Valid with matching counters");
}

void TestDiagnosticFaultLatchAcrossOutstandingSlots(TestContext& context)
{
    const RtSceneFrameEvidence scene = MakeSceneEvidence(
        context, RtInstrumentationMode::Diagnostic, RtMaterialStrategy::OpaqueFast, 'a', 100u);
    RtLifecycleSeeds seeds{};
    seeds.sceneEpoch = 60u;
    seeds.measurementGeneration = 70u;
    RtLifecycleResetEffects effects{};

    const auto initialise = [&](RtEvidenceLifecycle& lifecycle) {
        return lifecycle.Initialise(
            seeds, 2u, RtSampleStatus::Pending, RtSampleStatus::Disabled, effects);
    };
    const auto submitPresented = [&](RtEvidenceLifecycle& lifecycle,
                                     const std::uint32_t slot,
                                     const std::uint64_t tick,
                                     RtSubmittedFrameIdentity& submitted) {
        RtFrameToken attempt{};
        RtFrameToken recorded{};
        return lifecycle.BeginRecord(slot, tick, attempt) &&
               lifecycle.FinishRecord(attempt, MakeRecordedScene(scene), recorded) &&
               lifecycle.Submit(recorded, submitted) &&
               lifecycle.AttachPresentation(submitted, RtPresentationOutcome::Presented);
    };
    const auto completeDiagnostic = [&](RtEvidenceLifecycle& lifecycle,
                                        const RtSubmittedFrameIdentity& submitted,
                                        const RtSampleStatus status,
                                        RtPerformanceEvidenceSnapshot& completed) {
        return lifecycle.CompleteFence(
            submitted,
            MakeSubmittedStages(submitted, scene.stages),
            MakeDiagnostic(RtInstrumentationMode::Diagnostic,
                           status,
                           submitted.submissionSerial,
                           5u),
            MakeGpu(RtSampleStatus::Disabled, 0u, 0u),
            completed);
    };

    RtEvidenceLifecycle errorFirst;
    context.Check(initialise(errorFirst), "error-first Diagnostic lifecycle must initialise");
    RtSubmittedFrameIdentity errorSubmission{};
    RtSubmittedFrameIdentity validSubmission{};
    context.Check(submitPresented(errorFirst, 0u, 1u, errorSubmission) &&
                      submitPresented(errorFirst, 1u, 2u, validSubmission),
                  "error-first fixture must retain two outstanding submissions");
    RtPerformanceEvidenceSnapshot errorEvidence{};
    context.Check(completeDiagnostic(
                      errorFirst, errorSubmission, RtSampleStatus::Error, errorEvidence) &&
                      errorFirst.PublishedStateByValue().diagnosticStatus == RtSampleStatus::Error,
                  "matching Diagnostic read Error must latch the current resource fault");
    RtPerformanceEvidenceSnapshot laterValidEvidence{};
    context.Check(completeDiagnostic(
                      errorFirst, validSubmission, RtSampleStatus::Valid, laterValidEvidence) &&
                      laterValidEvidence.dielectric.status == RtSampleStatus::Valid &&
                      !laterValidEvidence.benchmarkEligible &&
                      errorFirst.PublishedStateByValue().diagnosticStatus == RtSampleStatus::Error,
                  "a later Valid slot completion must preserve its evidence without clearing the fault latch");
    RtFrameToken blocked{};
    context.Check(!errorFirst.BeginRecord(0u, 3u, blocked),
                  "latched read failure must keep BeginRecord blocked after another slot completes");

    RtEvidenceLifecycle validFirst;
    context.Check(initialise(validFirst), "valid-first Diagnostic lifecycle must initialise");
    RtSubmittedFrameIdentity firstValidSubmission{};
    RtSubmittedFrameIdentity laterErrorSubmission{};
    context.Check(submitPresented(validFirst, 0u, 4u, firstValidSubmission) &&
                      submitPresented(validFirst, 1u, 5u, laterErrorSubmission),
                  "valid-first fixture must retain two outstanding submissions");
    RtPerformanceEvidenceSnapshot firstValidEvidence{};
    RtPerformanceEvidenceSnapshot laterErrorEvidence{};
    context.Check(completeDiagnostic(
                      validFirst, firstValidSubmission, RtSampleStatus::Valid, firstValidEvidence) &&
                      validFirst.PublishedStateByValue().diagnosticStatus == RtSampleStatus::Valid &&
                      completeDiagnostic(
                          validFirst, laterErrorSubmission, RtSampleStatus::Error, laterErrorEvidence) &&
                      validFirst.PublishedStateByValue().diagnosticStatus == RtSampleStatus::Error &&
                      !validFirst.BeginRecord(0u, 6u, blocked),
                  "Valid-then-Error completion order must end fail-closed");

    RtEvidenceLifecycle resetFailure;
    context.Check(initialise(resetFailure), "reset-failure Diagnostic lifecycle must initialise");
    RtSubmittedFrameIdentity retainedSubmission{};
    context.Check(submitPresented(resetFailure, 1u, 7u, retainedSubmission),
                  "reset-failure fixture must retain another submitted slot");
    RtFrameToken resetAttempt{};
    context.Check(resetFailure.BeginRecord(0u, 8u, resetAttempt) &&
                      resetFailure.FailDiagnosticReset(resetAttempt, effects),
                  "Diagnostic reset failure must latch while another slot is outstanding");
    RtPerformanceEvidenceSnapshot retainedValid{};
    context.Check(completeDiagnostic(
                      resetFailure, retainedSubmission, RtSampleStatus::Valid, retainedValid) &&
                      retainedValid.dielectric.status == RtSampleStatus::Valid &&
                      !retainedValid.benchmarkEligible &&
                      resetFailure.PublishedStateByValue().diagnosticStatus == RtSampleStatus::Error &&
                      !resetFailure.BeginRecord(0u, 9u, blocked),
                  "outstanding Valid completion must not clear a reset-failure latch");
    context.Check(resetFailure.Recreate(
                      RtResourceResetReason::DiagnosticResourceReplacement,
                      RtSampleStatus::Pending,
                      RtSampleStatus::Disabled,
                      effects) &&
                      resetFailure.PublishedStateByValue().diagnosticStatus == RtSampleStatus::Pending &&
                      resetFailure.BeginRecord(0u, 10u, blocked) &&
                      resetFailure.AbortRecord(blocked),
                  "Diagnostic resource recreation alone must clear the fault latch");
}

void TestDiagnosticResetFailure(TestContext& context)
{
    RtEvidenceLifecycle lifecycle;
    RtLifecycleSeeds seeds{};
    seeds.sceneEpoch = 13u;
    seeds.measurementGeneration = 17u;
    RtLifecycleResetEffects effects{};
    context.Check(lifecycle.Initialise(
                      seeds, 1u, RtSampleStatus::Pending, RtSampleStatus::Disabled, effects),
                  "Diagnostic reset-failure lifecycle must initialise Pending");

    RtFrameToken ordinaryAbort{};
    context.Check(lifecycle.BeginRecord(0u, 1u, ordinaryAbort) &&
                      lifecycle.AbortRecord(ordinaryAbort) &&
                      lifecycle.PublishedStateByValue().diagnosticStatus == RtSampleStatus::Pending,
                  "generic record abort must not invent a Diagnostic failure");

    RtFrameToken resetFailure{};
    context.Check(lifecycle.BeginRecord(0u, 2u, resetFailure),
                  "Diagnostic reset-failure attempt must begin");
    context.Check(lifecycle.FailDiagnosticReset(resetFailure, effects) &&
                      lifecycle.PublishedStateByValue().diagnosticStatus == RtSampleStatus::Error &&
                      effects.collectorInvalidated && !effects.nextSampleEligible,
                  "Diagnostic reset failure must publish Error and invalidate measurement");
    const RtEvidenceLifecycle afterFailure = lifecycle;
    context.Check(!lifecycle.FailDiagnosticReset(resetFailure, effects) &&
                      SameBytes(afterFailure, lifecycle),
                  "duplicate Diagnostic reset failure must be transactionally rejected");
    RtFrameToken blocked{};
    context.Check(!lifecycle.BeginRecord(0u, 3u, blocked),
                  "Diagnostic reset Error must fail closed until resource recreation");

    context.Check(lifecycle.Recreate(RtResourceResetReason::DiagnosticResourceReplacement,
                                      RtSampleStatus::Pending,
                                      RtSampleStatus::Disabled,
                                      effects) &&
                      lifecycle.PublishedStateByValue().diagnosticStatus == RtSampleStatus::Pending &&
                      effects.epochChanged && effects.nextSampleEligible,
                  "Diagnostic resource recreation must recover into a new Pending epoch");

    const RtSceneFrameEvidence scene = MakeSceneEvidence(
        context, RtInstrumentationMode::Diagnostic, RtMaterialStrategy::OpaqueFast, 'a', 100u);
    RtFrameToken readAttempt{};
    RtFrameToken readRecord{};
    RtSubmittedFrameIdentity readSubmission{};
    context.Check(lifecycle.BeginRecord(0u, 4u, readAttempt) &&
                      lifecycle.FinishRecord(
                          readAttempt, MakeRecordedScene(scene), readRecord) &&
                      lifecycle.Submit(readRecord, readSubmission) &&
                      lifecycle.AttachPresentation(
                          readSubmission, RtPresentationOutcome::Presented),
                  "Diagnostic read-failure fixture must reach a matching submitted frame");
    RtPerformanceEvidenceSnapshot readFailure{};
    context.Check(lifecycle.CompleteFence(
                      readSubmission,
                      MakeSubmittedStages(readSubmission, scene.stages),
                      MakeDiagnostic(RtInstrumentationMode::Diagnostic,
                                     RtSampleStatus::Error,
                                     readSubmission.submissionSerial,
                                     0u),
                      MakeGpu(RtSampleStatus::Disabled, 0u, 0u),
                      readFailure) &&
                      readFailure.dielectric.status == RtSampleStatus::Error &&
                      !readFailure.benchmarkEligible &&
                      lifecycle.PublishedStateByValue().diagnosticStatus == RtSampleStatus::Error,
                  "matching Diagnostic read failure must publish Error and fail the sample closed");
    context.Check(!lifecycle.BeginRecord(0u, 5u, blocked),
                  "Diagnostic read Error must also block new recording until recreation");
}

void TestValidatorAndSerializers(TestContext& context)
{
    RtEvidenceValidationError error = RtEvidenceValidationError::None;
    RtPerformanceEvidenceSnapshot shipping = MakeSnapshot(
        context, RtInstrumentationMode::Shipping, RtSampleStatus::Disabled);
    context.Check(ValidateRtPerformanceEvidence(shipping, error) &&
                      error == RtEvidenceValidationError::None,
                  "valid Shipping evidence must pass the shared validator");
    std::string shippingJson;
    context.Check(SerializeRtPerformanceEvidenceJson(shipping, shippingJson, error),
                  "valid Shipping evidence must serialize to canonical JSON");
    const std::string expectedShippingJson =
        "{\"schema\":1,\"identity\":{\"sceneEpoch\":11,\"measurementGeneration\":20,"
        "\"recordAttemptSerial\":1,\"recordSerial\":1,\"submissionSerial\":1,"
        "\"completionSerial\":1,\"simulationTick\":101,\"frameSlot\":0},"
        "\"pipeline\":{\"executionBackend\":\"RayTracingPipeline\",\"instrumentation\":\"shipping\",\"dielectricQuality\":\"high\","
        "\"bundleKey\":\"shipping_high_pair\",\"opaqueFast\":{\"key\":\"opaque_fast\","
        "\"sha256\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"},"
        "\"genericDielectric\":{\"key\":\"generic_dielectric\","
        "\"sha256\":\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\"},"
        "\"activeStrategy\":\"opaque-fast\",\"activeKey\":\"opaque_fast\","
        "\"activeSha256\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\","
        "\"waterQuality\":\"high\"},"
        "\"dispatch\":{\"sceneReady\":true,\"rtDispatchRecorded\":true,"
        "\"swapchainCopyRecorded\":true},"
        "\"resources\":{\"bufferCount\":97,\"memoryAllocationCount\":3,"
        "\"bottomLevelAccelerationStructureCount\":9,\"topLevelAccelerationStructureCount\":1,"
        "\"tlasInstanceCount\":20,\"pipelineCount\":2,\"shaderBindingTableCount\":2,"
        "\"descriptorSetCount\":1,\"hostVisibleBytes\":4096,\"deviceLocalBytes\":8192},"
        "\"player\":{\"skinCadenceHz\":60,\"skinUpdateCount\":0,"
        "\"maximumSocketErrorMicrometres\":10,\"primaryPixelCountAvailable\":false,"
        "\"primaryPixelCount\":null,"
        "\"primaryVisible\":false},"
        "\"dielectric\":{\"status\":\"compiled-out\",\"available\":false,\"compiled\":false,"
        "\"completedSubmissionSerial\":0,\"readCount\":0,\"resetCount\":0,\"counters\":null,"
        "\"detail\":\"\"},"
        "\"gpu\":{\"status\":\"disabled\",\"available\":false,"
        "\"completedSubmissionSerial\":0,\"wholeRtGpuMs\":null,\"timestampValidBits\":64,"
        "\"timestampPeriodPicoseconds\":1000,\"sampleCount\":0,"
        "\"unavailableResultCount\":0,\"errorCount\":0,\"detail\":\"\"},"
        "\"stages\":{\"status\":\"valid\",\"simulationStepCpuMs\":0.000000,"
        "\"skinCpuMs\":0.000005,\"playerSkinCpuMs\":0.000002,"
        "\"characterSkinCpuMs\":0.000003,\"dynamicUploadCpuMs\":0.000004,"
        "\"blasRefitRecordCpuMs\":0.000005,\"tlasUpdateRecordCpuMs\":0.000006,"
        "\"traceCopyRecordCpuMs\":0.000007,\"frameFenceWaitCpuMs\":0.000008,"
        "\"imageAcquireCpuMs\":0.000009,\"queueSubmitCpuMs\":0.000010,"
        "\"presentCallCpuMs\":0.000011,\"wholeFrameCycleCpuMs\":0.000012,\"poseCopyCpuMs\":0.000013,"
        "\"playerPoseCpuMs\":0.000014,\"playerVerticesCpuMs\":0.000015,\"viewmodelVerticesCpuMs\":0.000016,"
        "\"characterAnimationCpuMs\":0.000017,\"characterVerticesCpuMs\":0.000018,\"characterCopyCpuMs\":0.000019,"
        "\"workInvocationCounts\":[1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0],"
        "\"byteCounts\":[0,0,0,0,64,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0],"
        "\"operationCounts\":[0,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0]},"
        "\"presentation\":{\"outcome\":\"presented\",\"presented\":true,"
        "\"lastSuccessfulPresentSubmissionSerial\":1,\"finalIdleCompletion\":false},"
        "\"cpuBenchmarkEligible\":true,\"benchmarkEligible\":true}\n";
    context.Check(shippingJson == expectedShippingJson,
                  "Shipping JSON must match the hand-derived canonical golden document");
    context.Check(shippingJson.find("\"counters\":null") != std::string::npos &&
                      shippingJson.find("\"wholeRtGpuMs\":null") != std::string::npos,
                  "non-Valid numeric diagnostics and GPU timing must serialize as JSON null");

    std::string shippingText;
    context.Check(SerializeRtPerformanceEvidenceText(shipping, shippingText, error),
                  "valid Shipping evidence must serialize to canonical text");
    const std::string expectedShippingText =
        "RT PERFORMANCE EVIDENCE schema=1\n"
        "Frame: epoch=11 generation=20 attempt=1 record=1 submission=1 completion=1 tick=101 slot=0\n"
        "Pipeline: RayTracingPipeline/shipping/high pair=shipping_high_pair active=opaque-fast opaque_fast@aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n"
        "Player: skin-cadence-hz=60 skin-updates=0 max-socket-error-um=10 primary-pixels=N/A primary-visible=no\n"
        "Presentation: presented last-successful-submission=1 final-idle=no cpu-benchmark-eligible=yes benchmark-eligible=yes\n"
        "Dielectric diagnostics: compiled-out counters=N/A reads=0 resets=0\n"
        "Whole RT GPU: disabled value=N/A\n"
        "Stages (CPU wall/record): simulationStepCpuMs=0.000000 skinCpuMs=0.000005 playerSkinCpuMs=0.000002 characterSkinCpuMs=0.000003 dynamicUploadCpuMs=0.000004 blasRefitRecordCpuMs=0.000005 tlasUpdateRecordCpuMs=0.000006 traceCopyRecordCpuMs=0.000007 frameFenceWaitCpuMs=0.000008 imageAcquireCpuMs=0.000009 queueSubmitCpuMs=0.000010 presentCallCpuMs=0.000011 wholeFrameCycleCpuMs=0.000012 poseCopyCpuMs=0.000013 playerPoseCpuMs=0.000014 playerVerticesCpuMs=0.000015 viewmodelVerticesCpuMs=0.000016 characterAnimationCpuMs=0.000017 characterVerticesCpuMs=0.000018 characterCopyCpuMs=0.000019\n";
    context.Check(shippingText == expectedShippingText,
                  "Shipping text must match the hand-derived canonical golden projection");
    context.Check(shippingText.find("N/A") != std::string::npos,
                  "text projection must use N/A for unavailable numeric values");

    RtPerformanceEvidenceSnapshot diagnostic = MakeSnapshot(
        context, RtInstrumentationMode::Diagnostic, RtSampleStatus::Valid);
    context.Check(ValidateRtPerformanceEvidence(diagnostic, error),
                  "valid Diagnostic counters and GPU zero sample must pass validation");
    std::string diagnosticJson;
    context.Check(SerializeRtPerformanceEvidenceJson(diagnostic, diagnosticJson, error),
                  "valid Diagnostic evidence must serialize");
    context.Check(diagnosticJson.find("\"status\":\"valid\",\"available\":true,"
                                      "\"compiled\":true") != std::string::npos &&
                      diagnosticJson.find("\"primaryPixelCountAvailable\":true,"
                                          "\"primaryPixelCount\":39,"
                                          "\"primaryVisible\":true") != std::string::npos &&
                      diagnosticJson.find("\"counters\":[1,2,3,4,5,6,7,8,9,10,11,12,13,"
                                          "14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,"
                                          "30,31,32,33,34,35,36,37,38,39,40,41]") !=
                          std::string::npos &&
                      diagnosticJson.find("\"wholeRtGpuMs\":0.000000") != std::string::npos,
                      "Diagnostic JSON must retain exact 41 counters and a genuinely measured zero");

    RtPerformanceEvidenceSnapshot pendingCompletedDiagnostic = diagnostic;
    pendingCompletedDiagnostic.dielectric = MakeDiagnostic(
        RtInstrumentationMode::Diagnostic, RtSampleStatus::Pending, 0u, 0u);
    pendingCompletedDiagnostic.benchmarkEligible = false;
    context.Check(!ValidateRtPerformanceEvidence(pendingCompletedDiagnostic, error) &&
                      error == RtEvidenceValidationError::InvalidDiagnosticState,
                  "token-bearing completed Diagnostic evidence must reject Pending status");
    std::string pendingCompletedJson = "preexisting";
    context.Check(!SerializeRtPerformanceEvidenceJson(
                      pendingCompletedDiagnostic, pendingCompletedJson, error) &&
                      pendingCompletedJson.empty() &&
                      error == RtEvidenceValidationError::InvalidDiagnosticState,
                  "rejected completed Pending diagnostics must emit no partial JSON");

    RtPerformanceEvidenceSnapshot invalidStages = shipping;
    invalidStages.scene.stages.status = RtSampleStatus::Error;
    invalidStages.scene.stages.values[RtStageIndex(RtStage::DynamicUpload)].overflowed = true;
    invalidStages.benchmarkEligible = false;
    invalidStages.cpuBenchmarkEligible = false;
    std::string invalidStagesJson;
    context.Check(SerializeRtPerformanceEvidenceJson(
                      invalidStages, invalidStagesJson, error) &&
                      invalidStagesJson.find("\"simulationStepCpuMs\":null") !=
                          std::string::npos &&
                      invalidStagesJson.find(
                          "\"workInvocationCounts\":[null,null,null,null,null") !=
                          std::string::npos,
                  "non-Valid stage durations and counts must serialize as numeric nulls");

    RtPerformanceEvidenceSnapshot reversedClockStages = shipping;
    reversedClockStages.scene.stages = {};
    reversedClockStages.scene.stages.status = RtSampleStatus::Error;
    reversedClockStages.benchmarkEligible = false;
    reversedClockStages.cpuBenchmarkEligible = false;
    std::string reversedClockJson;
    context.Check(SerializeRtPerformanceEvidenceJson(
                      reversedClockStages, reversedClockJson, error) &&
                      reversedClockJson.find("\"traceCopyRecordCpuMs\":null") !=
                          std::string::npos,
                  "observer failure must permit zero-backed Error/null stages without false overflow");

    RtPerformanceEvidenceSnapshot invalidMeasured = diagnostic;
    invalidMeasured.dielectric.readCount = 0u;
    context.Check(!ValidateRtPerformanceEvidence(invalidMeasured, error),
                  "Valid Diagnostic counters require an actual completed read");
    invalidMeasured = diagnostic;
    invalidMeasured.dielectric.resetCount = 0u;
    context.Check(!ValidateRtPerformanceEvidence(invalidMeasured, error),
                  "Valid Diagnostic counters require a matching recorded reset");
    invalidMeasured = diagnostic;
    invalidMeasured.gpu.sampleCount = 0u;
    context.Check(!ValidateRtPerformanceEvidence(invalidMeasured, error),
                  "Valid GPU timing requires a completed timestamp sample");
    invalidMeasured = diagnostic;
    invalidMeasured.gpu.timestampValidBits = 0u;
    context.Check(!ValidateRtPerformanceEvidence(invalidMeasured, error),
                  "Valid GPU timing requires non-zero timestamp-valid bits");
    invalidMeasured = diagnostic;
    invalidMeasured.gpu.timestampPeriodPicoseconds = 0u;
    context.Check(!ValidateRtPerformanceEvidence(invalidMeasured, error),
                  "Valid GPU timing requires a non-zero timestamp period");

    for (const RtSampleStatus status : {RtSampleStatus::Disabled,
                                        RtSampleStatus::Unsupported,
                                        RtSampleStatus::Pending,
                                        RtSampleStatus::Error})
    {
        RtPerformanceEvidenceSnapshot fixture = MakeSnapshot(
            context, RtInstrumentationMode::Shipping, status);
        if (status == RtSampleStatus::Error)
        {
            fixture.gpu.completedSubmissionSerial = fixture.identity.submitted.submissionSerial;
        }
        if (status == RtSampleStatus::Pending || status == RtSampleStatus::Error)
        {
            fixture.benchmarkEligible = false;
        }
        context.Check(ValidateRtPerformanceEvidence(fixture, error),
                      "non-Valid GPU status fixture must remain valid without numeric duration");
        std::string json;
        context.Check(SerializeRtPerformanceEvidenceJson(fixture, json, error) &&
                          json.find("\"wholeRtGpuMs\":null") != std::string::npos,
                      "Disabled/Unsupported/Pending/Error GPU status must serialize numeric null");
    }

    RtPerformanceEvidenceSnapshot invalid = shipping;
    invalid.schema = kRtPerformanceEvidenceSchema + 1u;
    std::string rejectedJson = "preexisting";
    context.Check(!SerializeRtPerformanceEvidenceJson(invalid, rejectedJson, error) &&
                      rejectedJson.empty() &&
                      error == RtEvidenceValidationError::UnknownSchema,
                  "unknown schema must fail with no partial JSON document");
    std::string rejectedText = "preexisting";
    context.Check(!SerializeRtPerformanceEvidenceText(invalid, rejectedText, error) &&
                      rejectedText.empty(),
                  "unknown schema must fail with no partial text document");

    invalid = shipping;
    invalid.identity.submitted.submissionSerial = 2u;
    context.Check(!ValidateRtPerformanceEvidence(invalid, error) &&
                      error == RtEvidenceValidationError::InconsistentIdentity,
                  "joined serial mismatch must be rejected");
    invalid = shipping;
    invalid.gpu.hasDuration = true;
    invalid.gpu.durationNanoseconds = 1u;
    context.Check(!ValidateRtPerformanceEvidence(invalid, error) &&
                      error == RtEvidenceValidationError::NonValidNumericSample,
                  "non-Valid GPU state carrying a number must be rejected");
    invalid = shipping;
    invalid.dielectric.hasCounters = true;
    context.Check(!ValidateRtPerformanceEvidence(invalid, error) &&
                      error == RtEvidenceValidationError::NonValidNumericSample,
                  "CompiledOut diagnostics carrying numeric counters must be rejected");
    invalid = shipping;
    invalid.dielectric.counters[0] = 1u;
    context.Check(!ValidateRtPerformanceEvidence(invalid, error) &&
                      error == RtEvidenceValidationError::NonValidNumericSample,
                  "non-Valid diagnostic state must reject hidden non-zero counter payloads");
    invalid = shipping;
    invalid.scene.pipeline.opaqueFast.sha256.value[0] = 'z';
    context.Check(!ValidateRtPerformanceEvidence(invalid, error) &&
                      error == RtEvidenceValidationError::MalformedHash,
                  "malformed SHA-256 identity must be rejected");
    invalid = shipping;
    invalid.scene.pipeline.instrumentation = static_cast<RtInstrumentationMode>(255u);
    context.Check(!ValidateRtPerformanceEvidence(invalid, error) &&
                      error == RtEvidenceValidationError::UnknownEnum,
                  "unknown enum value must be rejected");
    invalid = shipping;
    invalid.scene.pipeline.bundleKey.value.fill('x');
    context.Check(!ValidateRtPerformanceEvidence(invalid, error) &&
                      error == RtEvidenceValidationError::UnterminatedText,
                  "unterminated fixed identity text must be rejected distinctly");
    invalid = shipping;
    invalid.scene.dispatch.rtDispatchRecorded = false;
    context.Check(!ValidateRtPerformanceEvidence(invalid, error),
                   "submitted evidence without the native RT dispatch must be rejected");
    invalid = shipping;
    invalid.scene.player.primaryPixelCount = 1u;
    context.Check(!ValidateRtPerformanceEvidence(invalid, error) &&
                      error == RtEvidenceValidationError::NonValidNumericSample,
                  "unavailable Shipping player pixels must reject a numeric backing value");
    invalid = MakeSnapshot(
        context, RtInstrumentationMode::Diagnostic, RtSampleStatus::Disabled);
    invalid.scene.player.primaryPixelCount = 40u;
    context.Check(!ValidateRtPerformanceEvidence(invalid, error) &&
                      error == RtEvidenceValidationError::InconsistentIdentity,
                  "completed player pixels must exactly match their owning Diagnostic record");
    invalid = shipping;
    invalid.presentation.outcome = RtPresentationOutcome::NotAttempted;
    invalid.benchmarkEligible = false;
    context.Check(!ValidateRtPerformanceEvidence(invalid, error),
                  "NotAttempted presentation must require explicit final-idle provenance");

    RtPerformanceEvidenceSnapshot diagnosticError = MakeSnapshot(
        context, RtInstrumentationMode::Diagnostic, RtSampleStatus::Disabled);
    diagnosticError.dielectric = MakeDiagnostic(
        RtInstrumentationMode::Diagnostic,
        RtSampleStatus::Error,
        diagnosticError.identity.submitted.submissionSerial,
        0u);
    diagnosticError.scene.player.primaryPixelCountAvailable = false;
    diagnosticError.scene.player.primaryPixelCount = 0u;
    diagnosticError.scene.player.primaryVisible = false;
    diagnosticError.benchmarkEligible = false;
    diagnosticError.cpuBenchmarkEligible = false;
    std::string diagnosticErrorJson;
    context.Check(ValidateRtPerformanceEvidence(diagnosticError, error) &&
                      SerializeRtPerformanceEvidenceJson(
                          diagnosticError, diagnosticErrorJson, error) &&
                      diagnosticErrorJson.find("\"dielectric\":{\"status\":\"error\"") !=
                          std::string::npos &&
                      diagnosticErrorJson.find("\"counters\":null") != std::string::npos,
                  "Diagnostic read/reset Error must publish explicitly with null counters");
    diagnosticError.benchmarkEligible = true;
    context.Check(!ValidateRtPerformanceEvidence(diagnosticError, error) &&
                      error == RtEvidenceValidationError::InvalidDiagnosticState,
                  "Diagnostic Error must invalidate the benchmark sample");
    diagnosticError.benchmarkEligible = false;
    diagnosticError.cpuBenchmarkEligible = true;
    context.Check(!ValidateRtPerformanceEvidence(diagnosticError, error) &&
                      error == RtEvidenceValidationError::InvalidDiagnosticState,
                  "CPU admission cannot bypass a Diagnostic ownership fault");

    invalid = shipping;
    invalid.cpuBenchmarkEligible = false;
    context.Check(!ValidateRtPerformanceEvidence(invalid, error) &&
                      error == RtEvidenceValidationError::InconsistentIdentity,
                  "combined benchmark admission requires independent CPU admission");
    invalid = shipping;
    invalid.benchmarkEligible = false;
    invalid.presentation.outcome = RtPresentationOutcome::PresentedNeedsRecreate;
    context.Check(!ValidateRtPerformanceEvidence(invalid, error) &&
                      error == RtEvidenceValidationError::InvalidPresentationState,
                  "CPU-only admission cannot bypass recreation-interrupted presentation");

    invalid = shipping;
    invalid.gpu.status = RtSampleStatus::Pending;
    invalid.benchmarkEligible = true;
    context.Check(!ValidateRtPerformanceEvidence(invalid, error) &&
                      error == RtEvidenceValidationError::InvalidGpuState,
                  "enabled-but-Pending GPU evidence must not enter a complete benchmark sample");

    RtPerformanceEvidenceSnapshot largeIdentity = shipping;
    largeIdentity.identity.submitted.frame.simulationTick = 1'234'567u;
    std::string localizedJson;
    std::string localizedText;
    bool localizedJsonSerialized = false;
    bool localizedTextSerialized = false;
    {
        const ScopedGlobalLocale groupedLocale(
            std::locale(std::locale::classic(), new GroupedNumberPunct));
        localizedJsonSerialized =
            SerializeRtPerformanceEvidenceJson(largeIdentity, localizedJson, error);
        localizedTextSerialized =
            SerializeRtPerformanceEvidenceText(largeIdentity, localizedText, error);
    }
    context.Check(localizedJsonSerialized &&
                      localizedJson.find("\"simulationTick\":1234567,\"frameSlot\":0") !=
                          std::string::npos &&
                      localizedJson.find("\"hostVisibleBytes\":4096") != std::string::npos &&
                      localizedJson.find("1,234,567") == std::string::npos,
                  "canonical JSON numeric tokens must ignore process-global digit grouping");
    context.Check(localizedTextSerialized &&
                      localizedText.find("tick=1234567 slot=0") != std::string::npos &&
                      localizedText.find("1,234,567") == std::string::npos,
                  "canonical text numeric fields must ignore process-global digit grouping");
}

void TestAllocationHookCoverage(TestContext& context)
{
    gAllocationCount = 0u;
    gCountAllocations = true;
    void* scalar = ::operator new(8u);
    void* array = ::operator new[](8u);
    void* nothrowScalar = ::operator new(8u, std::nothrow);
    void* nothrowArray = ::operator new[](8u, std::nothrow);
    void* aligned = ::operator new(64u, std::align_val_t{64u});
    void* alignedArray = ::operator new[](64u, std::align_val_t{64u});
    void* alignedNothrow = ::operator new(64u, std::align_val_t{64u}, std::nothrow);
    void* alignedArrayNothrow = ::operator new[](64u, std::align_val_t{64u}, std::nothrow);
    gCountAllocations = false;
    ::operator delete(scalar);
    ::operator delete[](array);
    ::operator delete(nothrowScalar, std::nothrow);
    ::operator delete[](nothrowArray, std::nothrow);
    ::operator delete(aligned, std::align_val_t{64u});
    ::operator delete[](alignedArray, std::align_val_t{64u});
    ::operator delete(alignedNothrow, std::align_val_t{64u}, std::nothrow);
    ::operator delete[](alignedArrayNothrow, std::align_val_t{64u}, std::nothrow);
    context.Check(gAllocationCount == 8u,
                  "allocation hook must observe scalar, array, aligned and nothrow forms");
}

void TestSourceDependencyFence(TestContext& context)
{
    const std::filesystem::path root = HORDE_RT_SOURCE_DIR;
    const std::filesystem::path header = root / "src/telemetry/RtPerformanceEvidence.h";
    const std::filesystem::path source = root / "src/telemetry/RtPerformanceEvidence.cpp";
    const std::string module = ReadFile(header) + ReadFile(source);
    context.Check(!module.empty(), "pure evidence source fence must read the shared module");
    for (const std::string_view forbidden : {"<vulkan/",
                                             "\"vulkan/",
                                             "\"platform/",
                                             "PresentableTinyRtScene",
                                             "GpuFrameTimer",
                                             "VkResult",
                                             "VkDevice",
                                             "VkCommand"})
    {
        context.Check(module.find(forbidden) == std::string::npos,
                      "pure evidence module must not depend on Vulkan, scene or platform types");
    }

    const std::string sourceList = ReadFile(root / "cmake/HordeRtSources.cmake");
    context.Check(sourceList.find("telemetry/RtPerformanceEvidence.cpp") != std::string::npos,
                  "Windows and Android shared source list must consume the pure implementation");

    const std::array<std::string_view, 4u> canonicalFields{{
        "rtPerformanceEvidence",
        "simulationStepCpuMs",
        "blasRefitRecordCpuMs",
        "traceCopyRecordCpuMs",
    }};
    for (const std::filesystem::directory_entry& entry :
         std::filesystem::recursive_directory_iterator(root / "src/platform"))
    {
        if (!entry.is_regular_file() ||
            (entry.path().extension() != ".cpp" && entry.path().extension() != ".h"))
        {
            continue;
        }
        const std::string platformSource = ReadFile(entry.path());
        for (const std::string_view field : canonicalFields)
        {
            context.Check(platformSource.find(field) == std::string::npos,
                          "platform shells must not duplicate canonical RT evidence field literals");
        }
    }
}

void TestNoAllocationAndOneWayIsolation(TestContext& context)
{
    RtPipelineEvidenceIdentity pipeline = MakePipelineIdentity(
        context, RtInstrumentationMode::Shipping, RtMaterialStrategy::OpaqueFast, 'a');
    RtSceneFrameEvidence scene = MakeSceneEvidence(
        context, RtInstrumentationMode::Shipping, RtMaterialStrategy::OpaqueFast, 'a', 1u);
    RtDiagnosticEvidence diagnostic = MakeDiagnostic(
        RtInstrumentationMode::Shipping, RtSampleStatus::CompiledOut, 0u, 0u);
    RtGpuTimingEvidence gpu = MakeGpu(RtSampleStatus::Disabled, 0u, 0u);
    RtEvidenceValidationError validationError = RtEvidenceValidationError::None;

    struct DeterministicSimulationSentinel
    {
        std::uint64_t tick = 777u;
        std::array<std::uint32_t, 8u> gameplay{{1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u}};
    };
    struct DeterministicRenderInputSentinel
    {
        std::array<std::uint64_t, 8u> shaderAndTransformBits{{
            0x10u, 0x20u, 0x30u, 0x40u, 0x50u, 0x60u, 0x70u, 0x80u}};
    };
    const DeterministicSimulationSentinel simulation{};
    const DeterministicRenderInputSentinel renderInputs{};
    const DeterministicSimulationSentinel simulationBefore = simulation;
    const DeterministicRenderInputSentinel renderBefore = renderInputs;

    RtStageAccumulator accumulator;
    RtStageSampleCollector collector;
    RtEvidenceLifecycle lifecycle;
    RtLifecycleSeeds seeds{};
    seeds.sceneEpoch = 100u;
    seeds.measurementGeneration = 200u;
    RtLifecycleResetEffects effects{};
    context.Check(lifecycle.Initialise(
                      seeds, 1u, RtSampleStatus::CompiledOut, RtSampleStatus::Disabled, effects),
                  "allocation fixture lifecycle must initialise");
    context.Check(collector.Start(101u, 200u), "allocation fixture collector must start");

    gAllocationCount = 0u;
    gCountAllocations = true;
    std::uint64_t checksum = 0u;
    bool operationsSucceeded = true;
    for (std::uint64_t index = 1u; index <= 100'000u; ++index)
    {
        operationsSucceeded = accumulator.Begin() && operationsSucceeded;
        operationsSucceeded =
            accumulator.Accumulate(RtStage::SimulationStep, index, 1u, 0u, 1u) &&
            operationsSucceeded;
        RtStageFrameSample stages{};
        operationsSucceeded = accumulator.Commit(stages) && operationsSucceeded;
        scene.stages = stages;

        RtFrameToken attempt{};
        RtFrameToken recorded{};
        RtSubmittedFrameIdentity submitted{};
        operationsSucceeded =
            lifecycle.BeginRecord(0u, simulation.tick + index, attempt) && operationsSucceeded;
        operationsSucceeded =
            lifecycle.FinishRecord(attempt, MakeRecordedScene(scene), recorded) &&
            operationsSucceeded;
        operationsSucceeded = lifecycle.Submit(recorded, submitted) && operationsSucceeded;
        operationsSucceeded =
            lifecycle.AttachPresentation(submitted, RtPresentationOutcome::Presented) &&
            operationsSucceeded;
        RtPerformanceEvidenceSnapshot completed{};
        operationsSucceeded =
            lifecycle.CompleteFence(
                submitted, MakeSubmittedStages(submitted, scene.stages), diagnostic, gpu, completed) &&
            operationsSucceeded;
        RtPerformanceEvidenceSnapshot byValue = lifecycle.CompletedEvidenceByValue();
        checksum ^= byValue.identity.completionSerial;
        operationsSucceeded =
            ValidateRtPerformanceEvidence(byValue, validationError) && operationsSucceeded;

        if (index <= kRtEvidenceSampleCapacity)
        {
            RtCompletedStageSample collected{};
            collected.identity = byValue.identity;
            collected.stages = byValue.scene.stages;
            collected.benchmarkEligible = true;
            operationsSucceeded = collector.Append(collected) && operationsSucceeded;
        }
        else if (index == kRtEvidenceSampleCapacity + 1u)
        {
            RtStageStatistics statistics{};
            operationsSucceeded =
                collector.Statistics(RtStage::SimulationStep, statistics) && operationsSucceeded;
            checksum ^= statistics.sampleCount;
            operationsSucceeded = collector.Start(101u, 200u) && operationsSucceeded;
        }

        pipeline = byValue.scene.pipeline;
    }
    gCountAllocations = false;
    context.Check(operationsSucceeded,
                  "all operations inside the no-allocation fixture must satisfy their contracts");
    context.Check(gAllocationCount == 0u,
                  "100,000 accumulator/lifecycle/copy/validator/collector operations must allocate zero bytes");
    context.Check(checksum != std::numeric_limits<std::uint64_t>::max() &&
                      pipeline.activeStrategy == RtMaterialStrategy::OpaqueFast,
                  "allocation-free operations must remain observable to the test");
    context.Check(std::memcmp(&simulation, &simulationBefore, sizeof(simulation)) == 0 &&
                      std::memcmp(&renderInputs, &renderBefore, sizeof(renderInputs)) == 0,
                  "radically changing timing observations must not mutate simulation or render inputs");

    RtPerformanceEvidenceSnapshot serializerFailure = lifecycle.CompletedEvidenceByValue();
    serializerFailure.schema = 999u;
    std::string rejected;
    context.Check(!SerializeRtPerformanceEvidenceJson(serializerFailure, rejected, validationError) &&
                      rejected.empty() &&
                      std::memcmp(&simulation, &simulationBefore, sizeof(simulation)) == 0 &&
                      std::memcmp(&renderInputs, &renderBefore, sizeof(renderInputs)) == 0,
                  "serializer failure must remain a one-way observer with no deterministic side effect");
}

void TestUploadedFireLightingEvidence(TestContext& context)
{
    auto snapshot = MakeSnapshot(context, RtInstrumentationMode::Shipping);
    RtEvidenceValidationError error{};
    std::string json;
    context.Check(SerializeRtPerformanceEvidenceJson(snapshot, json, error) &&
                  json.find("fireLighting") == std::string::npos,
                  "historical missing fire upload must not become an invented empty selection");
    RtFireLightingEvidence lights{};
    lights.count = 4u;
    const std::array<std::uint32_t, 4u> ids{{1u, 3u, 4u, 2u}};
    for (std::size_t index = 0u; index < ids.size(); ++index)
        lights.emitters[index] = {ids[index], {{-32.5f + static_cast<float>(index), 0.85f, -15.5f, 0.5f}},
                                 {{1.0f, 0.5f, 0.25f, 0.5f}}};
    snapshot.scene.fireLighting = lights;
    std::ostringstream hostile;
    hostile << std::hex << std::showpos << std::showbase << std::uppercase << std::scientific;
    const auto oldFlags = hostile.flags();
    const auto oldPrecision = hostile.precision();
    WriteRtFireLightingEvidenceJson(hostile, lights);
    context.Check(hostile.str().find("\"stableId\":3") != std::string::npos &&
                  hostile.str().find("+0.") == std::string::npos && hostile.str().find("0X") == std::string::npos &&
                  hostile.flags() == oldFlags && hostile.precision() == oldPrecision,
                  "shared light JSON is valid independent of caller formatting and restores its flags");
    context.Check(SerializeRtPerformanceEvidenceJson(snapshot, json, error) &&
                  json.find("\"fireLighting\":{\"count\":4") != std::string::npos &&
                  json.find("\"stableId\":3") != std::string::npos &&
                  json.find("\"stableId\":4") != std::string::npos,
                  "four exact independent uploaded IDs survive the owning JSON projection");
    for (unsigned corruption = 0u; corruption < 11u; ++corruption)
    {
        auto invalid = lights;
        switch (corruption)
        {
        case 0u: invalid.count = 5u; break;
        case 1u: invalid.emitters[0].stableId = 0u; break;
        case 2u: invalid.emitters[1].stableId = invalid.emitters[0].stableId; break;
        case 3u: invalid.emitters[0].positionStrength[0] = std::numeric_limits<float>::quiet_NaN(); break;
        case 4u: invalid.emitters[0].colourIntensity[0] = std::numeric_limits<float>::infinity(); break;
        case 5u: invalid.emitters[0].colourIntensity[1] = -0.5f; break;
        case 6u: invalid.emitters[0].positionStrength[3] = 0.0f; break;
        case 7u: invalid.emitters[0].colourIntensity[3] = 0.75f; break;
        case 8u: invalid.emitters[0].colourIntensity = {{0.0f, 0.0f, 0.0f, 0.5f}}; break;
        case 9u: invalid.count = 3u; break; // nonzero unused ID/data
        case 10u: invalid.count = 0u; invalid.emitters = {}; invalid.emitters[3].positionStrength[0] = 1.0f; break;
        }
        snapshot.scene.fireLighting = invalid;
        const auto before = snapshot;
        json = "unchanged";
        const bool rejected = !ValidateRtPerformanceEvidence(snapshot, error) &&
            !SerializeRtPerformanceEvidenceJson(snapshot, json, error);
        bool lightingUnchanged = snapshot.scene.fireLighting.has_value() &&
            snapshot.scene.fireLighting->count == before.scene.fireLighting->count;
        for (std::size_t index = 0u; index < lights.emitters.size() && lightingUnchanged; ++index)
        {
            const auto& old = before.scene.fireLighting->emitters[index];
            const auto& current = snapshot.scene.fireLighting->emitters[index];
            // Compare numeric object representations explicitly: the invalid
            // NaN fixture cannot use float equality, and struct padding is not evidence.
            lightingUnchanged = old.stableId == current.stableId &&
                std::memcmp(old.positionStrength.data(), current.positionStrength.data(), sizeof(float) * 4u) == 0 &&
                std::memcmp(old.colourIntensity.data(), current.colourIntensity.data(), sizeof(float) * 4u) == 0;
        }
        context.Check(rejected && json.empty() && lightingUnchanged &&
                      snapshot.identity.submitted.submissionSerial == before.identity.submitted.submissionSerial &&
                      snapshot.identity.completionSerial == before.identity.completionSerial &&
                      snapshot.identity.submitted.frame.sceneEpoch == before.identity.submitted.frame.sceneEpoch &&
                      snapshot.identity.submitted.frame.recordSerial == before.identity.submitted.frame.recordSerial &&
                      snapshot.identity.submitted.frame.simulationTick == before.identity.submitted.frame.simulationTick &&
                      snapshot.presentation.outcome == before.presentation.outcome &&
                      snapshot.cpuBenchmarkEligible == before.cpuBenchmarkEligible &&
                      snapshot.benchmarkEligible == before.benchmarkEligible,
                      "invalid lighting prefix cannot serialize or mutate owning evidence");
    }
    snapshot.scene.fireLighting = RtFireLightingEvidence{};
    context.Check(SerializeRtPerformanceEvidenceJson(snapshot, json, error) &&
                  json.find("\"fireLighting\":{\"count\":0") != std::string::npos,
                  "successful zero-light upload remains explicitly present with a zeroed suffix");
    RtEvidenceLifecycle lifecycle;
    RtLifecycleResetEffects effects;
    RtLifecycleSeeds seeds;
    seeds.sceneEpoch = 1u;
    seeds.measurementGeneration = 1u;
    context.Check(lifecycle.Initialise(seeds, 1u, RtSampleStatus::CompiledOut, RtSampleStatus::Disabled, effects),
                  "fire record-rejection fixture initializes ordinary ownership");
    RtFrameToken attempt{}, recorded{};
    context.Check(lifecycle.BeginRecord(0u, 1u, attempt), "fire record-rejection fixture begins");
    auto invalidRecord = MakeRecordedScene(snapshot.scene);
    invalidRecord.fireLighting->emitters[3].stableId = 4u;
    const auto beforeRecord = lifecycle;
    context.Check(!lifecycle.FinishRecord(attempt, invalidRecord, recorded) && SameBytes(beforeRecord, lifecycle),
                  "bad uploaded suffix cannot claim successful command recording or change the owner");
    context.Check(lifecycle.FinishRecord(attempt, MakeRecordedScene(snapshot.scene), recorded),
                  "the retained attempt can accept a subsequently valid exact empty upload");
}

void TestSubmittedDimensions(TestContext& context)
{
    auto snapshot = MakeSnapshot(context, RtInstrumentationMode::Shipping);
    RtEvidenceValidationError error{}; std::string json;
    context.Check(SerializeRtPerformanceEvidenceJson(snapshot, json, error) &&
        json.find("submittedDimensions") == std::string::npos,
        "historical absence cannot invent submitted dimensions");
    RtFrameDimensionsEvidence d{640, 360, 1280, 720, 0, 640.0f / 360.0f, false, true};
    for (unsigned transform = 0; transform < 8; ++transform) {
        d.presentationTransform = transform;
        d.cameraAspect = RtRecordedCameraAspect(d.internalWidth, d.internalHeight, transform);
        snapshot.scene.dimensions = d;
        context.Check(ValidateRtPerformanceEvidence(snapshot, error), "all real packed surface transforms retain shader-derived aspect");
    }
    d.presentationTransform = 0; d.cameraAspect = 640.0f / 360.0f;
    snapshot.scene.dimensions = d;
    context.Check(SerializeRtPerformanceEvidenceJson(snapshot, json, error) &&
        json.find("\"internalExtent\":[640,360]") != std::string::npos &&
        json.find("\"outputExtent\":[1280,720]") != std::string::npos &&
        json.find("\"dynamicResolutionEnabled\":false") != std::string::npos,
        "completed RT JSON exposes actual pixel tuple and explicit fixed allocation");
    for (unsigned invalid = 0; invalid < 8; ++invalid) {
        auto bad = d;
        switch (invalid) {
        case 0: bad.internalWidth = 0; break;
        case 1: bad.outputHeight = 0; break;
        case 2: bad.outputWidth = 16385; break;
        case 3: bad.internalWidth = 1281; break;
        case 4: bad.presentationTransform = 8; break;
        case 5: bad.cameraAspect += 2e-5f; break;
        case 6: bad.cameraAspect = std::numeric_limits<float>::quiet_NaN(); break;
        case 7: bad.linearBlit = false; break;
        }
        snapshot.scene.dimensions = bad;
        context.Check(!ValidateRtPerformanceEvidence(snapshot, error) &&
            error == RtEvidenceValidationError::InvalidDispatchState,
            "malformed submitted dimensions cannot enter canonical completed evidence");
    }
    d.internalWidth = 639; d.cameraAspect = 639.0f / 360.0f;
    context.Check(ValidRtFrameDimensionsEvidence(d) && !RtRecordedAspectPreserved(d),
        "valid ordinary odd-scale blit is truthfully reported as differing aspect, not declared a standard");
    for (auto mode : {horde::graphics::ReconstructionMode::Temporal, horde::graphics::ReconstructionMode::Fsr,
                      horde::graphics::ReconstructionMode::DlssSuperResolution, horde::graphics::ReconstructionMode::DlssRayReconstruction}) {
        d.reconstruction=mode;
        d.linearBlit=true;
        context.Check(!ValidRtFrameDimensionsEvidence(d),"reconstructed pixels cannot also be attributed to a linear blit");
        d.linearBlit=false;
        snapshot.scene.dimensions=d;
        context.Check(SerializeRtPerformanceEvidenceJson(snapshot,json,error) &&
            json.find(std::string("\"reconstruction\":\"")+horde::graphics::ReconstructionName(mode)+"\"")!=std::string::npos,
            "completed submissions identify the vendor or portable dispatch at scaled extents");
    }
}

void TestUploadedQualityEvidence(TestContext& context)
{
    auto snapshot = MakeSnapshot(context, RtInstrumentationMode::Shipping);
    RtEvidenceValidationError error{};
    std::string json;
    context.Check(SerializeRtPerformanceEvidenceJson(snapshot, json, error) &&
        json.find("shadowQuality") == std::string::npos && json.find("fireQuality") == std::string::npos,
        "legacy absent uploads must not acquire fabricated default budgets");
    for (const auto fire : {RtFireQualityEvidence{RtFireQuality::Low, 2u, 1u},
         RtFireQualityEvidence{RtFireQuality::Mobile, 4u, 1u}, RtFireQualityEvidence{RtFireQuality::High, 10u, 2u}})
    {
        snapshot.scene.fireQuality = fire;
        context.Check(ValidateRtPerformanceEvidence(snapshot, error), "all three exact uploaded fire budgets admitted");
        snapshot.scene.fireQuality->volumeSteps++;
        context.Check(!ValidateRtPerformanceEvidence(snapshot, error), "wrong uploaded fire steps rejected");
    }
    snapshot.scene.fireQuality = RtFireQualityEvidence{RtFireQuality::Low, 2u, 1u};
    snapshot.scene.shadowQuality = RtShadowQualityEvidence{RtShadowMode::Higher, 4u, 2u, 0u};
    context.Check(SerializeRtPerformanceEvidenceJson(snapshot, json, error) &&
        json.find("\"localPrimarySamples\":4") != std::string::npos &&
        json.find("\"quality\":\"Low\"") != std::string::npos &&
        json.find("\"reflectedVolumeSteps\":2") != std::string::npos,
        "serialized budgets are copied owning values and genuine reflected evaluations");
    snapshot.scene.pipeline.dielectricQuality = RtDielectricQuality::Mobile;
    context.Check(!ValidateRtPerformanceEvidence(snapshot, error), "Mobile cannot certify High four-sample shadow budget");
    snapshot.scene.pipeline.dielectricQuality = RtDielectricQuality::High;
    context.Check(ValidateRtPerformanceEvidence(snapshot, error), "High exact higher shadow budget admitted");
    snapshot.scene.shadowQuality->reserved = 1u;
    context.Check(!ValidateRtPerformanceEvidence(snapshot, error), "nonzero shadow reserved word rejected");
    snapshot.scene.shadowQuality = RtShadowQualityEvidence{static_cast<RtShadowMode>(255u), 1u, 1u, 0u};
    context.Check(!ValidateRtPerformanceEvidence(snapshot, error), "unknown shadow mode rejected");
    snapshot.scene.shadowQuality = RtShadowQualityEvidence{RtShadowMode::DiagnosticLegacy, 4u, 2u, 0u};
    context.Check(ValidateRtPerformanceEvidence(snapshot, error), "explicit legacy Max resolved budget remains named");
    snapshot.scene.shadowQuality = RtShadowQualityEvidence{RtShadowMode::Current, 1u, 1u, 0u};
    snapshot.scene.fireQuality = RtFireQualityEvidence{static_cast<RtFireQuality>(255u), 2u, 1u};
    context.Check(!ValidateRtPerformanceEvidence(snapshot, error), "unknown fire tier rejected");
}
} // namespace

int main()
{
    TestContext context;
    TestExecutionModeEvidence(context);
    TestFixedTextAndEnums(context);
    TestSubmittedDimensions(context);
    TestUploadedQualityEvidence(context);
    TestUploadedFireLightingEvidence(context);
    TestStageAccumulatorAndConversion(context);
    TestSharedDurationStatistics(context);
    TestExternalStageSampleCollectionCore(context);
    TestBoundedCollector(context);
    TestLifecycleAssociationAndTransactions(context);
    TestLifecycleResetTableAndExhaustion(context);
    TestGpuToggleRetainedCompletionStatus(context);
    TestMeasurementEligibility(context);
    TestDiagnosticFirstSubmittedCompletion(context);
    TestDiagnosticFaultLatchAcrossOutstandingSlots(context);
    TestDiagnosticResetFailure(context);
    TestValidatorAndSerializers(context);
    TestSourceDependencyFence(context);
    TestAllocationHookCoverage(context);
    TestNoAllocationAndOneWayIsolation(context);

    if (context.failures == 0)
    {
        std::cout << "Immutable RT performance evidence tests passed.\n";
    }
    return context.failures == 0 ? 0 : 1;
}

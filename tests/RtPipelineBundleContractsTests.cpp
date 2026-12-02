#include "vulkan/raytracing/RtPipelineBundleContracts.h"
#include "vulkan/raytracing/RtPipelineVariantProvider.h"
#include "vulkan/raytracing/RtSceneAbi.generated.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace horde::vulkan::raytracing;

bool Require(bool condition, std::string_view message)
{
    if (!condition) { std::cerr << message << '\n'; }
    return condition;
}

std::array<RtPipelineVariantArtifact, 2u> ResolveCompiledPair(
    const horde::vulkan::RtExecutionBackend executionBackend =
        horde::vulkan::RtExecutionBackend::RayTracingPipeline)
{
    const auto& provider = RtPipelineVariantProvider::Compiled(executionBackend);
    const auto opaque = provider.ResolveExact(
        {provider.request().instrumentation, provider.request().quality,
         RtMaterialStrategy::OpaqueFast, executionBackend});
    const auto generic = provider.ResolveExact(
        {provider.request().instrumentation, provider.request().quality,
         RtMaterialStrategy::GenericDielectric, executionBackend});
    if (!opaque || !generic) { throw std::runtime_error("compiled fixture pair is incomplete"); }
    return {*opaque, *generic};
}

} // namespace

int main()
{
    bool ok = true;

    RtPipelineBundlePreflight generatedPath{};
    std::string pathFailure;
    using horde::vulkan::RtExecutionBackend;
#if HORDE_RT_WINDOWS_PATH_TRACING
    ok &= Require(ResolveCompiledRtPipelineBundlePreflight(generatedPath, pathFailure,
                      RtExecutionBackend::RayTracingPipeline, true) &&
                      generatedPath.request.pathTracing &&
                      generatedPath.strategies[0].canonicalKey == "windows_path_trace" &&
                      generatedPath.strategies[1].canonicalKey == "windows_path_trace" &&
                      generatedPath.strategies[0].words.data() == generatedPath.strategies[1].words.data() &&
                      generatedPath.descriptorIo.bindingCount == 37u &&
                      generatedPath.descriptorIo.storageImageDescriptorCount == 10u &&
                      generatedPath.descriptorIo.descriptorWriteCount == 37u &&
                      !generatedPath.descriptorIo.diagnosticIo.allocateBuffer,
                  "explicit Windows path tracing must resolve its embedded raygen and extended guide layout");
#else
    ok &= Require(!ResolveCompiledRtPipelineBundlePreflight(generatedPath, pathFailure,
                      RtExecutionBackend::RayTracingPipeline, true) && !pathFailure.empty(),
                  "builds without the Windows path tracer must decline path tracing before ownership");
#endif
    ok &= Require(!ResolveCompiledRtPipelineBundlePreflight(generatedPath, pathFailure,
                      RtExecutionBackend::RayQueryCompute, true) && !pathFailure.empty(),
                  "path tracing must not replace the independent RayQueryCompute backend");

    for (const auto mode : {RtReconstructionGuideMode::Temporal, RtReconstructionGuideMode::Dlss}) {
        const auto guides = TryMakeRtDescriptorIoContract(RtInstrumentation::Shipping, mode);
        const std::size_t guideCount = mode == RtReconstructionGuideMode::Temporal ? 3u : 9u;
        ok &= Require(guideCount == RtReconstructionGuideCount(mode),
                      "portable temporal rendering must only reserve HDR, depth, and packed motion guides");
        ok &= Require(guides && guides->bindingCount == 28u + guideCount &&
                          guides->storageImageDescriptorCount == 1u + guideCount &&
                          guides->storageBufferDescriptorCount == 16u &&
                          guides->descriptorWriteCount == guides->bindingCount,
                      "guide layouts must reserve the exact image count and one frame buffer");
        if (!guides) continue;
        for (std::size_t index = 0u; index < guideCount; ++index) {
            const auto image = guides->bindings[27u + index];
            ok &= Require(image.binding == kRtReconstructionGuideFirstBinding + index &&
                              image.kind == RtDescriptorResourceKind::StorageImage,
                          "guide images must retain their storage-image bindings");
        }
        const auto input = guides->bindings[guides->bindingCount - 1u];
        ok &= Require(input.binding == kRtReconstructionGuideFrameBinding &&
                          input.kind == RtDescriptorResourceKind::StorageBuffer,
                      "both guide layouts must use the same frame buffer binding");
    }

    for (const auto backend : {RtExecutionBackend::RayTracingPipeline, RtExecutionBackend::RayQueryCompute}) {
        RtPipelineBundlePreflight guided{};
        std::string failure;
#if HORDE_RT_COMPILED_GUIDE_MODE
        constexpr auto compiledMode = static_cast<RtReconstructionGuideMode>(HORDE_RT_COMPILED_GUIDE_MODE);
        ok &= Require(ResolveCompiledRtPipelineBundlePreflight(guided, failure, backend, false, compiledMode) &&
                          guided.request.reconstructionGuides == compiledMode &&
                          guided.strategies[1].key.executionBackend == backend &&
                          guided.strategies[1].key.material == RtMaterialStrategy::GenericDielectric &&
                          guided.strategies[0].words.data() == guided.strategies[1].words.data() &&
                          guided.descriptorIo.storageImageDescriptorCount == 1u + RtReconstructionGuideCount(compiledMode),
                      failure.empty() ? "guided ordinary rendering must resolve its real hardware stage" : failure);
#else
        ok &= Require(!ResolveCompiledRtPipelineBundlePreflight(
                          guided, failure, backend, false, RtReconstructionGuideMode::Temporal) && !failure.empty(),
                      "an ordinary build must decline optional guide requests");
#endif
    }

    const auto shipping = TryMakeRtDescriptorIoContract(RtInstrumentation::Shipping);
    const auto diagnostic = TryMakeRtDescriptorIoContract(RtInstrumentation::Diagnostic);
    ok &= Require(shipping.has_value() && diagnostic.has_value(),
                  "both instrumentation plans must exist");
    if (shipping && diagnostic) {
        ok &= Require(shipping->bindingCount == 27u &&
                          shipping->storageImageDescriptorCount == 1u &&
                          shipping->storageBufferDescriptorCount == 15u &&
                          shipping->combinedImageSamplerDescriptorCount == 10u &&
                          shipping->descriptorWriteCount == 27u,
                      "Shipping must use the exact 0-21,23-27/15-storage/10-sampler/27-write plan");
        ok &= Require(shipping->diagnosticAvailability ==
                              RtDiagnosticAvailability::CompiledOut &&
                          !shipping->diagnosticIo.allocateBuffer &&
                          !shipping->diagnosticIo.descriptorInfo &&
                          !shipping->diagnosticIo.descriptorWrite &&
                          !shipping->diagnosticIo.priorFrameRead &&
                          !shipping->diagnosticIo.zeroReset &&
                          !shipping->diagnosticIo.shaderWriteBarrier,
                      "Shipping must compile every diagnostic resource and IO action out");
        ok &= Require(diagnostic->bindingCount == 28u &&
                          diagnostic->storageImageDescriptorCount == 1u &&
                          diagnostic->storageBufferDescriptorCount == 16u &&
                          diagnostic->combinedImageSamplerDescriptorCount == 10u &&
                          diagnostic->descriptorWriteCount == 28u,
                      "Diagnostic must use the exact 0-27/16-storage/10-sampler/28-write plan");
        ok &= Require(diagnostic->diagnosticAvailability ==
                              RtDiagnosticAvailability::Available &&
                          diagnostic->diagnosticIo.allocateBuffer &&
                          diagnostic->diagnosticIo.descriptorInfo &&
                          diagnostic->diagnosticIo.descriptorWrite &&
                          diagnostic->diagnosticIo.priorFrameRead &&
                          diagnostic->diagnosticIo.zeroReset &&
                          diagnostic->diagnosticIo.shaderWriteBarrier,
                      "Diagnostic must retain the exact counter IO route");
        constexpr std::array<std::uint32_t, 27u> expectedShipping{
            0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u,
            12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 23u, 24u, 25u, 26u, 27u,
        };
        for (std::size_t index = 0u; index < expectedShipping.size(); ++index) {
            ok &= Require(shipping->bindings[index].binding == expectedShipping[index],
                          "Shipping bindings must preserve the non-contiguous 0-21,23-27 roster");
        }
        for (std::uint32_t index = 0u; index < diagnostic->bindingCount; ++index) {
            ok &= Require(diagnostic->bindings[index].binding == index,
                          "Diagnostic bindings must use the contiguous 0-27 interface");
        }
        ok &= Require(shipping->bindings[22u].kind ==
                          RtDescriptorResourceKind::StorageBuffer &&
                          shipping->bindings[23u].kind ==
                          RtDescriptorResourceKind::StorageBuffer &&
                          diagnostic->bindings[22u].kind ==
                          RtDescriptorResourceKind::StorageBuffer,
                      "bindings 22, 23 and 24 must remain storage-buffer ABI entries");
        ok &= Require(shipping->bindings[25u].binding == kRtBindingQualityControls &&
                          shipping->bindings[25u].kind == RtDescriptorResourceKind::StorageBuffer &&
                          diagnostic->bindings[26u].binding == kRtBindingQualityControls &&
                          diagnostic->bindings[26u].kind == RtDescriptorResourceKind::StorageBuffer,
                      "both instruments append one quality SSBO without reviving diagnostic22");
        ok &= Require(shipping->bindings[26u].binding == kRtBindingWaterContactRipple &&
                          shipping->bindings[26u].kind == RtDescriptorResourceKind::StorageBuffer &&
                          diagnostic->bindings[27u].binding == kRtBindingWaterContactRipple &&
                          diagnostic->bindings[27u].kind == RtDescriptorResourceKind::StorageBuffer,
                      "both pipelines append one owned water-ripple SSBO at binding27");
        ok &= Require(shipping->bindings[24u].binding == kRtBindingEnvironmentTexture &&
                      shipping->bindings[24u].kind == RtDescriptorResourceKind::CombinedImageSampler &&
                      diagnostic->bindings[25u].kind == RtDescriptorResourceKind::CombinedImageSampler,
                      "environment25 is one combined image sampler in both instrumentation contracts");
        const RtSampledDescriptorLimits exactLimits{10u,10u,10u,10u};
        ok &= Require(ValidateRtSampledDescriptorLimits(*shipping,exactLimits) &&
                      ValidateRtSampledDescriptorLimits(*diagnostic,exactLimits),
                      "both descriptor plans fit the exact ten sampler/image boundary");
        for (const auto limits : {RtSampledDescriptorLimits{9u,10u,10u,10u},
                                  RtSampledDescriptorLimits{10u,9u,10u,10u},
                                  RtSampledDescriptorLimits{10u,10u,9u,10u},
                                  RtSampledDescriptorLimits{10u,10u,10u,9u}})
            ok &= Require(!ValidateRtSampledDescriptorLimits(*shipping,limits) &&
                          !ValidateRtSampledDescriptorLimits(*diagnostic,limits),
                          "one deficient stage/set sampler/image limit rejects environment admission");
    }
    ok &= Require(!TryMakeRtDescriptorIoContract(static_cast<RtInstrumentation>(99)).has_value(),
                  "invalid instrumentation must not inherit a nearby descriptor plan");
    ok &= Require(sizeof(RtDielectricDiagnostics) == 176u &&
                      alignof(RtDielectricDiagnostics) == 16u &&
                      kRtDielectricDiagnosticsSchema1FieldCount == 41u &&
                      offsetof(RtDielectricDiagnostics, primaryRewardBodyPixelCount) +
                              sizeof(std::uint32_t) ==
                          kRtDielectricDiagnosticsSchema1FieldCount * sizeof(std::uint32_t),
                  "schema-1 diagnostic ABI must remain 176-byte/16-byte/41-field");
    const RtDielectricDiagnostics allZeroShippingFixture{};
    ok &= Require(allZeroShippingFixture.transportOverflowCount == 0u && shipping &&
                      shipping->diagnosticAvailability == RtDiagnosticAvailability::CompiledOut,
                  "all-zero Shipping scalars must remain unavailable, not valid measurements");
    ok &= Require(ToString(RtDiagnosticAvailability::CompiledOut) == "CompiledOut" &&
                      ToString(RtDiagnosticAvailability::Available) == "Available" &&
                      ToString(RtDiagnosticAvailability::Unavailable) == "Unavailable",
                  "diagnostic availability must have explicit stable report values");

    const auto& provider = RtPipelineVariantProvider::Compiled();
    auto pair = ResolveCompiledPair();
    RtPipelineBundlePreflight preflight{};
    std::string failureKey;
    ok &= Require(ValidateRtPipelineBundlePreflight(provider.request(), pair,
                                                    preflight, failureKey),
                  "the exact compiled selected pair must pass full preflight");
    ok &= Require(failureKey.empty() && preflight.request == provider.request() &&
                      preflight.strategies[0].key.material == RtMaterialStrategy::OpaqueFast &&
                      preflight.strategies[1].key.material ==
                          RtMaterialStrategy::GenericDielectric,
                  "preflight must retain one ownership-matched ordered material pair");
    if (shipping) {
        ok &= Require(preflight.descriptorIo.instrumentation == shipping->instrumentation,
                      "preflight must carry the matching descriptor/IO authority");
    }
    for (const auto& record : pair) {
        ok &= Require(!record.artifactPath.empty() && record.expectedWordCount == record.words.size() &&
                          record.spirvSha256.size() == 64u &&
                          record.includeSha256.size() == 64u,
                      "provider records must carry complete frozen catalog metadata");
    }

    RtPipelineBundlePreflight compiledPreflight{};
    ok &= Require(ResolveCompiledRtPipelineBundlePreflight(compiledPreflight, failureKey) &&
                      failureKey.empty() &&
                      compiledPreflight.request.executionBackend ==
                          horde::vulkan::RtExecutionBackend::RayTracingPipeline &&
                      compiledPreflight.strategies[0].key.executionBackend ==
                          horde::vulkan::RtExecutionBackend::RayTracingPipeline &&
                      compiledPreflight.strategies[1].key.executionBackend ==
                          horde::vulkan::RtExecutionBackend::RayTracingPipeline,
                  "default production preflight must independently resolve the exact RTP pair");

    const auto computePair = ResolveCompiledPair(
        horde::vulkan::RtExecutionBackend::RayQueryCompute);
    RtPipelineBundlePreflight computePreflight{};
    ok &= Require(ResolveCompiledRtPipelineBundlePreflight(
                      computePreflight, failureKey,
                      horde::vulkan::RtExecutionBackend::RayQueryCompute) &&
                      failureKey.empty() &&
                      computePreflight.request.executionBackend ==
                          horde::vulkan::RtExecutionBackend::RayQueryCompute &&
                      computePreflight.strategies[0].key.executionBackend ==
                          horde::vulkan::RtExecutionBackend::RayQueryCompute &&
                      computePreflight.strategies[1].key.executionBackend ==
                          horde::vulkan::RtExecutionBackend::RayQueryCompute &&
                      computePreflight.descriptorIo.instrumentation ==
                          compiledPreflight.descriptorIo.instrumentation &&
                      computePreflight.descriptorIo.bindingCount ==
                          compiledPreflight.descriptorIo.bindingCount &&
                      computePreflight.descriptorIo.diagnosticAvailability ==
                          compiledPreflight.descriptorIo.diagnosticAvailability &&
                      computePreflight.strategies[0].canonicalKey ==
                          "rayquery_compute_shipping_mobile_opaque_fast" &&
                      computePreflight.strategies[1].canonicalKey ==
                          "rayquery_compute_shipping_mobile_generic_dielectric",
                  "compute production preflight must resolve its exact two-entry strategy pair");

    const auto computeRequest = computePreflight.request;
    ok &= Require(!ValidateRtPipelineBundlePreflight(computeRequest, pair, preflight, failureKey),
                  "compute request must reject a raygen-only pair");
    ok &= Require(!ValidateRtPipelineBundlePreflight(
                      provider.request(), computePair, preflight, failureKey) &&
                      failureKey == "shipping_mobile_opaque_fast",
                  "RTP request must reject a compute-only pair without cross-stage fallback");
    auto invalidBackendRequest = provider.request();
    invalidBackendRequest.executionBackend = static_cast<horde::vulkan::RtExecutionBackend>(99);
    ok &= Require(!ValidateRtPipelineBundlePreflight(invalidBackendRequest, pair, preflight, failureKey),
                  "invalid backend request must fail closed");

    auto disguisedRaygen = pair;
    for (auto& record : disguisedRaygen) {
        record.key.executionBackend = horde::vulkan::RtExecutionBackend::RayQueryCompute;
    }
    disguisedRaygen[0].canonicalKey = "rayquery_compute_shipping_mobile_opaque_fast";
    disguisedRaygen[0].artifactPath = "src/vulkan/raytracing/variants/rayquery_compute_shipping_mobile_opaque_fast.inc";
    disguisedRaygen[1].canonicalKey = "rayquery_compute_shipping_mobile_generic_dielectric";
    disguisedRaygen[1].artifactPath = "src/vulkan/raytracing/variants/rayquery_compute_shipping_mobile_generic_dielectric.inc";
    ok &= Require(!ValidateRtPipelineBundlePreflight(computeRequest, disguisedRaygen, preflight, failureKey),
                  "compute metadata must not disguise raygen execution-model bytes");

    auto disguisedCompute = computePair;
    for (auto& record : disguisedCompute) {
        record.key.executionBackend = horde::vulkan::RtExecutionBackend::RayTracingPipeline;
    }
    disguisedCompute[0].canonicalKey = "shipping_mobile_opaque_fast";
    disguisedCompute[0].artifactPath =
        "src/vulkan/raytracing/variants/shipping_mobile_opaque_fast.inc";
    disguisedCompute[1].canonicalKey = "shipping_mobile_generic_dielectric";
    disguisedCompute[1].artifactPath =
        "src/vulkan/raytracing/variants/shipping_mobile_generic_dielectric.inc";
    ok &= Require(!ValidateRtPipelineBundlePreflight(
                      provider.request(), disguisedCompute, preflight, failureKey),
                  "RTP metadata must not disguise compute execution-model bytes");

    const std::array<RtPipelineVariantArtifact, 1u> missingGeneric{pair[0]};
    ok &= Require(!ValidateRtPipelineBundlePreflight(provider.request(), missingGeneric,
                                                     preflight, failureKey) &&
                      failureKey == "shipping_mobile_generic_dielectric",
                  "missing second strategy must fail with its exact canonical key");
    const std::array<RtPipelineVariantArtifact, 2u> duplicateOpaque{pair[0], pair[0]};
    ok &= Require(!ValidateRtPipelineBundlePreflight(provider.request(), duplicateOpaque,
                                                     preflight, failureKey) &&
                      failureKey == "shipping_mobile_opaque_fast",
                  "duplicate strategy must fail with the duplicated exact canonical key");

    auto wrongCanonical = pair;
    wrongCanonical[0].canonicalKey = "shipping_mobile_generic_dielectric";
    ok &= Require(!ValidateRtPipelineBundlePreflight(provider.request(), wrongCanonical,
                                                     preflight, failureKey) &&
                      failureKey == "shipping_mobile_opaque_fast",
                  "wrong canonical metadata must fail with the requested key");
    auto staleHash = pair;
    staleHash[0].spirvSha256 =
        "0000000000000000000000000000000000000000000000000000000000000000";
    ok &= Require(!ValidateRtPipelineBundlePreflight(provider.request(), staleHash,
                                                     preflight, failureKey) &&
                      failureKey == "shipping_mobile_opaque_fast",
                  "stale raw hash metadata must fail before ownership");
    auto emptyWords = pair;
    emptyWords[0].words = {};
    ok &= Require(!ValidateRtPipelineBundlePreflight(provider.request(), emptyWords,
                                                     preflight, failureKey) &&
                      failureKey == "shipping_mobile_opaque_fast",
                  "empty provider words must fail before ownership");
    auto wrongWordCount = pair;
    --wrongWordCount[0].expectedWordCount;
    ok &= Require(!ValidateRtPipelineBundlePreflight(provider.request(), wrongWordCount,
                                                     preflight, failureKey) &&
                      failureKey == "shipping_mobile_opaque_fast",
                  "stale word-count metadata must fail before ownership");
    auto crossPolicy = pair;
    crossPolicy[0].key.quality = DielectricQuality::High;
    ok &= Require(!ValidateRtPipelineBundlePreflight(provider.request(), crossPolicy,
                                                     preflight, failureKey) &&
                      failureKey == "shipping_mobile_opaque_fast",
                  "cross-policy input must fail against the exact requested key");
    auto crossInstrumentation = pair;
    crossInstrumentation[0].hasDiagnosticsBinding = true;
    ok &= Require(!ValidateRtPipelineBundlePreflight(provider.request(), crossInstrumentation,
                                                     preflight, failureKey) &&
                      failureKey == "shipping_mobile_opaque_fast",
                  "cross-instrumentation reflection metadata must fail closed");

    std::vector<std::byte> misalignedStorage(pair[0].words.size_bytes() + 1u);
    auto unalignedWords = pair;
    unalignedWords[0].words = std::span<const std::uint32_t>(
        reinterpret_cast<const std::uint32_t*>(misalignedStorage.data() + 1u),
        pair[0].words.size());
    ok &= Require(!ValidateRtPipelineBundlePreflight(provider.request(), unalignedWords,
                                                     preflight, failureKey) &&
                      failureKey == "shipping_mobile_opaque_fast",
                  "unaligned word storage must fail before any SPIR-V read");

    return ok ? 0 : 1;
}

#include "platform/windows/WindowsFsr.h"

#include "vulkan/raytracing/RtReconstructionGuides.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <softpub.h>
#include <wincrypt.h>
#include <wintrust.h>

#include <ffx_api.h>
#include <ffx_upscale.h>
#include <vk/ffx_api_vk.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <cwchar>
#include <iostream>
#include <utility>

namespace horde::platform::windows {
namespace {

using vulkan::raytracing::RtReconstructionFrame;
using vulkan::raytracing::RtReconstructionImage;

bool EqualExtent(VkExtent2D a, VkExtent2D b) noexcept
{
    return a.width == b.width && a.height == b.height;
}

bool IsAmdSigned(const std::filesystem::path& path)
{
    WINTRUST_FILE_INFO file{};
    file.cbStruct = sizeof(file);
    file.pcwszFilePath = path.c_str();
    WINTRUST_DATA trust{};
    trust.cbStruct = sizeof(trust);
    trust.dwUIChoice = WTD_UI_NONE;
    trust.fdwRevocationChecks = WTD_REVOKE_NONE;
    trust.dwUnionChoice = WTD_CHOICE_FILE;
    trust.pFile = &file;
    trust.dwStateAction = WTD_STATEACTION_VERIFY;
    trust.dwProvFlags = WTD_CACHE_ONLY_URL_RETRIEVAL;
    GUID action = WINTRUST_ACTION_GENERIC_VERIFY_V2;
    const auto status = WinVerifyTrust(nullptr, &action, &trust);
    bool amd = false;
    if (status == ERROR_SUCCESS)
    {
        auto* provider = WTHelperProvDataFromStateData(trust.hWVTStateData);
        auto* signer = provider ? WTHelperGetProvSignerFromChain(provider, 0, FALSE, 0) : nullptr;
        if (signer && signer->csCertChain && signer->pasCertChain[0].pCert)
        {
            wchar_t subject[128]{};
            if (CertGetNameStringW(signer->pasCertChain[0].pCert, CERT_NAME_ATTR_TYPE, 0,
                    const_cast<char*>(szOID_COMMON_NAME), subject, static_cast<DWORD>(std::size(subject))) > 1)
                amd = std::wcscmp(subject, L"Advanced Micro Devices") == 0 ||
                      std::wcscmp(subject, L"Advanced Micro Devices, Inc.") == 0;
        }
    }
    trust.dwStateAction = WTD_STATEACTION_CLOSE;
    WinVerifyTrust(nullptr, &action, &trust);
    return amd;
}

FfxApiResource MakeImageResource(const RtReconstructionImage& image, bool output)
{
    VkImageCreateInfo description{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    description.imageType = VK_IMAGE_TYPE_2D;
    description.format = image.format;
    description.extent = {image.extent.width, image.extent.height, 1u};
    description.mipLevels = 1u;
    description.arrayLayers = 1u;
    description.usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    const auto state = output ? FFX_API_RESOURCE_STATE_UNORDERED_ACCESS :
                                FFX_API_RESOURCE_STATE_PIXEL_COMPUTE_READ;
    return ffxApiGetResourceVK(image.image, ffxApiGetImageResourceDescriptionVK(image.image, description, 0u), state);
}

bool CheckFsr(ffxReturnCode_t result, const char* operation, std::string& diagnostic)
{
    if (result == FFX_API_RETURN_OK) return true;
    diagnostic = std::string("AMD FSR ") + operation + " failed (SDK code " + std::to_string(result) + ").";
    return false;
}

} // namespace

bool WindowsFsrDeviceFeatures::Enable(VkPhysicalDevice physicalDevice, VkPhysicalDeviceFeatures& enabledCore,
                                     std::vector<const char*>& extensions, std::string& diagnostic)
{
    VkFormatProperties internalFormat{};
    vkGetPhysicalDeviceFormatProperties(physicalDevice, VK_FORMAT_R16G16B16A16_UNORM, &internalFormat);
    if ((internalFormat.optimalTilingFeatures & VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT) == 0u)
    {
        diagnostic = "AMD FSR requires Vulkan R16G16B16A16_UNORM storage-image support.";
        return false;
    }
    std::uint32_t count = 0;
    if (vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, &count, nullptr) != VK_SUCCESS)
    {
        diagnostic = "AMD FSR could not enumerate Vulkan device extensions.";
        return false;
    }
    std::vector<VkExtensionProperties> available(count);
    if (vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, &count, available.data()) != VK_SUCCESS)
    {
        diagnostic = "AMD FSR could not read Vulkan device extensions.";
        return false;
    }
    VkPhysicalDeviceFeatures2 support{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &vk11};
    vk11.pNext = &vk12;
    vk12.pNext = &subgroup;
    subgroup.pNext = &dotProduct;
    dotProduct.pNext = &cooperative;
    cooperative.pNext = &derivatives;
#ifdef VK_EXT_shader_float8
    derivatives.pNext = &float8;
#endif
    vkGetPhysicalDeviceFeatures2(physicalDevice, &support);
    enabledCore.shaderInt16 = support.features.shaderInt16;
    enabledCore.shaderInt64 = support.features.shaderInt64;
    enabledCore.shaderImageGatherExtended = support.features.shaderImageGatherExtended;
    enabledCore.shaderStorageImageReadWithoutFormat = support.features.shaderStorageImageReadWithoutFormat;
    enabledCore.shaderStorageImageWriteWithoutFormat = support.features.shaderStorageImageWriteWithoutFormat;
    vk12.pNext = nullptr;
    auto** next = &vk12.pNext;
    const auto append = [&](const char* extension, auto& feature, bool supported) {
        if (!supported || std::none_of(available.begin(), available.end(), [extension](const auto& item) {
            return std::strcmp(item.extensionName, extension) == 0;
        })) return false;
        if (std::none_of(extensions.begin(), extensions.end(), [extension](const char* item) {
            return std::strcmp(item, extension) == 0;
        })) extensions.push_back(extension);
        feature.pNext = nullptr;
        *next = &feature;
        next = &feature.pNext;
        return true;
    };
    // Analytical providers use core capabilities. Newer compatible AMD GPUs
    // also expose the features needed by the ML provider selected by the SDK.
    append(VK_EXT_SUBGROUP_SIZE_CONTROL_EXTENSION_NAME, subgroup, subgroup.subgroupSizeControl != 0);
    append(VK_KHR_SHADER_INTEGER_DOT_PRODUCT_EXTENSION_NAME, dotProduct, dotProduct.shaderIntegerDotProduct != 0);
    const bool hasCooperative = append(VK_KHR_COOPERATIVE_MATRIX_EXTENSION_NAME, cooperative,
                                        cooperative.cooperativeMatrix != 0);
    append(VK_KHR_COMPUTE_SHADER_DERIVATIVES_EXTENSION_NAME, derivatives,
           derivatives.computeDerivativeGroupLinear != 0 || derivatives.computeDerivativeGroupQuads != 0);
#ifdef VK_EXT_shader_float8
    append(VK_EXT_SHADER_FLOAT8_EXTENSION_NAME, float8, hasCooperative && float8.shaderFloat8 != 0 &&
           float8.shaderFloat8CooperativeMatrix != 0);
#else
    (void)hasCooperative;
#endif
    return true;
}

struct WindowsFsr::State {
    FsrQuality quality;
    std::filesystem::path runtimeDirectory;
    HMODULE loader = nullptr;
    HMODULE effect = nullptr;
    PfnFfxCreateContext create = nullptr;
    PfnFfxDestroyContext destroy = nullptr;
    PfnFfxQuery query = nullptr;
    PfnFfxDispatch dispatch = nullptr;
    ffxContext context = nullptr;
    ffxCreateBackendVKDesc backend{};
    ffxCreateContextDescUpscaleVersion version{};
    ffxCreateContextDescUpscale descriptor{};
    std::string activeVersion;
    VkExtent2D render{};
    VkExtent2D output{};
    std::int32_t jitterPhaseCount = 0;
    std::uint64_t presented = 0u;
    bool recorded = false;

    State(FsrQuality mode, std::filesystem::path directory)
        : quality(mode), runtimeDirectory(std::move(directory)) {}

    ~State()
    {
        if (context) destroy(&context, nullptr);
        if (loader) FreeLibrary(loader);
        if (effect) FreeLibrary(effect);
    }
};

WindowsFsr::WindowsFsr(FsrQuality quality, std::filesystem::path runtimeDirectory)
    : state_(std::make_unique<State>(quality, std::move(runtimeDirectory))) {}

WindowsFsr::~WindowsFsr() = default;

bool WindowsFsr::Initialise(VkPhysicalDevice physicalDevice, VkDevice device, std::string& diagnostic)
{
    auto& state = *state_;
    if (!physicalDevice || !device || !state.runtimeDirectory.is_absolute())
    {
        diagnostic = "AMD FSR requires a Vulkan device and an absolute HORDE_RT_FSR_RUNTIME_DIR.";
        return false;
    }
    const auto effectPath = state.runtimeDirectory / L"amd_fidelityfx_upscaler_vk.dll";
    const auto loaderPath = state.runtimeDirectory / L"amd_fidelityfx_loader_vk.dll";
    if (!IsAmdSigned(effectPath) || !IsAmdSigned(loaderPath))
    {
        diagnostic = "AMD FSR requires the signed Vulkan upscaler and loader from the AMD FSR SDK.";
        return false;
    }
    constexpr DWORD loadFlags = LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32;
    // Resolve the exact effect first so AMD's loader selects this runtime.
    state.effect = LoadLibraryExW(effectPath.c_str(), nullptr, loadFlags);
    if (state.effect) state.loader = LoadLibraryExW(loaderPath.c_str(), nullptr, loadFlags);
    if (!state.loader)
    {
        diagnostic = "AMD FSR could not load the signed Vulkan SDK DLLs.";
        return false;
    }
    state.create = reinterpret_cast<PfnFfxCreateContext>(GetProcAddress(state.loader, "ffxCreateContext"));
    state.destroy = reinterpret_cast<PfnFfxDestroyContext>(GetProcAddress(state.loader, "ffxDestroyContext"));
    state.query = reinterpret_cast<PfnFfxQuery>(GetProcAddress(state.loader, "ffxQuery"));
    state.dispatch = reinterpret_cast<PfnFfxDispatch>(GetProcAddress(state.loader, "ffxDispatch"));
    if (!state.create || !state.destroy || !state.query || !state.dispatch)
    {
        diagnostic = "AMD FSR Vulkan SDK entry points are unavailable.";
        return false;
    }
    state.backend.header.type = FFX_API_CREATE_CONTEXT_DESC_TYPE_BACKEND_VK;
    state.backend.deviceContext = {device, physicalDevice, vkGetDeviceProcAddr};
    std::uint64_t versionCount = 0u;
    ffxQueryDescGetVersions versions{};
    versions.header.type = FFX_API_QUERY_DESC_TYPE_GET_VERSIONS;
    versions.createDescType = FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE;
    versions.device = &state.backend.deviceContext;
    versions.outputCount = &versionCount;
    if (!CheckFsr(state.query(nullptr, &versions.header), "provider query", diagnostic)) return false;
    if (!versionCount)
    {
        diagnostic = "AMD FSR SDK has no Vulkan upscaling provider for this device.";
        return false;
    }
    diagnostic.clear();
    return true;
}

vulkan::raytracing::RtReconstructionMode WindowsFsr::Mode() const
{
    return vulkan::raytracing::RtReconstructionMode::Fsr;
}

bool WindowsFsr::RenderExtent(VkExtent2D output, VkExtent2D& render, std::string& diagnostic)
{
    auto& state = *state_;
    if (!state.query || !output.width || !output.height)
    {
        diagnostic = "AMD FSR requires an initialised provider and a non-zero output extent.";
        return false;
    }
    ffxQueryDescUpscaleGetRenderResolutionFromQualityMode resolution{};
    resolution.header.type = FFX_API_QUERY_DESC_TYPE_UPSCALE_GETRENDERRESOLUTIONFROMQUALITYMODE;
    resolution.qualityMode = state.quality == FsrQuality::Balanced
        ? FFX_UPSCALE_QUALITY_MODE_BALANCED : FFX_UPSCALE_QUALITY_MODE_QUALITY;
    resolution.displayWidth = output.width;
    resolution.displayHeight = output.height;
    resolution.pOutRenderWidth = &render.width;
    resolution.pOutRenderHeight = &render.height;
    render = {};
    if (!CheckFsr(state.query(nullptr, &resolution.header), "render size query", diagnostic)) return false;
    if (!render.width || !render.height || render.width > output.width || render.height > output.height)
    {
        diagnostic = "AMD FSR returned an invalid render extent.";
        return false;
    }
    diagnostic.clear();
    return true;
}

bool WindowsFsr::Prepare(VkCommandBuffer, VkExtent2D render, VkExtent2D output, std::string& diagnostic)
{
    auto& state = *state_;
    if (state.context && EqualExtent(state.render, render) && EqualExtent(state.output, output))
    {
        diagnostic.clear();
        return true;
    }
    if (!state.create || !render.width || !render.height || !output.width || !output.height)
    {
        diagnostic = "AMD FSR could not prepare an empty or uninitialised reconstruction context.";
        return false;
    }
    if (state.context && !CheckFsr(state.destroy(&state.context, nullptr), "context release", diagnostic))
        return false;
    state.context = nullptr;
    state.activeVersion.clear();
    state.version.header = {FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE_VERSION, &state.backend.header};
    state.version.version = FFX_UPSCALER_VERSION;
    state.descriptor.header = {FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE, &state.version.header};
    state.descriptor.flags = FFX_UPSCALE_ENABLE_HIGH_DYNAMIC_RANGE | FFX_UPSCALE_ENABLE_AUTO_EXPOSURE;
    state.descriptor.maxRenderSize = {render.width, render.height};
    state.descriptor.maxUpscaleSize = {output.width, output.height};
    // The loader selects the newest provider compatible with the Vulkan device.
    if (!CheckFsr(state.create(&state.context, &state.descriptor.header, nullptr), "context creation", diagnostic))
        return false;
    ffxQueryGetProviderVersion activeVersion{};
    activeVersion.header.type = FFX_API_QUERY_DESC_TYPE_GET_PROVIDER_VERSION;
    if (!CheckFsr(state.query(&state.context, &activeVersion.header), "active provider query", diagnostic))
        return false;
    if (!activeVersion.versionName)
    {
        diagnostic = "AMD FSR SDK did not identify the active provider.";
        return false;
    }
    state.activeVersion = activeVersion.versionName;
    ffxQueryDescUpscaleGetJitterPhaseCount phase{};
    phase.header.type = FFX_API_QUERY_DESC_TYPE_UPSCALE_GETJITTERPHASECOUNT;
    phase.renderWidth = render.width;
    phase.displayWidth = output.width;
    phase.pOutPhaseCount = &state.jitterPhaseCount;
    if (!CheckFsr(state.query(&state.context, &phase.header), "jitter phase query", diagnostic)) return false;
    if (state.jitterPhaseCount <= 0)
    {
        diagnostic = "AMD FSR returned an invalid jitter phase count.";
        return false;
    }
    state.render = render;
    state.output = output;
    std::cerr << "HORDE_FSR_PROVIDER version=\"" << state.activeVersion << "\" id=" << activeVersion.versionId
              << " quality=" << (state.quality == FsrQuality::Balanced ? "Balanced" : "Quality")
              << " render=" << render.width << 'x' << render.height
              << " output=" << output.width << 'x' << output.height << '\n';
    diagnostic.clear();
    return true;
}

bool WindowsFsr::ChooseJitter(std::uint32_t phase, std::array<float, 2u>& jitter, std::string& diagnostic)
{
    auto& state = *state_;
    if (!state.context || state.jitterPhaseCount <= 0)
    {
        diagnostic = "AMD FSR has no active jitter sequence.";
        return false;
    }
    ffxQueryDescUpscaleGetJitterOffset offset{};
    offset.header.type = FFX_API_QUERY_DESC_TYPE_UPSCALE_GETJITTEROFFSET;
    offset.phaseCount = state.jitterPhaseCount;
    offset.index = static_cast<std::int32_t>(phase % static_cast<std::uint32_t>(offset.phaseCount));
    offset.pOutX = &jitter[0];
    offset.pOutY = &jitter[1];
    return CheckFsr(state.query(&state.context, &offset.header), "jitter offset query", diagnostic);
}

bool WindowsFsr::Evaluate(VkCommandBuffer commandBuffer, const RtReconstructionFrame& frame, std::string& diagnostic)
{
    auto& state = *state_;
    if (!state.context || !commandBuffer || !frame.color.image || !frame.depth.image ||
        !frame.motion.image || !frame.output.image || !EqualExtent(frame.color.extent, state.render) ||
        !EqualExtent(frame.depth.extent, state.render) || !EqualExtent(frame.motion.extent, state.render) ||
        !EqualExtent(frame.output.extent, state.output) ||
        frame.color.format != VK_FORMAT_R16G16B16A16_SFLOAT || frame.depth.format != VK_FORMAT_R32_SFLOAT ||
        frame.motion.format != VK_FORMAT_R16G16_SFLOAT || frame.output.format != VK_FORMAT_R16G16B16A16_SFLOAT)
    {
        diagnostic = "AMD FSR dispatch requires a matching context and complete Vulkan guide inputs.";
        return false;
    }
    ffxDispatchDescUpscale dispatch{};
    dispatch.header.type = FFX_API_DISPATCH_DESC_TYPE_UPSCALE;
    dispatch.commandList = commandBuffer;
    dispatch.color = MakeImageResource(frame.color, false);
    dispatch.depth = MakeImageResource(frame.depth, false);
    dispatch.motionVectors = MakeImageResource(frame.motion, false);
    dispatch.output = MakeImageResource(frame.output, true);
    // A positive ray-sample offset shifts the rendered image in the opposite direction.
    dispatch.jitterOffset = {-frame.jitterX, -frame.jitterY};
    dispatch.motionVectorScale = {1.0f, 1.0f};
    dispatch.renderSize = {state.render.width, state.render.height};
    dispatch.upscaleSize = {state.output.width, state.output.height};
    dispatch.frameTimeDelta = frame.frameTimeMilliseconds;
    dispatch.preExposure = 1.0f;
    dispatch.reset = frame.reset;
    dispatch.cameraNear = vulkan::raytracing::kRtReconstructionNear;
    dispatch.cameraFar = vulkan::raytracing::kRtReconstructionFar;
    dispatch.cameraFovAngleVertical = 2.0f * std::atan(1.0f / std::abs(frame.viewToClip[5]));
    dispatch.viewSpaceToMetersFactor = 1.0f;
    state.recorded = CheckFsr(state.dispatch(&state.context, &dispatch.header), "dispatch", diagnostic);
    return state.recorded;
}

void WindowsFsr::BeginFrame() noexcept
{
    state_->recorded = false;
}

void WindowsFsr::MarkPresented()
{
    auto& state = *state_;
    if (!std::exchange(state.recorded, false)) return;
    if (++state.presented == 1u)
        std::cerr << "HORDE_FSR_PRESENTED version=\"" << state.activeVersion << "\" frames=1\n";
}

} // namespace horde::platform::windows

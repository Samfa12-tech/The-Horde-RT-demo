#include "platform/windows/WindowsDlss.h"

#include <nvsdk_ngx_helpers_dlssd_d3d.h>
#include <nvsdk_ngx_helpers_vk.h>
#include <nvsdk_ngx_helpers_dlssd_vk.h>

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string_view>
#include <syncstream>
#include <utility>

namespace horde::platform::windows
{
namespace
{
using vulkan::raytracing::RtReconstructionFrame;
using vulkan::raytracing::RtReconstructionImage;
using vulkan::raytracing::RtReconstructionMode;

constexpr auto kQuality = NVSDK_NGX_PerfQuality_Value_MaxQuality;
constexpr char kProjectId[] = "f228dfda-7925-44e6-8d13-ec42795b5723";
constexpr char kEngineVersion[] = "Horde Lantern RT/1";
constexpr VkImageSubresourceRange kColorSubresource{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};

std::string ResultCode(NVSDK_NGX_Result result)
{
    std::ostringstream message;
    message << "0x" << std::hex << std::uppercase << static_cast<unsigned>(result);
    return message.str();
}

bool CheckNgx(NVSDK_NGX_Result result, std::string_view operation, std::string& diagnostic)
{
    if (result == NVSDK_NGX_Result_Success) return true;
    diagnostic = std::string(operation) + " failed with NVIDIA NGX result " + ResultCode(result) + ".";
    return false;
}

void NVSDK_CONV OnNgxLog(const char* message, NVSDK_NGX_Logging_Level level, NVSDK_NGX_Feature feature)
{
    std::osyncstream(std::cerr) << "HORDE_NGX level=" << static_cast<int>(level)
        << " feature=" << static_cast<int>(feature) << ' ' << (message ? message : "") << '\n';
}

bool SameExtent(VkExtent2D a, VkExtent2D b)
{
    return a.width == b.width && a.height == b.height;
}

float Halton(std::uint32_t index, std::uint32_t base)
{
    float value = 0.0f;
    float place = 1.0f;
    while (index)
    {
        place /= static_cast<float>(base);
        value += place * static_cast<float>(index % base);
        index /= base;
    }
    return value;
}

bool ValidImage(const RtReconstructionImage& image, VkExtent2D extent, VkFormat format,
                VkFormat alternate = VK_FORMAT_UNDEFINED)
{
    return image.image != VK_NULL_HANDLE && image.view != VK_NULL_HANDLE && SameExtent(image.extent, extent) &&
        (image.format == format || (alternate != VK_FORMAT_UNDEFINED && image.format == alternate));
}

NVSDK_NGX_Resource_VK Resource(const RtReconstructionImage& image, bool writable = false)
{
    return NVSDK_NGX_Create_ImageView_Resource_VK(image.view, image.image, kColorSubresource, image.format,
        image.extent.width, image.extent.height, writable);
}

bool AppendExtensions(const VkExtensionProperties* requested, uint32_t count,
                      const std::vector<VkExtensionProperties>& available, std::vector<const char*>& enabled,
                      std::vector<std::string>& names, std::string& diagnostic)
{
    if (count && !requested)
    {
        diagnostic = "NVIDIA NGX returned no Vulkan extension list.";
        return false;
    }
    names.clear();
    names.reserve(count);
    for (uint32_t i = 0; i < count; ++i)
    {
        const std::string_view name = requested[i].extensionName;
        const auto matches = [name](std::string_view candidate) { return candidate == name; };
        if (std::ranges::any_of(enabled, matches) || std::ranges::any_of(names, matches)) continue;
        if (std::ranges::none_of(available, [name](const VkExtensionProperties& property) {
                return name == property.extensionName;
            }))
        {
            diagnostic = "NVIDIA NGX requires unavailable Vulkan extension " + std::string(name) + ".";
            return false;
        }
        names.emplace_back(name);
    }
    for (const auto& name : names) enabled.push_back(name.c_str());
    return true;
}
} // namespace

struct WindowsDlss::State
{
    RtReconstructionMode mode;
    std::filesystem::path runtimeDirectory;
    std::filesystem::path dataDirectory;
    const wchar_t* runtimePath = nullptr;
    NVSDK_NGX_FeatureCommonInfo info{};
    std::vector<std::string> instanceExtensionNames;
    std::vector<std::string> deviceExtensionNames;
    VkDevice device = VK_NULL_HANDLE;
    NVSDK_NGX_Parameter* parameters = nullptr;
    NVSDK_NGX_Handle* feature = nullptr;
    VkExtent2D render{};
    VkExtent2D output{};
    VkCommandBuffer evaluated = VK_NULL_HANDLE;
    uint64_t presentedFrames = 0;
    uint64_t presentedHistoryResets = 0;
    bool evaluatedWithReset = false;
    bool resetHistory = true;
    bool reportedPresentation = false;

    bool RayReconstruction() const { return mode == RtReconstructionMode::DlssRayReconstruction; }
    const char* ModeName() const { return RayReconstruction() ? "dlss-rr" : "dlss-sr"; }

    NVSDK_NGX_FeatureDiscoveryInfo Discovery() const
    {
        NVSDK_NGX_FeatureDiscoveryInfo discovery{};
        discovery.SDKVersion = NVSDK_NGX_Version_API;
        discovery.FeatureID = RayReconstruction() ? NVSDK_NGX_Feature_RayReconstruction : NVSDK_NGX_Feature_SuperSampling;
        discovery.Identifier.IdentifierType = NVSDK_NGX_Application_Identifier_Type_Project_Id;
        discovery.Identifier.v.ProjectDesc = {kProjectId, NVSDK_NGX_ENGINE_TYPE_CUSTOM, kEngineVersion};
        discovery.ApplicationDataPath = dataDirectory.c_str();
        discovery.FeatureInfo = &info;
        return discovery;
    }
};

WindowsDlss::WindowsDlss(RtReconstructionMode mode, std::filesystem::path runtimeDirectory)
    : state_(std::make_unique<State>())
{
    state_->mode = mode;
    state_->runtimeDirectory = std::move(runtimeDirectory);
    state_->runtimePath = state_->runtimeDirectory.c_str();
    state_->info.PathListInfo = {&state_->runtimePath, 1};
    state_->info.LoggingInfo = {OnNgxLog, NVSDK_NGX_LOGGING_LEVEL_ON, true};
}

WindowsDlss::~WindowsDlss()
{
    if (state_->device)
        std::cerr << "HORDE_NGX session mode=" << state_->ModeName() << " presented=" << state_->presentedFrames
            << " history_resets=" << state_->presentedHistoryResets << '\n';
    if (state_->feature) (void)NVSDK_NGX_VULKAN_ReleaseFeature(state_->feature);
    if (state_->parameters) (void)NVSDK_NGX_VULKAN_DestroyParameters(state_->parameters);
    if (state_->device) (void)NVSDK_NGX_VULKAN_Shutdown1(state_->device);
}

RtReconstructionMode WindowsDlss::Mode() const { return state_->mode; }

bool WindowsDlss::AppendInstanceExtensions(std::vector<const char*>& extensions, std::string& diagnostic)
{
    auto& s = *state_;
    const auto runtimeDll = s.RayReconstruction() ? L"nvngx_dlssd.dll" : L"nvngx_dlss.dll";
    std::error_code error;
    if (!s.runtimeDirectory.is_absolute() ||
        !std::filesystem::is_regular_file(s.runtimeDirectory / runtimeDll, error))
    {
        diagnostic = std::string(s.ModeName()) + " requires an absolute HORDE_RT_NGX_RUNTIME_DIR with its NVIDIA runtime DLL.";
        return false;
    }
    s.dataDirectory = std::filesystem::temp_directory_path(error) / L"horde-lantern-rt-ngx";
    if (!error) std::filesystem::create_directories(s.dataDirectory, error);
    if (error)
    {
        diagnostic = "Could not create the private NVIDIA NGX data directory.";
        return false;
    }
    const auto discovery = s.Discovery();
    uint32_t count = 0;
    VkExtensionProperties* requested = nullptr;
    if (!CheckNgx(NVSDK_NGX_VULKAN_GetFeatureInstanceExtensionRequirements(&discovery, &count, &requested),
                  "NVIDIA NGX Vulkan instance extension query", diagnostic)) return false;

    uint32_t availableCount = 0;
    VkResult result = vkEnumerateInstanceExtensionProperties(nullptr, &availableCount, nullptr);
    std::vector<VkExtensionProperties> available(availableCount);
    if (result == VK_SUCCESS)
        result = vkEnumerateInstanceExtensionProperties(nullptr, &availableCount, available.data());
    if (result != VK_SUCCESS)
    {
        diagnostic = "Could not enumerate available Vulkan instance extensions.";
        return false;
    }
    available.resize(availableCount);
    return AppendExtensions(requested, count, available, extensions, s.instanceExtensionNames, diagnostic);
}

bool WindowsDlss::AppendDeviceExtensions(VkInstance instance, VkPhysicalDevice physicalDevice,
                                        std::vector<const char*>& extensions, std::string& diagnostic)
{
    auto& s = *state_;
    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(physicalDevice, &properties);
    if (properties.vendorID != 0x10de)
    {
        diagnostic = std::string(s.ModeName()) + " requires an NVIDIA RTX Vulkan adapter. Selected adapter: " + properties.deviceName;
        return false;
    }
    const auto discovery = s.Discovery();
    NVSDK_NGX_FeatureRequirement requirement{};
    if (!CheckNgx(NVSDK_NGX_VULKAN_GetFeatureRequirements(instance, physicalDevice, &discovery, &requirement),
                  "NVIDIA NGX Vulkan feature query", diagnostic)) return false;
    if (requirement.FeatureSupported != NVSDK_NGX_FeatureSupportResult_Supported)
    {
        diagnostic = std::string(s.ModeName()) + " is unavailable for the selected adapter and driver (NGX support flags " +
            std::to_string(requirement.FeatureSupported) + ").";
        return false;
    }
    uint32_t count = 0;
    VkExtensionProperties* requested = nullptr;
    if (!CheckNgx(NVSDK_NGX_VULKAN_GetFeatureDeviceExtensionRequirements(instance, physicalDevice, &discovery,
                   &count, &requested), "NVIDIA NGX Vulkan device extension query", diagnostic)) return false;

    uint32_t availableCount = 0;
    VkResult result = vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, &availableCount, nullptr);
    std::vector<VkExtensionProperties> available(availableCount);
    if (result == VK_SUCCESS)
        result = vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, &availableCount, available.data());
    if (result != VK_SUCCESS)
    {
        diagnostic = "Could not enumerate available Vulkan device extensions.";
        return false;
    }
    available.resize(availableCount);
    return AppendExtensions(requested, count, available, extensions, s.deviceExtensionNames, diagnostic);
}

bool WindowsDlss::Initialise(VkInstance instance, VkPhysicalDevice physicalDevice, VkDevice device, std::string& diagnostic)
{
    auto& s = *state_;
    if (!CheckNgx(NVSDK_NGX_VULKAN_Init_with_ProjectID(kProjectId, NVSDK_NGX_ENGINE_TYPE_CUSTOM, kEngineVersion,
                   s.dataDirectory.c_str(), instance, physicalDevice, device, vkGetInstanceProcAddr,
                   vkGetDeviceProcAddr, &s.info), "NVIDIA NGX Vulkan initialisation", diagnostic)) return false;
    s.device = device;
    if (!CheckNgx(NVSDK_NGX_VULKAN_GetCapabilityParameters(&s.parameters),
                  "NVIDIA NGX Vulkan capability parameters", diagnostic)) return false;
    const char* availableKey = s.RayReconstruction() ? NVSDK_NGX_Parameter_SuperSamplingDenoising_Available :
        NVSDK_NGX_Parameter_SuperSampling_Available;
    int available = 0;
    if (!CheckNgx(NVSDK_NGX_Parameter_GetI(s.parameters, availableKey, &available), availableKey, diagnostic))
        return false;
    if (!available)
    {
        int initCode = static_cast<int>(NVSDK_NGX_Result_Fail);
        const char* initKey = s.RayReconstruction() ? NVSDK_NGX_Parameter_SuperSamplingDenoising_FeatureInitResult :
            NVSDK_NGX_Parameter_SuperSampling_FeatureInitResult;
        (void)NVSDK_NGX_Parameter_GetI(s.parameters, initKey, &initCode);
        diagnostic = std::string(s.ModeName()) + " is unavailable in NVIDIA NGX (feature init result " +
            ResultCode(static_cast<NVSDK_NGX_Result>(initCode)) + ").";
        return false;
    }
    std::cerr << "HORDE_NGX capability mode=" << s.ModeName() << " available=1\n";
    return true;
}

bool WindowsDlss::RenderExtent(VkExtent2D output, VkExtent2D& render, std::string& diagnostic)
{
    auto& s = *state_;
    render = {};
    if (!s.parameters || !output.width || !output.height)
    {
        diagnostic = "NVIDIA NGX Quality extent query requires an initialized device and drawable output.";
        return false;
    }
    unsigned maxWidth = 0, maxHeight = 0, minWidth = 0, minHeight = 0;
    float sharpness = 0.0f;
    const auto optimalSettings = s.RayReconstruction() ? NGX_DLSSD_GET_OPTIMAL_SETTINGS : NGX_DLSS_GET_OPTIMAL_SETTINGS;
    if (!CheckNgx(optimalSettings(s.parameters, output.width, output.height, kQuality, &render.width, &render.height,
                   &maxWidth, &maxHeight, &minWidth, &minHeight, &sharpness), "NVIDIA NGX Quality extent query", diagnostic))
        return false;
    if (!render.width || !render.height || render.width > output.width || render.height > output.height)
    {
        diagnostic = std::string(s.ModeName()) + " returned an invalid Quality render extent.";
        return false;
    }
    return true;
}

bool WindowsDlss::ChooseJitter(std::uint32_t phase, std::array<float, 2>& jitter, std::string& diagnostic)
{
    const auto& s = *state_;
    if (!s.render.width || !s.render.height)
    {
        diagnostic = "DLSS sample jitter requires a prepared render extent.";
        return false;
    }
    // NGX recommends eight base samples scaled by the area ratio in its DLSS programming guide.
    const double areaRatio = static_cast<double>(s.output.width) / s.render.width * s.output.height / s.render.height;
    const auto phaseCount = static_cast<std::uint32_t>(std::ceil(8.0 * areaRatio));
    const auto index = phase % phaseCount + 1u;
    jitter = {Halton(index, 2u) - 0.5f, Halton(index, 3u) - 0.5f};
    return true;
}

bool WindowsDlss::Prepare(VkCommandBuffer commandBuffer, VkExtent2D render, VkExtent2D output,
                          std::string& diagnostic)
{
    auto& s = *state_;
    if (!s.parameters || !commandBuffer || !render.width || !render.height ||
        render.width > output.width || render.height > output.height)
    {
        diagnostic = "NVIDIA NGX feature setup requires an initialized device, command buffer, and valid extents.";
        return false;
    }
    if (s.feature && SameExtent(s.render, render) && SameExtent(s.output, output)) return true;
    if (s.feature && !CheckNgx(NVSDK_NGX_VULKAN_ReleaseFeature(s.feature), "NVIDIA NGX feature release", diagnostic))
        return false;
    s.feature = nullptr;
    auto result = NVSDK_NGX_Result_Fail;
    constexpr auto flags = NVSDK_NGX_DLSS_Feature_Flags_IsHDR | NVSDK_NGX_DLSS_Feature_Flags_MVLowRes;
    if (s.RayReconstruction())
    {
        NVSDK_NGX_DLSSD_Create_Params params{};
        params.InWidth = render.width;
        params.InHeight = render.height;
        params.InTargetWidth = output.width;
        params.InTargetHeight = output.height;
        params.InPerfQualityValue = kQuality;
        params.InFeatureCreateFlags = flags;
        params.InRoughnessMode = NVSDK_NGX_DLSS_Roughness_Mode_Packed;
        params.InUseHWDepth = NVSDK_NGX_DLSS_Depth_Type_HW;
        result = NGX_VULKAN_CREATE_DLSSD_EXT1(s.device, commandBuffer, 1, 1, &s.feature, s.parameters, &params);
    }
    else
    {
        NVSDK_NGX_DLSS_Create_Params params{};
        params.Feature = {render.width, render.height, output.width, output.height, kQuality};
        params.InFeatureCreateFlags = flags | NVSDK_NGX_DLSS_Feature_Flags_AutoExposure;
        result = NGX_VULKAN_CREATE_DLSS_EXT1(s.device, commandBuffer, 1, 1, &s.feature, s.parameters, &params);
    }
    if (!CheckNgx(result, std::string(s.ModeName()) + " feature creation", diagnostic)) return false;
    if (!s.feature)
    {
        diagnostic = "NVIDIA NGX feature creation returned no feature handle.";
        return false;
    }
    s.render = render;
    s.output = output;
    s.resetHistory = true;
    s.reportedPresentation = false;
    return true;
}

bool WindowsDlss::PrepareOnQueue(VkQueue queue, VkCommandPool pool, VkExtent2D render, VkExtent2D output,
                                std::string& diagnostic)
{
    auto& s = *state_;
    if (s.feature && SameExtent(s.render, render) && SameExtent(s.output, output)) return true;
    const VkCommandBufferAllocateInfo allocate{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, nullptr,
        pool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1};
    VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
    VkResult result = vkAllocateCommandBuffers(s.device, &allocate, &commandBuffer);
    if (result == VK_SUCCESS)
    {
        const VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, nullptr,
            VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT, nullptr};
        result = vkBeginCommandBuffer(commandBuffer, &begin);
        if (result == VK_SUCCESS && !Prepare(commandBuffer, render, output, diagnostic))
        {
            vkFreeCommandBuffers(s.device, pool, 1, &commandBuffer);
            return false;
        }
        if (result == VK_SUCCESS) result = vkEndCommandBuffer(commandBuffer);
        if (result == VK_SUCCESS)
        {
            const VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO, nullptr, 0, nullptr, nullptr,
                1, &commandBuffer, 0, nullptr};
            result = vkQueueSubmit(queue, 1, &submit, VK_NULL_HANDLE);
        }
        if (result == VK_SUCCESS) result = vkQueueWaitIdle(queue);
        if (result != VK_ERROR_DEVICE_LOST) vkFreeCommandBuffers(s.device, pool, 1, &commandBuffer);
    }
    if (result != VK_SUCCESS)
    {
        s.render = {};
        s.output = {};
        diagnostic = "NVIDIA NGX feature setup commands failed with Vulkan result " + std::to_string(result) + ".";
        return false;
    }
    std::cerr << "HORDE_NGX created mode=" << s.ModeName() << " preset=quality input="
        << render.width << 'x' << render.height << " output=" << output.width << 'x' << output.height << '\n';
    return true;
}

bool WindowsDlss::Evaluate(VkCommandBuffer commandBuffer, const RtReconstructionFrame& frame, std::string& diagnostic)
{
    auto& s = *state_;
    if (!s.feature || !commandBuffer || frame.color.image == frame.output.image ||
        !ValidImage(frame.color, s.render, VK_FORMAT_R16G16B16A16_SFLOAT) ||
        !ValidImage(frame.depth, s.render, VK_FORMAT_R32_SFLOAT) ||
        !ValidImage(frame.motion, s.render, VK_FORMAT_R16G16_SFLOAT, VK_FORMAT_R32G32_SFLOAT) ||
        !ValidImage(frame.output, s.output, VK_FORMAT_R16G16B16A16_SFLOAT) ||
        !std::isfinite(frame.jitterX) || !std::isfinite(frame.jitterY))
    {
        diagnostic = std::string(s.ModeName()) + " is missing valid HDR color, depth, motion, output, or jitter.";
        return false;
    }
    auto color = Resource(frame.color);
    auto depth = Resource(frame.depth);
    auto motion = Resource(frame.motion);
    auto output = Resource(frame.output, true);
#if !defined(NDEBUG)
    if (!s.reportedPresentation)
    {
        std::osyncstream log(std::cerr);
        log << "HORDE_NGX image handles mode=" << s.ModeName()
            << " (color depth motion normalRoughness diffuseAlbedo specularAlbedo specularHitDistance output)";
        for (VkImage image : {frame.color.image, frame.depth.image, frame.motion.image, frame.normalRoughness.image,
                              frame.diffuseAlbedo.image, frame.specularAlbedo.image, frame.specularHitDistance.image,
                              frame.output.image})
            log << " 0x" << std::hex << reinterpret_cast<std::uintptr_t>(image);
        log << '\n';
    }
#endif
    const int reset = s.resetHistory || frame.reset;
    auto result = NVSDK_NGX_Result_Fail;
    if (s.RayReconstruction())
    {
        const auto finite = [](float value) { return std::isfinite(value); };
        if (!std::ranges::all_of(frame.worldToView, finite) || !std::ranges::all_of(frame.viewToClip, finite) ||
            frame.worldToView[15] != 1.0f || frame.viewToClip[11] == 0.0f ||
            !ValidImage(frame.normalRoughness, s.render, VK_FORMAT_R16G16B16A16_SFLOAT) ||
            !ValidImage(frame.diffuseAlbedo, s.render, VK_FORMAT_R16G16B16A16_SFLOAT) ||
            !ValidImage(frame.specularAlbedo, s.render, VK_FORMAT_R16G16B16A16_SFLOAT) ||
            !ValidImage(frame.specularHitDistance, s.render, VK_FORMAT_R32_SFLOAT, VK_FORMAT_R16_SFLOAT))
        {
            diagnostic = "DLSS Ray Reconstruction is missing valid normal/roughness, albedo, specular hit distance, or projection matrices.";
            return false;
        }
        auto normalRoughness = Resource(frame.normalRoughness);
        auto diffuseAlbedo = Resource(frame.diffuseAlbedo);
        auto specularAlbedo = Resource(frame.specularAlbedo);
        auto specularHitDistance = Resource(frame.specularHitDistance);
        auto worldToView = frame.worldToView;
        auto viewToClip = frame.viewToClip;
        NVSDK_NGX_VK_DLSSD_Eval_Params params{};
        params.pInColor = &color;
        params.pInDepth = &depth;
        params.pInMotionVectors = &motion;
        params.pInOutput = &output;
        params.pInNormals = &normalRoughness;
        params.pInDiffuseAlbedo = &diffuseAlbedo;
        params.pInSpecularAlbedo = &specularAlbedo;
        params.pInSpecularHitDistance = &specularHitDistance;
        params.pInWorldToViewMatrix = worldToView.data();
        params.pInViewToClipMatrix = viewToClip.data();
        params.InJitterOffsetX = frame.jitterX;
        params.InJitterOffsetY = frame.jitterY;
        params.InRenderSubrectDimensions = {s.render.width, s.render.height};
        params.InReset = reset;
        params.InMVScaleX = 1.0f;
        params.InMVScaleY = 1.0f;
        params.InPreExposure = 1.0f;
        params.InExposureScale = 1.0f;
        params.InFrameTimeDeltaInMsec = frame.frameTimeMilliseconds;
        result = NGX_VULKAN_EVALUATE_DLSSD_EXT(commandBuffer, s.feature, s.parameters, &params);
    }
    else
    {
        NVSDK_NGX_VK_DLSS_Eval_Params params{};
        params.Feature.pInColor = &color;
        params.Feature.pInOutput = &output;
        params.pInDepth = &depth;
        params.pInMotionVectors = &motion;
        params.InJitterOffsetX = frame.jitterX;
        params.InJitterOffsetY = frame.jitterY;
        params.InRenderSubrectDimensions = {s.render.width, s.render.height};
        params.InReset = reset;
        params.InMVScaleX = 1.0f;
        params.InMVScaleY = 1.0f;
        params.InPreExposure = 1.0f;
        params.InExposureScale = 1.0f;
        params.InFrameTimeDeltaInMsec = frame.frameTimeMilliseconds;
        result = NGX_VULKAN_EVALUATE_DLSS_EXT(commandBuffer, s.feature, s.parameters, &params);
    }
    if (!CheckNgx(result, std::string(s.ModeName()) + " frame evaluate", diagnostic)) return false;
    s.evaluated = commandBuffer;
    s.evaluatedWithReset = reset != 0;
    return true;
}

void WindowsDlss::BeginFrame() { state_->evaluated = VK_NULL_HANDLE; }

void WindowsDlss::MarkPresented(VkCommandBuffer commandBuffer)
{
    auto& s = *state_;
    if (!s.evaluated || s.evaluated != commandBuffer) return;
    s.evaluated = VK_NULL_HANDLE;
    s.resetHistory = false;
    ++s.presentedFrames;
    if (s.evaluatedWithReset) ++s.presentedHistoryResets;
    if (s.reportedPresentation) return;
    s.reportedPresentation = true;
    std::cerr << "HORDE_NGX presented mode=" << s.ModeName() << " input=" << s.render.width << 'x' << s.render.height
        << " output=" << s.output.width << 'x' << s.output.height << '\n';
}

} // namespace horde::platform::windows

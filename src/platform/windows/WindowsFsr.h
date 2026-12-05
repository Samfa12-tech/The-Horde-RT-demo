#pragma once

#include "vulkan/raytracing/RtReconstruction.h"

#include <filesystem>
#include <memory>
#include <vector>

namespace horde::platform::windows {

enum class FsrQuality { Quality, Balanced };

// Keeps the enabled feature chain alive through vkCreateDevice.
struct WindowsFsrDeviceFeatures {
    VkPhysicalDeviceVulkan11Features vk11{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES};
    VkPhysicalDeviceVulkan12Features vk12{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES};
    VkPhysicalDeviceSubgroupSizeControlFeaturesEXT subgroup{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_SIZE_CONTROL_FEATURES_EXT};
    VkPhysicalDeviceShaderIntegerDotProductFeaturesKHR dotProduct{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_INTEGER_DOT_PRODUCT_FEATURES_KHR};
    VkPhysicalDeviceCooperativeMatrixFeaturesKHR cooperative{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COOPERATIVE_MATRIX_FEATURES_KHR};
    VkPhysicalDeviceComputeShaderDerivativesFeaturesKHR derivatives{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COMPUTE_SHADER_DERIVATIVES_FEATURES_KHR};
#ifdef VK_EXT_shader_float8
    VkPhysicalDeviceShaderFloat8FeaturesEXT float8{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_FLOAT8_FEATURES_EXT};
#endif
    bool Enable(VkPhysicalDevice physicalDevice, VkPhysicalDeviceFeatures& enabledCore,
                std::vector<const char*>& extensions, std::string& diagnostic);
};

class WindowsFsr final : public vulkan::raytracing::RtReconstruction {
public:
    WindowsFsr(FsrQuality quality, std::filesystem::path runtimeDirectory);
    ~WindowsFsr() override;
    WindowsFsr(const WindowsFsr&) = delete;
    WindowsFsr& operator=(const WindowsFsr&) = delete;

    bool Initialise(VkPhysicalDevice physicalDevice, VkDevice device, std::string& diagnostic);
    vulkan::raytracing::RtReconstructionMode Mode() const override;
    bool RenderExtent(VkExtent2D output, VkExtent2D& render, std::string& diagnostic) override;
    bool Prepare(VkCommandBuffer commandBuffer, VkExtent2D render, VkExtent2D output,
                 std::string& diagnostic) override;
    bool ChooseJitter(std::uint32_t phase, std::array<float, 2u>& jitter, std::string& diagnostic) override;
    bool Evaluate(VkCommandBuffer commandBuffer, const vulkan::raytracing::RtReconstructionFrame& frame,
                  std::string& diagnostic) override;
    void BeginFrame() noexcept;
    void MarkPresented();

private:
    struct State;
    std::unique_ptr<State> state_;
};

} // namespace horde::platform::windows

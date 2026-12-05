#pragma once

#include "vulkan/raytracing/RtReconstruction.h"

#include <filesystem>
#include <memory>
#include <vector>

namespace horde::platform::windows
{

class WindowsDlss final : public vulkan::raytracing::RtReconstruction
{
public:
    WindowsDlss(vulkan::raytracing::RtReconstructionMode mode, std::filesystem::path runtimeDirectory);
    ~WindowsDlss() override;
    WindowsDlss(const WindowsDlss&) = delete;
    WindowsDlss& operator=(const WindowsDlss&) = delete;

    bool AppendInstanceExtensions(std::vector<const char*>& extensions, std::string& diagnostic);
    bool AppendDeviceExtensions(VkInstance instance, VkPhysicalDevice physicalDevice,
                                std::vector<const char*>& extensions, std::string& diagnostic);
    bool Initialise(VkInstance instance, VkPhysicalDevice physicalDevice, VkDevice device,
                    std::string& diagnostic);
    bool PrepareOnQueue(VkQueue queue, VkCommandPool pool, VkExtent2D render, VkExtent2D output,
                        std::string& diagnostic);

    vulkan::raytracing::RtReconstructionMode Mode() const override;
    bool RenderExtent(VkExtent2D output, VkExtent2D& render, std::string& diagnostic) override;
    bool ChooseJitter(std::uint32_t phase, std::array<float, 2>& jitter, std::string& diagnostic) override;
    bool Prepare(VkCommandBuffer commandBuffer, VkExtent2D render, VkExtent2D output,
                 std::string& diagnostic) override;
    bool Evaluate(VkCommandBuffer commandBuffer, const vulkan::raytracing::RtReconstructionFrame& frame,
                  std::string& diagnostic) override;
    void BeginFrame();
    void MarkPresented(VkCommandBuffer commandBuffer);

private:
    struct State;
    std::unique_ptr<State> state_;
};

} // namespace horde::platform::windows

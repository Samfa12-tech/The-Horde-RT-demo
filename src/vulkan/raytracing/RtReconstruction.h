#pragma once
#include "graphics/ReconstructionMode.h"

#include <vulkan/vulkan.h>

#include <array>
#include <cstdint>
#include <string>

namespace horde::vulkan::raytracing
{

using RtReconstructionMode = horde::graphics::ReconstructionMode;

struct RtReconstructionImage
{
    VkImage image = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    VkFormat format = VK_FORMAT_UNDEFINED;
    VkExtent2D extent{};
};

struct RtReconstructionFrame
{
    RtReconstructionImage color; // Pre-tonemap, scene-linear HDR.
    RtReconstructionImage depth; // Vulkan projected depth, near 0, far 1.
    RtReconstructionImage motion; // Unjittered previous minus current, in input pixels, Y down.
    RtReconstructionImage normalRoughness; // World-space XYZ, linear roughness in alpha.
    RtReconstructionImage diffuseAlbedo;
    RtReconstructionImage specularAlbedo;
    RtReconstructionImage specularHitDistance;
    RtReconstructionImage output; // Scene-linear HDR at presentation extent.
    std::array<float, 16> worldToView{}; // Unjittered row-vector matrices, translation at indices 12 to 14.
    std::array<float, 16> viewToClip{}; // Positive view Z, Vulkan clip depth, perspective W at index 11.
    float jitterX = 0.0f;
    float jitterY = 0.0f;
    float frameTimeMilliseconds = 0.0f;
    bool reset = false;
};

class RtReconstruction
{
public:
    virtual ~RtReconstruction() = default;
    virtual RtReconstructionMode Mode() const = 0;
    virtual bool RenderExtent(VkExtent2D output, VkExtent2D& render, std::string& diagnostic) = 0;

    // Call on an idle device with an open command buffer, then submit and complete it before Evaluate.
    virtual bool Prepare(VkCommandBuffer commandBuffer, VkExtent2D render, VkExtent2D output,
                         std::string& diagnostic) = 0;
    // A vendor can supply its own sequence in raw render-pixel coordinates.
    virtual bool ChooseJitter(std::uint32_t, std::array<float, 2u>&, std::string&) { return true; }

    // Single-mip, single-layer color-aspect images. Inputs use SHADER_READ_ONLY_OPTIMAL and output uses GENERAL.
    // The caller manages image transitions and visibility.
    virtual bool Evaluate(VkCommandBuffer commandBuffer, const RtReconstructionFrame& frame,
                          std::string& diagnostic) = 0;
};

} // namespace horde::vulkan::raytracing

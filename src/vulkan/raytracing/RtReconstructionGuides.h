#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace horde::vulkan::raytracing {

enum class RtReconstructionGuideMode { Off, Temporal, Dlss };

enum class RtReconstructionGuide : std::size_t {
    Hdr, LinearDepth, TemporalMotion, NormalRoughness, DiffuseAlbedo,
    SpecularAlbedo, ProjectedDepth, DlssMotion, SpecularHitDistance, Count
};

inline constexpr auto kRtReconstructionGuideCapacity =
    static_cast<std::size_t>(RtReconstructionGuide::Count);
inline constexpr std::uint32_t kRtReconstructionGuideFirstBinding = 28u;
inline constexpr std::uint32_t kRtReconstructionGuideFrameBinding = 37u;
inline constexpr float kRtReconstructionNear = 0.002f;
inline constexpr float kRtReconstructionFar = 10000.0f;

[[nodiscard]] constexpr std::size_t RtReconstructionGuideCount(RtReconstructionGuideMode mode) noexcept
{
    switch (mode) {
    case RtReconstructionGuideMode::Off: return 0u;
    case RtReconstructionGuideMode::Temporal:
        return static_cast<std::size_t>(RtReconstructionGuide::NormalRoughness);
    case RtReconstructionGuideMode::Dlss: return kRtReconstructionGuideCapacity;
    }
    return 0u;
}

struct RtReconstructionCamera {
    std::array<float, 3u> origin{};
    std::array<float, 3u> forward{};
    std::array<float, 3u> right{};
    std::array<float, 3u> up{};
};

// std430. Each previous camera vector is padded to match the shader ABI.
struct alignas(16) RtReconstructionGuideFrameGpu {
    std::array<float, 4u> previousOrigin{};
    std::array<float, 4u> previousForward{};
    std::array<float, 4u> previousRight{};
    std::array<float, 4u> previousUp{};
    // Raw input pixels, +X right and +Y down, and the previous-history validity bit.
    std::array<float, 4u> jitterAndHistory{};
};

struct alignas(16) RtReconstructionGuideInstanceGpu {
    // Previous affine transform rows. Mode 0 rejects motion, 1 keeps world
    // position, 2 maps a rigid local point, and 3 maps a point on a skinned
    // triangle. For mode 3 the other words are packed vertex base, position
    // slab offset and position count.
    std::array<float, 4u> rowX{};
    std::array<float, 4u> rowY{};
    std::array<float, 4u> rowZ{};
    std::array<std::uint32_t, 4u> validity{};
};

static_assert(sizeof(RtReconstructionGuideFrameGpu) == 80u);
static_assert(sizeof(RtReconstructionGuideInstanceGpu) == 64u);

} // namespace horde::vulkan::raytracing

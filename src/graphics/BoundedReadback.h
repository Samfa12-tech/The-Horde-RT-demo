#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>

namespace horde::graphics
{
// Check the selected RGBA8 image once and return the safe allocation size.
// Keep this independent of allocation so the same bound covers CPU and GPU
// readback storage, including 32-bit Android size_t.
[[nodiscard]] inline bool BoundedRgba8ReadbackSize(
    const std::uint32_t width, const std::uint32_t height,
    const std::uint64_t maxPixels, std::uint64_t& byteCount) noexcept
{
    byteCount = 0u;
    if (width == 0u || height == 0u || maxPixels == 0u) return false;
    const std::uint64_t pixels = static_cast<std::uint64_t>(width) * height;
    if (pixels > maxPixels || pixels > std::numeric_limits<std::uint64_t>::max() / 4u ||
        pixels > std::numeric_limits<std::size_t>::max() / 4u) return false;
    byteCount = pixels * 4u;
    return true;
}
} // namespace horde::graphics

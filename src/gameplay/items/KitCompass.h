#pragma once

#include <cmath>
#include <numbers>

namespace horde::gameplay {
inline constexpr int kKitCompassFramesPerRow = 8;
inline constexpr int kKitCompassFrameCount = kKitCompassFramesPerRow * kKitCompassFramesPerRow;

// The survey's north is -Z. Player yaw increases clockwise toward +X (east).
inline int KitCompassFrame(float yawRadians) {
    if (!std::isfinite(yawRadians)) return 0;
    constexpr double revolution = 2.0 * std::numbers::pi;
    const double turns = std::remainder(static_cast<double>(yawRadians), revolution) / revolution;
    const int heading = static_cast<int>(std::lround(turns * kKitCompassFrameCount));
    return (heading + kKitCompassFrameCount) % kKitCompassFrameCount;
}
}

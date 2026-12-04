#pragma once

#include "gameplay/ShowcaseRoute.h"
#include "gameplay/items/HeldItemState.h"
#include <cstdint>

namespace horde::vulkan::raytracing
{

// Nearby carried props retain primary, direct-shadow and glossy visibility.
// Their silhouettes are too fine for the single world/roof irradiance sample.
inline constexpr std::uint8_t kCarriedPropMask = 0x06u;
inline constexpr std::uint8_t kPlayerScabbardMask = kCarriedPropMask | 0x10u;
static_assert(((kCarriedPropMask | kPlayerScabbardMask) & 0x21u) == 0u);
static_assert((kCarriedPropMask & 0x23u) != 0u &&
              (kCarriedPropMask & 0x35u) != 0u &&
              (kCarriedPropMask & 0x37u) != 0u);

inline constexpr horde::gameplay::items::HeldItemTransform
    kProductionRewardChestStageWorldFromBase{{
        0.50f, 0.0f, -0.8660254f, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f,
        0.8660254f, 0.0f, 0.50f, 0.0f,
        horde::gameplay::kRewardChestRoutePosition.x,
        horde::gameplay::kRouteFloorWorldY,
        horde::gameplay::kRewardChestRoutePosition.z,
        1.0f}};

static_assert(kProductionRewardChestStageWorldFromBase[13] == horde::gameplay::kRouteFloorWorldY,
              "production reward chest staging must remain floor-authored");

} // namespace horde::vulkan::raytracing

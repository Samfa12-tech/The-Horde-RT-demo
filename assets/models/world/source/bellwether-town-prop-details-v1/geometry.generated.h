#pragma once
#include <array>
#include <cstddef>
#include <string_view>

namespace horde::gameplay::bellwether {
struct BellwetherTownPropMaterialTriangleCount { std::string_view material; std::size_t triangles; };
inline constexpr std::size_t kBellwetherTownPropVisualOnlyTriangles=6152;
inline constexpr std::size_t kBellwetherTownPropContactProxyTriangles=4164;
inline constexpr std::array<BellwetherTownPropMaterialTriangleCount,4> kBellwetherTownPropVisualOnlyMaterialSpans{{
    {"HordeHearthChar", 664},
    {"HordePrivyLinen", 564},
    {"HordeTavernTimber", 2208},
    {"HordeTownRoofClay", 2716}
}};
inline constexpr std::array<BellwetherTownPropMaterialTriangleCount,4> kBellwetherTownPropContactProxyMaterialSpans{{
    {"HordeHearthChar", 428},
    {"HordePrivyLinen", 300},
    {"HordeTavernTimber", 1584},
    {"HordeTownRoofClay", 1852}
}};
inline constexpr std::array<BellwetherTownPropMaterialTriangleCount,4> kBellwetherTownPropOriginalMaterialSpans{{
    {"HordeHearthChar", 7168},
    {"HordePrivyLinen", 1146},
    {"HordeTavernTimber", 21244},
    {"HordeTownRoofClay", 11588}
}};
} // namespace horde::gameplay::bellwether

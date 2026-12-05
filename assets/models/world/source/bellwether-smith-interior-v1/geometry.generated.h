#pragma once
#include <array>
#include <cstddef>
#include <string_view>

namespace horde::gameplay::bellwether {
struct SmithInteriorMaterialTriangleCount { std::string_view material; std::size_t triangles; };
inline constexpr std::size_t kBellwetherSmithInteriorAddedPhysicalTriangles=22;
inline constexpr std::size_t kBellwetherSmithInteriorVisualOnlyTriangles=1836;
inline constexpr std::size_t kBellwetherSmithInteriorRemovedOriginalTriangles=2;
inline constexpr std::size_t kBellwetherSmithInteriorExtraSolidTriangles=1856;
inline constexpr std::size_t kBellwetherSmithInteriorNetContactTriangles=20;
inline constexpr std::size_t kBellwetherSmithInteriorAddedGroundTriangles=4;
inline constexpr std::array<SmithInteriorMaterialTriangleCount,4> kBellwetherSmithInteriorPhysicalByMaterial{{{"HordeHearthChar",0u},{"HordeTavernTimber",8u},{"HordeTownRoofClay",0u},{"HordeTownStone",14u}}};
inline constexpr std::array<SmithInteriorMaterialTriangleCount,4> kBellwetherSmithInteriorVisualByMaterial{{{"HordeHearthChar",772u},{"HordeTavernTimber",812u},{"HordeTownRoofClay",28u},{"HordeTownStone",224u}}};
inline constexpr std::array<SmithInteriorMaterialTriangleCount,4> kBellwetherSmithInteriorRemovedByMaterial{{{"HordeHearthChar",0u},{"HordeTavernTimber",0u},{"HordeTownRoofClay",0u},{"HordeTownStone",2u}}};
inline constexpr std::array<float,2> kBellwetherSmithInteriorDoorXZ{{98.3f,155.2f}};
inline constexpr float kBellwetherSmithInteriorFloorY=-12.973000f;
inline constexpr std::array<float,3> kBellwetherSmithInteriorFlame{{110.550000f,-11.935000f,151.120000f}};
inline constexpr std::array<float,3> kBellwetherSmithInteriorLight{{110.720000f,-11.635000f,151.040000f}};
} // namespace horde::gameplay::bellwether

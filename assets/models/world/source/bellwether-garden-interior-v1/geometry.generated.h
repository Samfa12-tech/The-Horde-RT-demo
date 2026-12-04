#pragma once
#include <array>
#include <cstddef>
#include <string_view>
#include <utility>
namespace horde::gameplay::bellwether {
inline constexpr std::size_t kGardenInteriorRemovedNetContacts=156, kGardenInteriorAddedNetContacts=0, kGardenInteriorFloor=16, kGardenInteriorDetailTriangles=1852;
inline constexpr std::array<std::pair<std::string_view,std::size_t>,3> kGardenInteriorDetailByMaterial{{{"HordeHearthChar",340u},{"HordeTavernTimber",740u},{"HordeTownRoofClay",772u}}};
inline constexpr std::array<float,3> kGardenInteriorThreshold{{43.3f,-10.4085254f,118.2f}};
inline constexpr std::array<float,3> kGardenInteriorExistingWindowFlame{{39.7799992f,-9.1585254f,123.64f}};
inline constexpr std::array<float,3> kGardenInteriorExistingWindowLight{{39.7549992f,-9.0685254f,123.675f}};
}

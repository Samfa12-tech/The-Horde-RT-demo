#pragma once
#include <array>
#include <cstddef>
#include <string_view>
#include <utility>
namespace horde::gameplay::bellwether {
inline constexpr std::size_t kStoreRoomExtraSolid=1884, kStoreRoomExtraGround=14, kStoreRoomStockTriangles=1556;
inline constexpr std::array<std::pair<std::string_view,std::size_t>,3> kStoreRoomStockByMaterial{{{"HordeHearthChar",448u},{"HordeTavernTimber",504u},{"HordeTownRoofClay",604u}}};
inline constexpr std::array<float,3> kStorePackingFlame{{55.530000f,-10.603000f,158.890000f}};
inline constexpr std::array<float,3> kStorePackingLight{{55.530000f,-10.537000f,158.890000f}};
}

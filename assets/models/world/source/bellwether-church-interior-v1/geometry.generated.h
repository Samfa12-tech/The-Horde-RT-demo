#pragma once
#include <array>
#include <cstddef>
#include <string_view>
#include <utility>
namespace horde::gameplay::bellwether {
inline constexpr std::size_t kChurchInteriorRemovedSolidTriangles=60, kChurchInteriorAddedSolidTriangles=112, kChurchInteriorRenderOnlyTriangles=984, kChurchInteriorAddedWalkableTriangles=14;
inline constexpr std::array<std::pair<std::string_view,std::size_t>,3> kChurchInteriorRenderOnlyByMaterial{{{"HordeHearthChar",204u},{"HordeTavernTimber",660u},{"HordeTownRoofClay",120u}}};
inline constexpr std::array<float,3> kChurchInteriorDoorThreshold{{76.3f,-2.3577871f,73.2f}};
inline constexpr std::array<float,3> kChurchInteriorDoorApronToe{{76.3f,-3.0780594f,75.0f}};
inline constexpr std::array<float,3> kChurchInteriorVotiveFlame{{76.3000000f,-0.9567871f,53.4500000f}};
inline constexpr std::array<float,3> kChurchInteriorVotiveLight{{76.3400000f,-0.8567871f,53.4800000f}};
inline constexpr std::array<float,3> kChurchInteriorExistingKeeperFlame{{70.61f,-0.9227866f,74.11f}};
inline constexpr std::array<float,3> kChurchInteriorExistingKeeperLight{{70.648f,-0.8427866f,74.18f}};
}

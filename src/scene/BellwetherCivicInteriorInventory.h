#pragma once
#include <array>
#include <cstddef>
#include <string_view>
#include <utility>

// Exact mesh counts from the civic interior authoring receipts.
namespace horde::scene {
inline constexpr std::size_t kCivicWallAdditions = 264;
inline constexpr std::size_t kCivicWallRemovals = 206;
inline constexpr std::size_t kCivicFloors = 20;
inline constexpr std::size_t kCivicFurnitureDetail = 5370;
inline constexpr std::array<std::pair<std::string_view, std::size_t>, 4> kCivicDetailByMaterial{{
    {"HordeHearthChar", 1800u},
    {"HordeTavernTimber", 1964u},
    {"HordeTownRoofClay", 808u},
    {"HordeTownStone", 798u}
}};
} // namespace horde::scene

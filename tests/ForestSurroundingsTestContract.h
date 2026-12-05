#pragma once

#include "../assets/models/world/source/forest-surroundings-v1/native-layout.generated.h"
#include <array>
#include <cstddef>

namespace horde::tests {

inline constexpr std::size_t kForestSurroundingsTreeContactTriangles = [] {
    // Bark triangles intersecting the lower three metres in pine-middle,
    // alder-middle, pine-far and alder-far, in source asset order.
    constexpr std::array<std::size_t,4> lowerBarkTriangles{61,61,10,10};
    std::size_t total=0;
    for(const auto& tree:scene::surroundings_layout::trees)
        total+=lowerBarkTriangles.at(tree.asset);
    return total;
}();

} // namespace horde::tests

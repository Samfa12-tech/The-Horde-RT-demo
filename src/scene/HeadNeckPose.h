#pragma once

#include "gameplay/dialogue/HeadNeckAttention.h"
#include "scene/assets/SkinnedMeshAsset.h"
#include <array>
#include <cmath>
#include <cstddef>
#include <string_view>

namespace horde::scene {

inline SkinnedNodeRotation HeadNeckRotation(std::string_view nodeName,
    gameplay::dialogue::HeadNeckAttentionPose attention,float weight) {
    const float pitch=attention.pitch*weight*.5f;
    const float yaw=attention.yaw*weight*.5f;
    return {nodeName,{std::sin(pitch)*std::cos(yaw),
        std::cos(pitch)*std::sin(yaw),
        std::sin(pitch)*std::sin(yaw),
        std::cos(pitch)*std::cos(yaw)}};
}

struct HeadNeckRotationSet {
    std::array<SkinnedNodeRotation,2> rotations{};
    std::size_t count=0;
};

inline HeadNeckRotationSet ResidentHeadNeckRotations(
    gameplay::dialogue::HeadNeckAttentionPose attention,bool hasHead,bool hasNeck) {
    HeadNeckRotationSet result;
    if(hasHead&&hasNeck) {
        result.rotations[0]=HeadNeckRotation("Head",attention,.30f);
        result.rotations[1]=HeadNeckRotation("neck",attention,.70f);
        result.count=2;
    } else if(hasHead) {
        result.rotations[0]=HeadNeckRotation("Head",attention,1.f);
        result.count=1;
    } else if(hasNeck) {
        result.rotations[0]=HeadNeckRotation("neck",attention,1.f);
        result.count=1;
    }
    return result;
}

} // namespace horde::scene

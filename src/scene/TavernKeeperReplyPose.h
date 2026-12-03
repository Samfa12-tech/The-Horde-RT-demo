#pragma once

#include "scene/HeadNeckPose.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <string_view>

namespace horde::scene {

inline constexpr float kTavernKeeperReplyMotionEnd = 4.65f;
inline constexpr std::array<std::string_view, 3> kTavernKeeperReplyNodes{
    "Spine01", "RightArm", "RightForeArm"};

struct TavernKeeperReplyKey {
    float seconds;
    float leanDegrees;
    float nodDegrees;
    float upperArmDegrees;
    float forearmDegrees;
    float restingPitchWeight;
};

// A small forward acknowledgment on the opening phrase, a hand accent on the
// reply, and a return to the standing pose before the speaking turn changes.
// The admitted keeper rig has no separate jaw control. The original voice
// remains the timing authority, while the chest, head and arm carry the beat.
inline constexpr std::array kTavernKeeperReplyKeys{
    TavernKeeperReplyKey{0.f,  0.f, 0.f,  0.f,  0.f, 1.f},
    TavernKeeperReplyKey{.18f, 1.f, 2.f,  3.f, 10.f, .70f},
    TavernKeeperReplyKey{.62f, 5.f, 8.f, 14.f, 50.f, 0.f},
    TavernKeeperReplyKey{1.35f, 4.f, 1.f, 12.f, 43.f, 0.f},
    TavernKeeperReplyKey{2.48f, 2.f, 0.f,  7.f, 29.f, 0.f},
    TavernKeeperReplyKey{2.92f, 3.f, 4.f, 11.f, 39.f, 0.f},
    TavernKeeperReplyKey{3.42f, 2.f, 1.f,  7.f, 23.f, .30f},
    TavernKeeperReplyKey{kTavernKeeperReplyMotionEnd, 0.f, 0.f, 0.f, 0.f, 1.f},
};

struct TavernKeeperReplyPose {
    std::array<SkinnedNodeRotation, kTavernKeeperReplyNodes.size()> rotations;
    gameplay::dialogue::HeadNeckAttentionPose attention;
};

inline TavernKeeperReplyPose SampleTavernKeeperReply(float seconds,
        gameplay::dialogue::HeadNeckAttentionPose restingAttention)
{
    seconds = std::isfinite(seconds) ? std::clamp(seconds, 0.f, kTavernKeeperReplyMotionEnd) : 0.f;
    auto next = std::upper_bound(kTavernKeeperReplyKeys.begin(), kTavernKeeperReplyKeys.end() - 1,
        seconds, [](float time, const TavernKeeperReplyKey& key) { return time < key.seconds; });
    const auto& from = *(next - 1);
    const auto& to = *next;
    const float t = (seconds - from.seconds) / (to.seconds - from.seconds);
    const float u = t * t * (3.f - 2.f * t);
    const auto sample = [&](float TavernKeeperReplyKey::*field) {
        return std::lerp(from.*field, to.*field, u);
    };
    const auto rotate = [](std::string_view node, std::array<float, 3> axis, float degrees) {
        const float halfAngle = degrees * std::numbers::pi_v<float> / 360.f;
        const float sine = std::sin(halfAngle);
        return SkinnedNodeRotation{node, {axis[0] * sine, axis[1] * sine, axis[2] * sine, std::cos(halfAngle)}};
    };
    // Actor-space sagittal rotation expressed in each joint's local axes at
    // Warden|idle. The spine and arms are the only additive body joints.
    const auto& nodes = kTavernKeeperReplyNodes;
    const float pitchWeight = sample(&TavernKeeperReplyKey::restingPitchWeight);
    return {{rotate(nodes[0], { .999970f, .005452f,-.005537f}, sample(&TavernKeeperReplyKey::leanDegrees)),
             rotate(nodes[1], { .615450f, .315517f,-.722267f}, sample(&TavernKeeperReplyKey::upperArmDegrees)),
             rotate(nodes[2], { .401459f, .175926f,-.898822f}, sample(&TavernKeeperReplyKey::forearmDegrees))},
            {restingAttention.yaw,
             restingAttention.pitch * pitchWeight +
                sample(&TavernKeeperReplyKey::nodDegrees) * std::numbers::pi_v<float> / 180.f}};
}

} // namespace horde::scene

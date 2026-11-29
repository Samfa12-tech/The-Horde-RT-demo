#pragma once

#include <algorithm>
#include <cmath>

namespace horde::gameplay::dialogue {

struct HeadNeckAttentionPose {
    float yaw=0.f;
    float pitch=0.f;
    bool operator==(const HeadNeckAttentionPose&) const=default;
};

// Transient look direction in the actor's model-facing frame. Angles are
// split across the head and neck by the rendering pose recipe.
class HeadNeckAttention {
public:
    const HeadNeckAttentionPose& State() const { return pose_; }
    void Reset() { yaw_=pitch_=0.f; pose_={}; }

    const HeadNeckAttentionPose& Step(float seconds, bool eligible,
        float actorX, float actorY, float actorZ, float actorYaw, float headWorldY,
        float listenerX, float listenerY, float listenerZ) {
        if (!std::isfinite(seconds) || seconds<=0.f) return pose_;
        const float dt=std::min(seconds,.05f);
        float targetYaw=0.f,targetPitch=0.f;
        if (eligible && std::isfinite(actorX) && std::isfinite(actorY) &&
            std::isfinite(actorZ) && std::isfinite(actorYaw) && std::isfinite(headWorldY) &&
            std::isfinite(listenerX) && std::isfinite(listenerY) && std::isfinite(listenerZ)) {
            const float dx=listenerX-actorX,dz=listenerZ-actorZ;
            const float horizontal=std::hypot(dx,dz);
            if(horizontal>=.45f && horizontal<=4.0f) {
                // The model faces imported +Z. Convert the world offset into the
                // same local-left/local-forward frame used by Kit's acting recipe.
                const float sine=std::sin(actorYaw),cosine=std::cos(actorYaw);
                const float localLeft=-cosine*dx-sine*dz;
                const float localForward=sine*dx-cosine*dz;
                const float angle=std::atan2(localLeft,localForward);
                if (localForward>0.f && std::abs(angle)<=1.08f) {
                    constexpr float yawLimit=.42f;
                    constexpr float minimumPitch=-.18f,maximumPitch=.23f;
                    targetYaw=std::clamp(angle,-yawLimit,yawLimit);
                    targetPitch=std::clamp(std::atan2(headWorldY-listenerY,horizontal),
                        minimumPitch,maximumPitch);
                }
            }
        }

        // Smoothly follow nearby movement and return to neutral after the
        // listener leaves. The published angles use a small cache deadband so
        // tiny sub-degree changes do not force another resident skin/refit.
        constexpr float response=4.5f;
        const float blend=1.f-std::exp(-response*dt);
        yaw_+= (targetYaw-yaw_)*blend;
        pitch_+=(targetPitch-pitch_)*blend;
        constexpr float cacheAngleStep=.025f;
        pose_.yaw=std::round(yaw_/cacheAngleStep)*cacheAngleStep;
        pose_.pitch=std::round(pitch_/cacheAngleStep)*cacheAngleStep;
        return pose_;
    }

private:
    float yaw_=0.f,pitch_=0.f;
    HeadNeckAttentionPose pose_{};
};

} // namespace horde::gameplay::dialogue

#pragma once

#include "gameplay/effects/BellwetherHearth.h"

namespace horde::gameplay::effects {

struct BellwetherRoomLamp {
    std::uint32_t id;
    std::array<float,3> flame;
    std::array<float,3> light;
    float range;
    float strength;
    bool forge=false;
};

// The physical cups remain in the town mesh. Only the nearest room light
// needs a fixed-step flame, and it competes for the existing world light slots.
inline constexpr std::array kBellwetherRoomLamps{
    BellwetherRoomLamp{0x42303349u,{36.95f,-9.36f,121.16f},{36.95f,-9.27f,121.16f},8.5f,3.8f},
    BellwetherRoomLamp{0x42303549u,{129.12f,-11.92497f,112.12f},{129.08f,-11.84497f,112.12f},9.f,4.8f},
    BellwetherRoomLamp{0x42303249u,{76.3f,-.9567871f,53.45f},{76.34f,-.8567871f,53.48f},13.f,4.f},
    BellwetherRoomLamp{0x42303649u,{110.55f,-11.935f,151.12f},{110.72f,-11.635f,151.04f},12.f,4.2f,true},
};

inline FireEmitterState MakeBellwetherRoomFire(const BellwetherRoomLamp& room) {
    auto fire=room.forge?MakeBellwetherHearthFireEmitter():MakeBellwetherOilLamp(room.id,room.id);
    fire.stableId=room.id;
    fire.seed=room.id;
    fire.authoredStrengthScale=room.strength;
    return fire;
}

inline const BellwetherRoomLamp* NearbyBellwetherRoomLamp(float x,float z) {
    const BellwetherRoomLamp* nearest=nullptr;
    float best=std::numeric_limits<float>::max();
    for(const auto& lamp:kBellwetherRoomLamps) {
        const float dx=x-lamp.flame[0],dz=z-lamp.flame[2];
        const float distance=dx*dx+dz*dz;
        if(distance<=lamp.range*lamp.range && distance<best) {
            nearest=&lamp;
            best=distance;
        }
    }
    return nearest;
}
} // namespace horde::gameplay::effects

#pragma once
#include "scene/atmosphere/IndoorDust.h"
#include "gameplay/effects/BellwetherHearth.h"

namespace horde::scene::atmosphere {
// Cap centres from bellwether-shell-v4, B01/B03/B06. The original authored
// chimneys remain untouched. Smoke uses the shared RT-depth-clipped, lit
// analytic particle path: no new lights, geometry, textures or AS updates.
inline constexpr std::array<Vec3,3> kBellwetherChimneyCaps{{
    {{95.36f,-0.27955078125f,109.28f}},
    {{38.98f,-3.878525390625f,116.76f}},
    {{111.44f,-6.7426123046875f,153.52f}}
}};
inline bool ChimneySmokeNearby(const DustCamera& camera) noexcept {
    if(!Finite(camera.origin))return false;
    for(const auto& cap:kBellwetherChimneyCaps)
        if(Dot(Sub(cap,camera.origin),Sub(cap,camera.origin))<180.f*180.f)return true;
    return false;
}
inline bool AppendSmokeMote(Vec3 p,float radius,float opacity,const DustCamera& camera,
                           DustFrame& frame,DustWork& work) noexcept {
    DustProjection projection;
    if(!ProjectDustSphere(p,radius,camera,projection))return false;
    const unsigned index=work.generatedMotes++;
    frame.motes[index].positionRadius={p[0],p[1],p[2],radius};
    frame.motes[index].response={opacity,0,0,0};
    ++work.projectedMotes;
    const auto tx=[](float v){return unsigned(std::clamp(v,0.f,.999999f)*kDustTileColumns);};
    const auto ty=[](float v){return unsigned(std::clamp(v,0.f,.999999f)*kDustTileRows);};
    for(unsigned y=ty(projection.top);y<=ty(projection.bottom);++y)
        for(unsigned x=tx(projection.left);x<=tx(projection.right);++x) {
            auto& tile=frame.tiles[y*kDustTileColumns+x];
            const auto free=std::find(tile.begin(),tile.end(),kDustEmptyCandidate);
            if(free==tile.end()){++work.overflowReferences;continue;}
            *free=index;++work.tileReferences;
        }
    return true;
}
inline unsigned OverlayChimneySmoke(horde::graphics::DustQuality quality,
    const DustCamera& camera,double seconds,DustFrame& frame,DustWork& work) {
    if(!horde::graphics::ValidDustQuality(quality) || quality==horde::graphics::DustQuality::Off || !ChimneySmokeNearby(camera) ||
       !std::isfinite(seconds) || seconds<0)return 0;
    const unsigned count=quality==horde::graphics::DustQuality::Low?3u:5u;
    unsigned added=0;
    for(unsigned chimney=0;chimney<kBellwetherChimneyCaps.size();++chimney) {
        const auto cap=kBellwetherChimneyCaps[chimney];
        const float distance=std::sqrt(Dot(Sub(cap,camera.origin),Sub(cap,camera.origin)));
        if(distance>=180.f)continue;
        for(unsigned n=0;n<count && work.generatedMotes<48;++n) {
            // Absolute simulation time: smooth birth/death, deterministic on
            // recreation, stationary while paused, never camera-relative.
            const float age=float(std::fmod(seconds*.065+double(n)/count+chimney*.137,1.0));
            const float fade=std::clamp(age*10.f,0.f,1.f)*std::clamp((1.f-age)*4.f,0.f,1.f)*
                std::clamp((180.f-distance)/25.f,0.f,1.f);
            const Vec3 p{cap[0]+age*2.2f+.18f*std::sin(age*9.f+chimney),
                cap[1]+.10f+age*6.5f,cap[2]+age*.9f};
            const float radius=.34f+age*1.35f;
            if(AppendSmokeMote(p,radius,.28f*fade,camera,frame,work))++added;
        }
    }
    work.smokeMotes+=added;
    return added;
}

inline unsigned OverlayHearthSmoke(horde::graphics::DustQuality quality,
    const DustCamera& camera,double seconds,std::span<const horde::gameplay::effects::FireEmitterState> fires,
    DustFrame& frame,DustWork& work) noexcept {
    using namespace horde::gameplay::effects;
    if(!horde::graphics::ValidDustQuality(quality) || quality==horde::graphics::DustQuality::Off ||
       !Finite(camera.origin) || !std::isfinite(seconds) || seconds<0)return 0;
    const auto hearth=std::find_if(fires.begin(),fires.end(),[](const FireEmitterState& fire) {
        return fire.stableId==kBellwetherHearthEmitterId;
    });
    if(hearth==fires.end())return 0;
    const auto& transform=hearth->worldFromFlame;
    const Vec3 flame{transform[12],transform[13],transform[14]};
    const float strength=hearth->strength*hearth->fuel;
    if(!Finite(flame) || !std::isfinite(strength) || strength<=.001f)return 0;
    constexpr float reach=9.f;
    const auto delta=Sub(flame,camera.origin);
    const float distanceSquared=Dot(delta,delta);
    if(distanceSquared>=reach*reach)return 0;
    const float distanceFade=std::clamp((reach-std::sqrt(distanceSquared))/2.f,0.f,1.f);
    const unsigned count=quality==horde::graphics::DustQuality::Low?2u:3u;
    unsigned added=0;
    for(unsigned n=0;n<count && work.generatedMotes<48;++n) {
        const float age=float(std::fmod(seconds*.23+double(n)/count,1.0));
        const float fade=std::clamp(age*8.f,0.f,1.f)*std::clamp((1.f-age)*3.5f,0.f,1.f);
        // The west-wall firebox opens east. A slight curl toward that opening
        // thins out under the lintel, using the same RT depth and fire light as the roof smoke.
        const Vec3 p{flame[0]+.05f+age*.21f,flame[1]+.57f+age*.58f,
            flame[2]+age*.085f*std::sin(age*7.f+n)};
        const float radius=.105f+age*.115f;
        const float opacity=.105f*fade*distanceFade*std::min(strength,1.f);
        if(opacity>0.f && AppendSmokeMote(p,radius,opacity,camera,frame,work))++added;
    }
    work.smokeMotes+=added;
    return added;
}
} // namespace horde::scene::atmosphere

#include "scene/ShowcaseIndoorDust.h"
#include "scene/atmosphere/HitParticleDust.h"
#include "scene/atmosphere/ForestFireflies.h"
#include "scene/atmosphere/ChimneySmoke.h"
#include <iostream>
#include <limits>
#include <cstring>
using namespace horde::scene::atmosphere;
using horde::graphics::DustQuality;
int main(){
    unsigned failures=0; auto check=[&](bool pass,const char* message){if(!pass){++failures;std::cerr<<message<<'\n';}};
    auto zones=horde::scene::kShowcaseIndoorDust;
    check(ValidateDustZones(zones),"authored zones admitted");
    auto bad=zones; bad[0].minimum[0]=bad[0].maximum[0]; check(!ValidateDustZones(bad),"empty bounds rejected");
    bad=zones;bad[0].drift[0]=std::numeric_limits<float>::infinity();check(!ValidateDustZones(bad),"invalid drift rejected");
    bad=zones;bad[1].id=bad[0].id;check(!ValidateDustZones(bad),"duplicate identity rejected");
    std::array<IndoorDustZone,5> overflow{};check(!ValidateDustZones(overflow),"zone capacity enforced");
    for(auto z:zones) for(unsigned n=0;n<32;++n)for(double t:{0.,1.,60.,3600.}){
        auto p=DustPosition(z,n,t);float norm=0;
        for(unsigned a=0;a<3;++a){check(p[a]>z.minimum[a]&&p[a]<z.maximum[a],"motion stays in bounds");
            const float q=(p[a]-(z.minimum[a]+z.maximum[a])*0.5f)/((z.maximum[a]-z.minimum[a])*0.5f);norm+=q*q;}
        if(z.shape==DustZoneShape::Ellipsoid)check(norm<1,"ellipsoid clips conservative support");
        check(p==DustPosition(z,n,t),"motion deterministic");
    }
    DustCamera camera{{0,0.7f,0},0,0,16.0f/9}; DustFrame frame{}, repeat{};DustWork work;
    std::memset(&frame,0x35,sizeof(frame));repeat=frame;
    check(BuildDustFrame(bad,DustQuality::Off,{},-1,frame,work)&&std::memcmp(&frame,&repeat,sizeof(frame))==0 &&
        work.generatedMotes==0&&work.tileReferences==0,"Off skips even invalid data and leaves upload bytes untouched");
    check(BuildDustFrame(zones,DustQuality::Low,camera,1,frame,work)&&work.generatedMotes==16&&work.projectedMotes>0,"Low selected zone and motes");
    DustWork again;check(BuildDustFrame(zones,DustQuality::Low,camera,1,repeat,again)&&
        std::memcmp(&frame,&repeat,sizeof(frame))==0,"paused frame identical");
    for(auto tile:frame.tiles)for(auto index:tile)check(index==kDustEmptyCandidate||index<16,"candidate bounds");
    check(BuildDustFrame(zones,DustQuality::Standard,camera,1,frame,work)&&work.generatedMotes==32,"Standard scales population");
    check(!BuildDustFrame(zones,static_cast<DustQuality>(3),camera,0,frame,work),"invalid quality rejected");
    DustProjection projection;check(ProjectDustSphere({0,0.7f,-2},0.012f,camera,projection),"visible sphere projects");
    check(!ProjectDustSphere({0,0.7f,2},0.012f,camera,projection),"behind camera rejected");
    check(!ProjectDustSphere({0,0.7f,-0.1f},0.012f,camera,projection),"near plane rejected");
    for(float aspect:{0.5f,1.0f,1.77778f,2.5f})for(float yaw:{-3.0f,0.0f,1.2f})for(float pitch:{-0.32f,0.0f,0.28f}) {
        auto c=camera;c.aspect=aspect;c.yaw=yaw;c.pitch=pitch;
        Vec3 f{std::sin(yaw),-0.05f+pitch,-std::cos(yaw)};
        float len=std::sqrt(Dot(f,f));for(float& v:f)v/=len;
        Vec3 center{c.origin[0]+f[0]*2,c.origin[1]+f[1]*2,c.origin[2]+f[2]*2};
        DustProjection projected;check(ProjectDustSphere(center,0.012f,c,projected),"camera rotation and aspect admitted");
        check(projected.left<0.5f&&projected.right>0.5f&&projected.top<0.5f&&projected.bottom>0.5f,
            "conservative sphere contains actual forward-ray UV at all pitch/aspect cases");
    }
    std::array<IndoorDustZone,4> overlaps;for(unsigned i=0;i<4;++i){overlaps[i]=zones[0];overlaps[i].id=4-i;}
    check(BuildDustFrame(overlaps,DustQuality::Standard,camera,0,frame,work)&&work.admittedZones==2&&work.generatedMotes==64,"overlap capped to two stable IDs");
    for(auto tile:frame.tiles)for(auto index:tile)check(index==kDustEmptyCandidate||index<64,"overflow never produces invalid index");
    auto moved=camera;moved.origin[0]=0.1f;BuildDustFrame(zones,DustQuality::Low,moved,1,repeat,again);
    // Compare same seed/quality, independently of overlap fixture above.
    BuildDustFrame(zones,DustQuality::Low,camera,1,frame,work);
    check(repeat.motes[0].positionRadius==frame.motes[0].positionRadius,"camera never translates motes");
    DustFrameCache cache;
    check(cache.Build(zones,DustQuality::Low,camera,1,frame,work)==DustUploadDecision::Changed,"first upload needed");
    check(cache.Build(zones,DustQuality::Low,camera,1,frame,work)==DustUploadDecision::Changed,"failed/uncommitted upload cannot seed reuse");
    cache.Commit(zones,DustQuality::Low,camera,1);
    check(cache.Build(zones,DustQuality::Low,camera,1,frame,work)==DustUploadDecision::Unchanged&&work.generatedMotes==0,"pause reuses uploaded data with no owned updates");
    check(cache.Build(zones,DustQuality::Off,camera,1,frame,work)==DustUploadDecision::Disabled&&work.generatedMotes==0,"Off invalidates safely without generating");
    check(cache.Build(zones,DustQuality::Low,camera,1,frame,work)==DustUploadDecision::Changed,"re-enable repopulates safely");
    cache.Commit(zones,DustQuality::Low,camera,1);cache.Invalidate();
    check(cache.Build(zones,DustQuality::Low,camera,1,frame,work)==DustUploadDecision::Changed,"lifecycle reset never reuses stale storage");
    using namespace horde::gameplay::effects;
    using horde::gameplay::simulation::EntityId;
    EnemyHitParticles hits;
    check(!hits.Active() && !hits.Add(0,EntityId::SkeletonA,{0,1,-2},{1,0,0}),"no anonymous or preparation burst");
    check(!hits.Add(1,EntityId::Player,{0,1,-2},{1,0,0}) &&
        !hits.Add(1,EntityId::SkeletonA,{NAN,1,-2},{1,0,0}) &&
        !hits.Add(1,EntityId::SkeletonA,{0,1,-2},{0,0,0}),"bad identity or contact tuple fails closed");
    check(hits.Add(1,EntityId::SkeletonA,{0,1,-2},{1,0,0}) &&
        !hits.Add(1,EntityId::SkeletonA,{0,1,-2},{1,0,0}),"one burst per accepted semantic contact");
    hits.Step(.1f); auto frozen=hits;
    check(HitParticlePosition(hits.bursts[0],0)[0]>0 &&
        HitParticlePosition(hits.bursts[0],0)==HitParticlePosition(frozen.bursts[0],0),"fan follows frozen cut direction independent of render cadence");
    auto negative=hits.bursts[0];negative.direction={-1,0,0};
    check(HitParticlePosition(negative,0)[0]<0,"opposite cut reverses travel");
    check(hits.Add(2,EntityId::Lich,{.1f,1,-2},{0,0,-1}),"Keeper uses second bounded burst");
    BuildDustFrame(zones,DustQuality::Standard,camera,1,frame,work);
    const auto bytesBefore=frame;
    OverlayHitParticles(hits,DustQuality::Off,camera,frame,work);
    check(std::memcmp(&frame,&bytesBefore,sizeof(frame))==0,"Off adds no contact upload or work");
    OverlayHitParticles(hits,DustQuality::Low,camera,frame,work);
    check(work.combatMotes==8 && frame.motes[56].response[2]==1 && frame.motes[60].response[2]==2,"Low keeps four chips/drops per real contact with distinct material tags");
    BuildDustFrame(overlaps,DustQuality::Standard,camera,1,frame,work);
    OverlayHitParticles(hits,DustQuality::Standard,camera,frame,work);
    check(work.combatMotes==16 && work.combatReplacedMotes==16,"Standard shares 64 slots with explicit ambient displacement accounting");
    unsigned references=0;
    for(auto tile:frame.tiles)for(auto id:tile)if(id!=kDustEmptyCandidate){++references;check(id<64,"combat never creates fifth tile candidate or invalid upload index");}
    check(references==work.tileReferences,"tile accounting remains exact after displacement");
    const auto anchor=hits.bursts[0].origin;
    auto rotated=camera;rotated.yaw=.6f;rotated.aspect=.6f;
    BuildDustFrame(zones,DustQuality::Low,rotated,1,repeat,again);
    OverlayHitParticles(hits,DustQuality::Low,rotated,repeat,again);
    check(repeat.motes[56].positionRadius==frame.motes[48].positionRadius && hits.bursts[0].origin==anchor,"camera/portrait projection never moves world burst");
    auto copy=hits;hits.Step(kHitBurstLifetime);
    check(!hits.Active() && copy.Active(),"all bursts expire bounded; immutable snapshot copy remains owned");
    copy.Clear();check(!copy.Active() && !copy.Add(1,EntityId::SkeletonA,{0,1,-2},{1,0,0}),"pause/reset cancels particles and cannot replay an old semantic contact");
    DustCamera forestCamera{{kForestFireflyPockets[0][0],1.3f,kForestFireflyPockets[0][1]+5.f},0,0,16.f/9};
    unsigned groundCalls=0;
    const auto ground=[&](float,float)->std::optional<float>{++groundCalls;return 0.f;};
    BuildDustFrame({},DustQuality::Standard,forestCamera,2,frame,work);
    const auto emptyFrame=frame;
    for(auto q:{DustQuality::Off,DustQuality::Low}) {
        check(OverlayForestFireflies(q,forestCamera,2,ground,frame,work)==0 && groundCalls==0 &&
            std::memcmp(&frame,&emptyFrame,sizeof(frame))==0,"Low/Off fireflies do no ground queries or uploads");
    }
    const auto flies=OverlayForestFireflies(DustQuality::Standard,forestCamera,2,ground,frame,work);
    check(flies==4 && work.generatedMotes==4 && work.projectedMotes>0,"nearby forest pocket produces only four bounded fireflies");
    for(const auto& pocket:kForestFireflyPockets) {
        auto approach=forestCamera;approach.origin={pocket[0],1.3f,pocket[1]-5.f};approach.yaw=3.14159265359f;
        DustFrame routeFrame;DustWork routeWork;
        BuildDustFrame({},DustQuality::Standard,approach,2,routeFrame,routeWork);
        check(OverlayForestFireflies(DustQuality::Standard,approach,2,ground,routeFrame,routeWork)==4 && routeWork.projectedMotes>0,
            "each current forest-route pocket projects its existing four motes from the forward approach");
    }
    const auto firstFlies=frame;
    for(unsigned i=0;i<flies;++i)check(frame.motes[i].response[2]==3 && frame.motes[i].positionRadius[1]>.5f &&
        frame.motes[i].positionRadius[1]<1.6f,"fireflies follow real ground and carry emissive type");
    BuildDustFrame({},DustQuality::Standard,forestCamera,2,repeat,again);
    auto nearbyCamera=forestCamera;nearbyCamera.origin[0]+=.1f;
    OverlayForestFireflies(DustQuality::Standard,nearbyCamera,2,ground,repeat,again);
    check(repeat.motes[0].positionRadius==firstFlies.motes[0].positionRadius,"fireflies are world anchored, not camera following");
    BuildDustFrame({},DustQuality::Standard,forestCamera,2.01,repeat,again);
    OverlayForestFireflies(DustQuality::Standard,forestCamera,2.01,ground,repeat,again);
    const auto p0=firstFlies.motes[0].positionRadius,p1=repeat.motes[0].positionRadius;
    check(p0!=p1 && std::abs(p0[0]-p1[0])<.002f && std::abs(p0[1]-p1[1])<.002f &&
        std::abs(p0[2]-p1[2])<.002f,"firefly motion is gentle and simulation-time driven");
    BuildDustFrame({},DustQuality::Standard,forestCamera,2,repeat,again);
    check(OverlayForestFireflies(DustQuality::Standard,forestCamera,2,
        [](float,float)->std::optional<float>{return std::nullopt;},repeat,again)==0 && again.generatedMotes==0,
        "missing ground produces no invented firefly height");
    DustCamera distant=forestCamera;distant.origin[0]+=100;
    groundCalls=0;
    check(OverlayForestFireflies(DustQuality::Standard,distant,2,ground,repeat,again)==0 && groundCalls==0,
        "distant forest skips ground work entirely");
    // Dense ambient input plus contact feedback must retain the64-slot contract.
    BuildDustFrame(overlaps,DustQuality::Standard,camera,2,frame,work);
    OverlayForestFireflies(DustQuality::Standard,forestCamera,2,ground,frame,work);
    EnemyHitParticles mixed;
    mixed.Add(1,EntityId::SkeletonA,{kForestFireflyPockets[0][0],1,kForestFireflyPockets[0][1]+2.f},{1,0,0});
    mixed.Add(2,EntityId::Lich,{kForestFireflyPockets[0][0],1,kForestFireflyPockets[0][1]+2.f},{1,0,0});
    OverlayHitParticles(mixed,DustQuality::Standard,forestCamera,frame,work);
    check(work.generatedMotes<=64 && work.combatMotes==16 && frame.motes[48].response[2]==1 &&
        frame.motes[56].response[2]==2,"fireflies preserve contact priority and fixed upload capacity");
    references=0;
    for(auto tile:frame.tiles)for(auto id:tile)if(id!=kDustEmptyCandidate){++references;check(id<64,"firefly tile indices bounded");}
    check(references==work.tileReferences,"firefly/contact tile references remain exactly accounted");
    BuildDustFrame({},DustQuality::Low,forestCamera,2,repeat,again);
    check(again.generatedMotes==0,"Standard to Low rebuild clears fireflies");
    const DustCamera townCamera{{80.f,8.f,80.f},2.8f,-.10f,16.f/9.f};
    for(auto q:{DustQuality::Off,DustQuality::Low,DustQuality::Standard}) {
        frame={};for(auto& tile:frame.tiles)tile.fill(kDustEmptyCandidate);
        BuildDustFrame({},q,townCamera,4,frame,work);
        const auto untouched=frame;
        const auto emitted=OverlayChimneySmoke(q,townCamera,4,frame,work);
        check(q==DustQuality::Off ? emitted==0 && std::memcmp(&untouched,&frame,sizeof(frame))==0 :
            emitted>0 && emitted<=(q==DustQuality::Low?9u:15u),"smoke has bounded quality counts and a byte-neutral Off path");
        check(work.smokeMotes==emitted && work.generatedMotes<48,"smoke reserves combat slots");
        references=0;
        for(auto tile:frame.tiles)for(auto id:tile)if(id!=kDustEmptyCandidate){
            ++references;check(id<work.generatedMotes,"smoke projection indices belong to live slots");}
        check(references==work.tileReferences,"smoke tile references accounted exactly");
        for(unsigned i=0;i<emitted;++i)check(frame.motes[i].response[2]==0 && frame.motes[i].response[0]<=.28f,
            "smoke reuses lit particles, not emissive fireflies");
        const auto frozen=frame;
        repeat={};for(auto& tile:repeat.tiles)tile.fill(kDustEmptyCandidate);
        BuildDustFrame({},q,townCamera,4,repeat,again);
        OverlayChimneySmoke(q,townCamera,4,repeat,again);
        check(std::memcmp(&frozen,&repeat,sizeof(frame))==0,"recreation at fixed simulation time is deterministic");
    }
    BuildDustFrame({},DustQuality::Standard,townCamera,4,frame,work);
    check(OverlayChimneySmoke(DustQuality::Standard,townCamera,std::numeric_limits<double>::quiet_NaN(),frame,work)==0,
        "nonfinite smoke time fails closed");
    auto farTown=townCamera;farTown.origin[0]=-1000;
    check(!ChimneySmokeNearby(farTown) && OverlayChimneySmoke(DustQuality::Standard,farTown,4,frame,work)==0,
        "distant smoke has no projection/upload work");
    work.generatedMotes=48;
    check(OverlayChimneySmoke(DustQuality::Standard,townCamera,4,frame,work)==0 && work.generatedMotes==48,
        "smoke never overwrites full ambient or contact reservations");
    {
        using namespace horde::gameplay::effects;
        const auto& fire=kBellwetherHearthFlame;
        const FireEmitterState hearth{.stableId=kBellwetherHearthEmitterId,
            .worldFromFlame={1,0,0,0,0,1,0,0,0,0,1,0,fire[0],fire[1],fire[2],1},.worldFromLight={}};
        std::array fires{hearth};
        const DustCamera hearthCamera{{fire[0]+3.2f,fire[1]+1.45f,fire[2]},-1.5707963f,-.10f,16.f/9.f};
        for(auto q:{DustQuality::Off,DustQuality::Low,DustQuality::Standard}) {
            frame={};for(auto& tile:frame.tiles)tile.fill(kDustEmptyCandidate);
            BuildDustFrame({},q,hearthCamera,4,frame,work);
            const auto untouched=frame;
            const auto emitted=OverlayHearthSmoke(q,hearthCamera,4,fires,frame,work);
            check(q==DustQuality::Off ? emitted==0 && std::memcmp(&untouched,&frame,sizeof(frame))==0 :
                emitted==(q==DustQuality::Low?2u:3u),"lit hearth wisps obey the particle quality setting");
            check(work.smokeMotes==emitted && work.generatedMotes==emitted,"hearth wisps occupy ambient slots only");
            for(unsigned i=0;i<emitted;++i) {
                const auto& [x,y,z,radius]=frame.motes[i].positionRadius;
                check(x>fire[0] && x<fire[0]+.27f && y>fire[1]+.57f && y<fire[1]+1.15f &&
                      std::abs(z-fire[2])<.09f && radius<=.22f && frame.motes[i].response[0]<=.105f &&
                      frame.motes[i].response[2]==0.f,"wisps rise and thin under the lintel toward its east-facing mouth");
            }
            repeat=untouched;again={};
            OverlayHearthSmoke(q,hearthCamera,4,fires,repeat,again);
            check(std::memcmp(&frame,&repeat,sizeof(frame))==0,"paused hearth smoke reconstructs identically");
        }
        BuildDustFrame({},DustQuality::Standard,hearthCamera,4,frame,work);
        fires[0].fuel=0;
        check(OverlayHearthSmoke(DustQuality::Standard,hearthCamera,4,fires,frame,work)==0 && work.generatedMotes==0,
            "an extinguished hearth produces no wisps");
        fires[0].fuel=1;
        auto outside=hearthCamera;outside.origin[0]+=9.f;
        check(OverlayHearthSmoke(DustQuality::Standard,outside,4,fires,frame,work)==0 && work.generatedMotes==0,
            "the interior source is local and skips distant projection work");
        work.generatedMotes=47;work.smokeMotes=15;
        check(OverlayHearthSmoke(DustQuality::Standard,hearthCamera,4,fires,frame,work)==1 &&
              work.generatedMotes==48 && work.smokeMotes==16 && frame.motes[48].positionRadius[3]==0.f,
            "a hearth wisp appends to existing roof smoke accounting and preserves combat reservations");
    }
    std::cout<<"IndoorDust failures="<<failures<<'\n'; return failures?1:0;
}

#include "scene/assets/SkinnedMeshAsset.h"
#include "scene/assets/StaticMeshAsset.h"
#include "scene/assets/SkinnedPbrActor.h"
#include "scene/CompanionPose.h"
#include "scene/CompanionAnimationAsset.h"
#include "gameplay/dialogue/CompanionRouteFixture.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <cstring>
#include <tuple>
#include <fstream>
#include <cstdint>
#include <cstdlib>
#include "KitTurnProofValidation.h"
#include "KitTurnContactValidation.h"

namespace {
bool CheckAnalyticTangentFrames() {
    using namespace horde::scene;
    SkinnedClipSet clips{};
    clips.clips[0]={"rotate",false,true};
    clips.clips[1]={"reflect",false,true};
    clips.clips[2]={"hold",true,true};
    for(std::size_t i=3;i<clips.clips.size();++i) clips.clips[i]={"",false,false};
    SkinnedMeshAsset model;std::string diagnostic;
    if(!model.LoadClips(HORDE_SKINNED_PBR_FIXTURE,clips,diagnostic)) {
        std::cerr<<"Analytic skin fixture import failed: "<<diagnostic<<'\n';return false;
    }
    if (model.HasConstantClipPose(SkinnedClip::Idle) || model.HasConstantClipPose(SkinnedClip::Walking) ||
        !model.HasConstantClipPose(SkinnedClip::Attack) || model.HasConstantClipPose(SkinnedClip::Dead) ||
        model.HasConstantClipPose(static_cast<SkinnedClip>(255)))
    {
        std::cerr << "Only the mapped identical-key clip should report a constant pose.\n";
        return false;
    }
    std::vector<TexturedSkinnedRtVertex> vertices;
    std::vector<SkinnedPbrTangent> tangents;
    if (!model.SkinUniquePbr(SkinnedClip::Attack, 0.f, vertices, tangents, diagnostic)) return false;
    const auto heldVertices = vertices;
    const auto heldTangents = tangents;
    for (float time : {.5f, 1.f, 1.75f})
    {
        if (!model.SkinUniquePbr(SkinnedClip::Attack, time, vertices, tangents, diagnostic) ||
            vertices.size() != heldVertices.size() || tangents.size() != heldTangents.size() ||
            std::memcmp(vertices.data(), heldVertices.data(), vertices.size()*sizeof(vertices.front())) != 0 ||
            std::memcmp(tangents.data(), heldTangents.data(), tangents.size()*sizeof(tangents.front())) != 0)
        {
            std::cerr << "The identical-key clip changed its skinned output.\n";
            return false;
        }
    }
    for(const auto clip:{SkinnedClip::Idle,SkinnedClip::Walking}) {
        if(!model.SkinUniquePbr(clip,1,vertices,tangents,diagnostic)||vertices.size()!=3||tangents.size()!=3) return false;
        const bool reflection=clip==SkinnedClip::Walking;
        const std::array<float,4> expected=reflection?std::array<float,4>{-1,0,0,-1}:std::array<float,4>{0,1,0,1};
        for(const auto& frame:tangents) for(std::size_t i=0;i<4;++i)
            if(std::abs(frame.tangent[i]-expected[i])>1e-5f) {
                std::cerr<<"Analytic rotated/reflected tangent mismatch: reflection="<<reflection<<" component="<<i<<'\n';return false;
            }
    }
    // The reflected clip crosses a singular scale: reject it without partial output.
    if(model.SkinUniquePbr(SkinnedClip::Walking,.5f,vertices,tangents,diagnostic)||!vertices.empty()||!tangents.empty()) return false;
    return true;
}

template<class T> bool SameBytes(const std::vector<T>& a,const std::vector<T>& b) {
    return a.size()==b.size() && (a.empty() || std::memcmp(a.data(),b.data(),a.size()*sizeof(T))==0);
}

bool SameActorContract(const horde::scene::assets::StaticMeshAsset& a,
                       const horde::scene::assets::StaticMeshAsset& b) {
    if(a.indices!=b.indices || a.triangleRegions!=b.triangleRegions || a.vertices.size()!=b.vertices.size() ||
       a.primitives.size()!=b.primitives.size() || a.materials.size()!=b.materials.size() ||
       a.nodeTransforms.size()!=b.nodeTransforms.size() || a.sockets.size()!=b.sockets.size())return false;
    for(std::size_t i=0;i<a.vertices.size();++i)if(a.vertices[i].uv0!=b.vertices[i].uv0)return false;
    for(std::size_t i=0;i<a.primitives.size();++i) {
        const auto fields=[](const auto& p){return std::tie(p.vertexOffset,p.indexOffset,p.indexCount,p.materialIndex,p.nodeTransformIndex);};
        if(fields(a.primitives[i])!=fields(b.primitives[i]))return false;
    }
    for(std::size_t i=0;i<a.materials.size();++i) {
        const auto fields=[](const auto& m){return std::tie(m.name,m.baseColorFactor,m.emissiveFactor,m.attenuationColor,
            m.emissiveStrength,m.metallicFactor,m.roughnessFactor,m.occlusionStrength,m.normalScale,m.textureScale,
            m.transmissionFactor,m.ior,m.thicknessFactor,m.attenuationDistance,m.numericalSpawnMinimumWidth,
            m.numericalSpawnGeometryError,m.baseColorTexture,m.normalTexture,m.ormTexture,m.emissiveTexture,
            m.textureGroup,m.deferTextureAllocation,m.flags);};
        if(fields(a.materials[i])!=fields(b.materials[i]))return false;
    }
    for(std::size_t i=0;i<a.nodeTransforms.size();++i)
        if(a.nodeTransforms[i].name!=b.nodeTransforms[i].name || a.nodeTransforms[i].world!=b.nodeTransforms[i].world)return false;
    for(std::size_t i=0;i<a.sockets.size();++i)
        if(a.sockets[i].name!=b.sockets[i].name || a.sockets[i].nodeTransformIndex!=b.sockets[i].nodeTransformIndex ||
           a.sockets[i].world!=b.sockets[i].world)return false;
    return true;
}

bool SameAdmittedActor(const horde::scene::assets::StaticMeshAsset& a,
                       const horde::scene::assets::StaticMeshAsset& b) {
    return SameActorContract(a,b) && SameBytes(a.vertices,b.vertices) &&
        a.bounds.minimum==b.bounds.minimum && a.bounds.maximum==b.bounds.maximum;
}

bool ValidActorFrames(const horde::scene::assets::StaticMeshAsset& actor) {
    std::array<float,3> minimum{},maximum{};
    minimum.fill(std::numeric_limits<float>::infinity());maximum.fill(-std::numeric_limits<float>::infinity());
    for(const auto& v:actor.vertices) {
        for(std::size_t axis=0;axis<4;++axis)
            if(!std::isfinite(v.position[axis]) || !std::isfinite(v.normal[axis]) ||
               !std::isfinite(v.tangent[axis]) || !std::isfinite(v.uv0[axis]))return false;
        float normalLength=0,tangentLength=0,dot=0;
        for(std::size_t axis=0;axis<3;++axis) {
            minimum[axis]=std::min(minimum[axis],v.position[axis]);maximum[axis]=std::max(maximum[axis],v.position[axis]);
            normalLength+=v.normal[axis]*v.normal[axis];tangentLength+=v.tangent[axis]*v.tangent[axis];
            dot+=v.normal[axis]*v.tangent[axis];
        }
        if(std::abs(normalLength-1)>1e-4f || std::abs(tangentLength-1)>1e-4f ||
           std::abs(dot)>1e-4f || std::abs(v.tangent[3])!=1)return false;
    }
    return !actor.vertices.empty() && minimum==actor.bounds.minimum && maximum==actor.bounds.maximum &&
        std::abs(minimum[1])<1e-5f && maximum[1]>=1.4f && maximum[1]<=2.3f;
}

bool CheckCompanionRig(horde::scene::assets::SkinnedPbrActor& actor,
                       const std::filesystem::path& path,const horde::scene::SkinnedClipSet& clips) {
    using namespace horde::scene;
    namespace dialogue=horde::gameplay::dialogue;
    const auto check=[](bool ok,const char* message){if(!ok)std::cerr<<"FAIL: Kit acting rig: "<<message<<'\n';return ok;};
    SkinnedMeshAsset skin;std::string diagnostic;
    if(!check(skin.LoadClips(path.string(),clips,diagnostic),"native indexed Kit rig imports for additive regression"))return false;
    constexpr std::array<std::string_view,6> names{"Head","headfront","Spine","Hips","LeftFoot","RightFoot"};
    std::array<SkinnedNodeTransform,names.size()> nodes{};
    if(!check(skin.NodeTransforms(SkinnedClip::Idle,0,names,nodes,diagnostic),"native idle-zero semantic nodes resolve"))return false;
    std::array<float,3> front{};float frontLength=0;
    for(std::size_t axis=0;axis<3;++axis){front[axis]=nodes[1][12+axis]-nodes[0][12+axis];frontLength+=front[axis]*front[axis];}
    frontLength=std::sqrt(frontLength);
    if(!check(std::isfinite(frontLength) && frontLength>1e-5f,"Head to headfront is a finite nondegenerate native direction"))return false;
    for(auto& value:front)value/=frontLength;
    if(!check(front[2]>.999f,"actual native Kit idle faces imported positive Z"))return false;
    constexpr float pi=3.14159265359f;
    for(float logical:{0.f,pi*.5f,-pi*.5f,pi}) {
        const float model=CompanionModelYaw(logical),c=std::cos(model),s=std::sin(model);
        const std::array<float,3> worldFront{c*front[0]+s*front[2],front[1],-s*front[0]+c*front[2]};
        const float agreement=worldFront[0]*std::sin(logical)-worldFront[2]*std::cos(logical);
        // Columns of the production yaw's proper Y rotation; a reflection or
        // scale cannot repair the historical mirrored X heading.
        const float determinant=c*c+s*s;
        if(!check(agreement>.999f && std::abs(determinant-1)<1e-5f,
            "four cardinal production model yaws preserve handedness and face logical forward"))return false;
    }

    constexpr float phase=0;
    if(!check(actor.Pose(SkinnedClip::Idle,phase,diagnostic),"plain idle phase is admitted"))return false;
    const auto plain=actor.Asset();
    std::vector<TexturedSkinnedRtVertex> rawPlain,rawNeutral;
    std::vector<SkinnedPbrTangent> tangentPlain,tangentNeutral;
    const auto neutral=CompanionUpperBodyRotations({});
    if(!check(skin.SkinUniquePbr(SkinnedClip::Idle,phase,rawPlain,tangentPlain,diagnostic) &&
        skin.SkinUniquePbr(SkinnedClip::Idle,phase,rawNeutral,tangentNeutral,diagnostic,neutral) &&
        SameBytes(rawPlain,rawNeutral) && SameBytes(tangentPlain,tangentNeutral) &&
        actor.Pose(SkinnedClip::Idle,phase,diagnostic,neutral) && SameAdmittedActor(plain,actor.Asset()),
        "neutral production recipe preserves exact native PBR vertices tangents and actor asset"))return false;

    {
        constexpr std::array<std::string_view,3> upperNames{"Head","neck","headfront"};
        std::array<SkinnedNodeTransform,upperNames.size()> rest{};
        if(!check(skin.HasNode("neck") && skin.HasNode("headfront") &&
                  skin.NodeTransforms(SkinnedClip::Idle,phase,upperNames,rest,diagnostic),
                  "the admitted Kit rig exposes neck and headfront for attention-axis proof"))return false;
        std::array<float,3> neckUp{rest[1][4],rest[1][5],rest[1][6]};
        std::array<float,3> headUp{rest[0][4],rest[0][5],rest[0][6]};
        const float neckUpLength=std::hypot(neckUp[0],neckUp[1],neckUp[2]);
        const float headUpLength=std::hypot(headUp[0],headUp[1],headUp[2]);
        if(neckUpLength>1e-6f)for(float& value:neckUp)value/=neckUpLength;
        if(headUpLength>1e-6f)for(float& value:headUp)value/=headUpLength;
        const std::array<float,3> restFront{rest[2][12]-rest[0][12],
            rest[2][13]-rest[0][13],rest[2][14]-rest[0][14]};
        const float restFrontLength=std::hypot(restFront[0],restFront[1],restFront[2]);
        if(!check(neckUpLength>1e-6f && neckUp[1]>.95f &&
                  headUpLength>1e-6f && headUp[1]>.70f && headUp[1]<.82f &&
                  restFrontLength>1e-5f && restFront[2]/restFrontLength>.99f &&
                  std::all_of(rest[1].begin(),rest[1].end(),[](float value){return std::isfinite(value);}),
                  "actual Kit head roll, upright neck axis and masked-face +Z rest direction are admitted"))return false;
        const auto frontFor=[&](float yaw,float pitch,std::array<float,3>& direction) {
            dialogue::CompanionActingPose acting;
            acting.headAttention={yaw,pitch};
            const auto rotations=CompanionUpperBodyAndNeckRotations(acting);
            std::array<SkinnedNodeTransform,upperNames.size()> posed{};
            if(!skin.NodeTransforms(SkinnedClip::Idle,phase,upperNames,posed,diagnostic,rotations))return false;
            direction={posed[2][12]-posed[0][12],posed[2][13]-posed[0][13],posed[2][14]-posed[0][14]};
            const float length=std::hypot(direction[0],direction[1],direction[2]);
            if(length<1e-5f)return false;
            for(float& value:direction)value/=length;
            return true;
        };
        std::array<float,3> direction{};
        if(!check(frontFor(.30f,0.f,direction) && direction[0]>.05f,
                  "actual Kit neck yaw turns its masked face toward the actor's left"))return false;
        if(!check(frontFor(-.30f,0.f,direction) && direction[0]<-.05f,
                  "actual Kit neck yaw turns its masked face toward the actor's right"))return false;
        if(!check(frontFor(0.f,-.15f,direction) && direction[1]>.02f,
                  "actual Kit neck pitch aims its masked face upward"))return false;
        if(!check(frontFor(0.f,.15f,direction) && direction[1]<-.02f,
                  "actual Kit neck pitch aims its masked face downward"))return false;
    }

    // Select peaks from the real transient controller rather than inventing a
    // golden deformation. Both recipes are applied to the same authored idle.
    std::array<dialogue::CompanionActingPose,2> peaks{};
    for(std::size_t recipe=0;recipe<peaks.size();++recipe) {
        dialogue::CompanionActing acting;dialogue::Snapshot speech{};speech.duration=2;
        speech.line=recipe==0?dialogue::Line::ReunionQuestion:dialogue::Line::None;
        speech.proofAccepted=recipe==1;float maximum=0;
        for(unsigned tick=1;tick<=120;++tick) {
            speech.elapsed=static_cast<float>(tick)/60;
            acting.Step(1.f/60,speech,true,true,true,false,recipe==1 && tick==1);
            const auto pose=acting.State();const float magnitude=std::abs(pose.headPitch)+std::abs(pose.headYaw)+std::abs(pose.chestPitch);
            if(magnitude>maximum){maximum=magnitude;peaks[recipe]=pose;}
        }
        if(!check(maximum>1e-5f,"production speaking and recognition each produce a nonneutral peak"))return false;
    }
    for(std::size_t recipe=0;recipe<peaks.size();++recipe) {
        const auto rotations=CompanionUpperBodyRotations(peaks[recipe]);
        if(!check(actor.Pose(SkinnedClip::Idle,phase,diagnostic,rotations),"production peak recipe skins on the real Kit rig"))return false;
        const auto& posed=actor.Asset();
        if(!check(SameActorContract(plain,posed) && ValidActorFrames(posed) && skin.ValidateStaticVertexLayout(posed,diagnostic),
            "acting preserves topology UV material bindings node palette ground bounds and normalized PBR frames"))return false;
        float maximumDisplacement=0;std::size_t upperChanged=0,headChanged=0,chestChanged=0,lowVertices=0,leftBoot=0,rightBoot=0;
        for(std::size_t i=0;i<posed.vertices.size();++i) {
            const auto& before=plain.vertices[i];const auto& after=posed.vertices[i];float distance=0;
            for(std::size_t axis=0;axis<3;++axis){const float d=after.position[axis]-before.position[axis];distance+=d*d;}
            distance=std::sqrt(distance);maximumDisplacement=std::max(maximumDisplacement,distance);
            if(before.position[1]>plain.bounds.maximum[1]*.65f && distance>1e-5f)++upperChanged;
            if(before.position[1]>plain.bounds.maximum[1]*.85f && distance>1e-5f)++headChanged;
            if(before.position[1]>plain.bounds.maximum[1]*.65f && before.position[1]<plain.bounds.maximum[1]*.8f &&
               distance>1e-5f)++chestChanged;
            // A conservative boot/low-shin band, far below the hip and chest
            // weighting boundary; count both sides so an empty subset cannot pass.
            if(before.position[1]<.25f) {
                ++lowVertices;if(before.position[0]<-.05f)++leftBoot;if(before.position[0]>.05f)++rightBoot;
                if(!check(std::memcmp(&before,&after,sizeof(before))==0,
                    "upper-body acting leaves every low boot/shin vertex normal tangent and UV exactly planted"))return false;
            }
        }
        if(!check(upperChanged>0 && headChanged>0 && chestChanged>0 && lowVertices>0 && leftBoot>0 && rightBoot>0 &&
            maximumDisplacement>1e-5f && maximumDisplacement<.25f,
            "acting moves the upper silhouette within a modest quarter-metre envelope while both boots remain fixed"))return false;
        std::cout<<"Kit native acting recipe="<<(recipe==0?"speaking-peak":"recognition-peak")
            <<" upper_changed="<<upperChanged<<" planted_low_vertices="<<lowVertices
            <<" maximum_displacement_m="<<maximumDisplacement<<'\n';
    }

    const auto admitted=actor.Asset();
    std::array<std::array<SkinnedNodeRotation,2>,3> invalid{};
    for(auto& rotations:invalid)rotations=CompanionUpperBodyRotations(peaks[1]);
    invalid[0][1].nodeName="MissingKitUpperChest";
    invalid[1][1].rotation[0]=std::numeric_limits<float>::quiet_NaN();
    invalid[2][1].rotation[1]=std::numeric_limits<float>::infinity();
    for(const auto& rotations:invalid) {
        rawNeutral=rawPlain;tangentNeutral=tangentPlain;
        if(!check(!skin.SkinUniquePbr(SkinnedClip::Idle,phase,rawNeutral,tangentNeutral,diagnostic,rotations) &&
            rawNeutral.empty() && tangentNeutral.empty() && !diagnostic.empty(),
            "invalid additive node or nonfinite quaternion rejects without partial indexed PBR output"))return false;
        if(!check(!actor.Pose(SkinnedClip::Idle,phase,diagnostic,rotations) && !diagnostic.empty() && SameAdmittedActor(admitted,actor.Asset()),
            "invalid additive pose leaves the last admitted complete actor asset unchanged"))return false;
    }
    std::array<SkinnedNodeTransform,names.size()> afterNodes{};
    return check(skin.NodeTransforms(SkinnedClip::Idle,phase,names,afterNodes,diagnostic) && nodes==afterNodes &&
        actor.Pose(SkinnedClip::Idle,phase,diagnostic) && SameAdmittedActor(plain,actor.Asset()),
        "acting and rejected requests never mutate the imported node palette and neutral posing remains exact");
}

bool CheckResidentAttentionRigs(const std::filesystem::path& privateRoot) {
    using namespace horde::scene;
    constexpr std::array<std::string_view,5> roles{
        "tavern-keeper","record-keeper","artificer","salvager","relic-dealer"};
    constexpr std::array<std::string_view,3> nodeNames{"Head","neck","headfront"};
    SkinnedClipSet clips{};
    clips.clips[0]={"Warden|idle",true,true};
    for(std::size_t i=1;i<clips.clips.size();++i)clips.clips[i]={"",false,false};
    for(const auto role:roles) {
        const auto path=privateRoot/std::string(role)/"resident.glb";
        SkinnedMeshAsset skin;
        std::string diagnostic;
        if(!skin.LoadClips(path.string(),clips,diagnostic)) {
            std::cerr<<"Resident head/neck rig load failed for "<<role<<": "<<diagnostic<<'\n';
            return false;
        }
        std::array<SkinnedNodeTransform,nodeNames.size()> rest{};
        if(!skin.NodeTransforms(SkinnedClip::Idle,0.f,nodeNames,rest,diagnostic)) {
            std::cerr<<"Resident attention witness nodes failed for "<<role<<": "<<diagnostic<<'\n';
            return false;
        }
        const auto normalizedAxis=[](const SkinnedNodeTransform& transform,std::size_t first) {
            std::array<float,3> axis{transform[first],transform[first+1],transform[first+2]};
            const float length=std::hypot(axis[0],axis[1],axis[2]);
            if(length>1e-7f)for(float& value:axis)value/=length;
            return axis;
        };
        const auto headUp=normalizedAxis(rest[0],4);
        const auto neckUp=normalizedAxis(rest[1],4);
        const std::array<float,3> restFront{
            rest[2][12]-rest[0][12],rest[2][13]-rest[0][13],rest[2][14]-rest[0][14]};
        const float restFrontLength=std::hypot(restFront[0],restFront[1],restFront[2]);
        if(!(headUp[1]>.90f && neckUp[1]>.90f && restFrontLength>.015f &&
             restFront[2]/restFrontLength>.85f)) {
            std::cerr<<"Resident rest axes disagree with the +Z-facing attention frame for "<<role
                     <<" headY="<<headUp[1]<<" neckY="<<neckUp[1]<<" frontZ="
                     <<(restFrontLength>0?restFront[2]/restFrontLength:0.f)<<'\n';
            return false;
        }
        const auto faceDirection=[&](float yaw,float pitch,std::array<float,3>& direction) {
            const horde::gameplay::dialogue::HeadNeckAttentionPose attention{yaw,pitch};
            const auto rotations=ResidentHeadNeckRotations(attention,true,true);
            std::array<SkinnedNodeTransform,nodeNames.size()> posed{};
            if(!skin.NodeTransforms(SkinnedClip::Idle,0.f,nodeNames,posed,diagnostic,
                    std::span(rotations.rotations).first(rotations.count)))return false;
            direction={posed[2][12]-posed[0][12],posed[2][13]-posed[0][13],
                       posed[2][14]-posed[0][14]};
            const float length=std::hypot(direction[0],direction[1],direction[2]);
            if(length<1e-7f)return false;
            for(float& value:direction)value/=length;
            return true;
        };
        std::array<float,3> direction{};
        if(!faceDirection(.27f,0.f,direction)||direction[0]<=.025f) {
            std::cerr<<"Resident attention turns away on its positive-yaw side: "<<role<<'\n';return false;
        }
        if(!faceDirection(-.27f,0.f,direction)||direction[0]>=-.025f) {
            std::cerr<<"Resident attention turns away on its negative-yaw side: "<<role<<'\n';return false;
        }
        if(!faceDirection(0.f,-.12f,direction)||direction[1]<=.01f) {
            std::cerr<<"Resident attention pitch misses an elevated listener: "<<role<<'\n';return false;
        }
        if(!faceDirection(0.f,.12f,direction)||direction[1]>=-.01f) {
            std::cerr<<"Resident attention pitch misses a lower listener: "<<role<<'\n';return false;
        }
        std::cout<<"Resident attention rig="<<role<<" headUp="<<headUp[1]
                 <<" neckUp="<<neckUp[1]<<" restForwardZ="<<restFront[2]/restFrontLength
                 <<" left/right/up/down=PASS\n";
    }
    return true;
}

bool CheckCompanionBlend(horde::scene::assets::SkinnedPbrActor& actor,
                         const std::filesystem::path& path,const horde::scene::SkinnedClipSet& clips) {
    using namespace horde::scene;
    namespace dialogue=horde::gameplay::dialogue;
    const auto check=[](bool ok,const char* message){if(!ok)std::cerr<<"FAIL: Kit clip blend: "<<message<<'\n';return ok;};
    SkinnedMeshAsset skin;std::string diagnostic;
    if(!check(skin.LoadClips(path.string(),clips,diagnostic),"actual Kit rig imports"))return false;
    constexpr float idleTime=.37f,walkTime=.23f;
    const std::array<dialogue::CompanionActingPose,2> recipes{{{}, {.08f,.02f,.02f,false}}};
    for(const auto& recipe:recipes) {
        const auto acting=CompanionUpperBodyRotations(recipe);
        std::vector<TexturedSkinnedRtVertex> base,target,blended;
        std::vector<SkinnedPbrTangent> baseTangents,targetTangents,blendTangents;
        if(!check(skin.SkinUniquePbr(SkinnedClip::Idle,idleTime,base,baseTangents,diagnostic,acting) &&
            skin.SkinUniquePbr(SkinnedClip::Walking,walkTime,target,targetTangents,diagnostic,acting) &&
            actor.Pose(SkinnedClip::Idle,idleTime,diagnostic,acting),"both authored endpoint poses admit acting"))return false;
        const auto baseActor=actor.Asset();
        if(!check(actor.Pose(SkinnedClip::Walking,walkTime,diagnostic,acting),"walk endpoint actor admits acting"))return false;
        const auto targetActor=actor.Asset();
        for(float weight:{0.f,1.f}) {
            const SkinnedClipBlend blend{SkinnedClip::Walking,walkTime,weight};
            if(!check(skin.SkinUniquePbr(SkinnedClip::Idle,idleTime,blended,blendTangents,diagnostic,acting,&blend) &&
                SameBytes(blended,weight==0?base:target) && SameBytes(blendTangents,weight==0?baseTangents:targetTangents) &&
                actor.Pose(SkinnedClip::Idle,idleTime,diagnostic,acting,&blend) &&
                SameAdmittedActor(actor.Asset(),weight==0?baseActor:targetActor),
                "blend weights zero and one preserve exact authored vertices tangents and grounded actor including acting"))return false;
        }
        for(float weight:{.25f,.5f,.75f}) {
            const SkinnedClipBlend blend{SkinnedClip::Walking,walkTime,weight};
            if(!check(actor.Pose(SkinnedClip::Idle,idleTime,diagnostic,acting,&blend) &&
                SameActorContract(baseActor,actor.Asset()) && ValidActorFrames(actor.Asset()) &&
                skin.ValidateStaticVertexLayout(actor.Asset(),diagnostic) &&
                !SameBytes(actor.Asset().vertices,baseActor.vertices) && !SameBytes(actor.Asset().vertices,targetActor.vertices),
                "intermediate joint blend changes the pose while retaining normalized PBR frames UV topology material and grounded bounds"))return false;
        }
    }
    const auto admitted=actor.Asset();
    std::array<SkinnedClipBlend,8> invalid{};
    invalid.fill({SkinnedClip::Walking,walkTime,.5f});
    invalid[0].weight=-.01f;invalid[1].weight=1.01f;
    invalid[2].weight=std::numeric_limits<float>::quiet_NaN();invalid[3].weight=std::numeric_limits<float>::infinity();
    invalid[4].clip=SkinnedClip::Attack;invalid[5].clip=static_cast<SkinnedClip>(255);
    invalid[6].timeSeconds=std::numeric_limits<float>::quiet_NaN();invalid[7].timeSeconds=std::numeric_limits<float>::infinity();
    for(const auto& blend:invalid) {
        std::vector<TexturedSkinnedRtVertex> vertices(1);std::vector<SkinnedPbrTangent> tangents(1);
        if(!check(!skin.SkinUniquePbr(SkinnedClip::Idle,idleTime,vertices,tangents,diagnostic,{},&blend) &&
            vertices.empty() && tangents.empty() && !diagnostic.empty() &&
            !actor.Pose(SkinnedClip::Idle,idleTime,diagnostic,{},&blend) && !diagnostic.empty() &&
            SameAdmittedActor(admitted,actor.Asset()),
            "invalid blend weight clip or time rejects without partial output or changing last admitted actor"))return false;
    }

    // Native named-node confirmation of the independently measured boot stance
    // windows. Bone midpoint and boot centroid are different contact proxies;
    // retain native speeds, rather than freezing a golden deformation value.
    const float duration=skin.ClipDuration(SkinnedClip::Walking);
    if(!check(std::isfinite(duration) && duration>0,"native walk duration is finite"))return false;
    std::array<double,2> stanceSpeeds{};
    for(unsigned side=0;side<2;++side) {
        const std::array<std::string_view,2> names=side==0?
            std::array<std::string_view,2>{"LeftFoot","LeftToeBase"}:std::array<std::string_view,2>{"RightFoot","RightToeBase"};
        const float begin=side==0?.28f:.66f,end=side==0?.62f:1.02f;
        std::array<double,25> times{},z{};double meanT=0,meanZ=0;
        for(std::size_t i=0;i<times.size();++i) {
            const float t=begin+(end-begin)*static_cast<float>(i)/(times.size()-1);
            std::array<SkinnedNodeTransform,2> nodes{};
            if(!check(skin.NodeTransforms(SkinnedClip::Walking,t,names,nodes,diagnostic),"native foot and toe stance samples resolve including cycle wrap"))return false;
            times[i]=t;z[i]=(double(nodes[0][14])+nodes[1][14])*.5;meanT+=times[i];meanZ+=z[i];
        }
        meanT/=times.size();meanZ/=times.size();double covariance=0,variance=0;
        for(std::size_t i=0;i<times.size();++i){covariance+=(times[i]-meanT)*(z[i]-meanZ);variance+=(times[i]-meanT)*(times[i]-meanT);}
        stanceSpeeds[side]=-covariance/variance;
        if(!check(std::isfinite(stanceSpeeds[side]) && stanceSpeeds[side]>0,
            "native low-foot stance travels rearward in imported forward space"))return false;
    }
    const double meanSpeed=(stanceSpeeds[0]+stanceSpeeds[1])*.5;
    const double expected=dialogue::CompanionLocomotion::kWalkCycleDistanceMetres/duration;
    if(!check(std::abs(meanSpeed-expected)<expected*.15,
        "independent native foot-node fit supports the measured distance-per-cycle within contact-proxy uncertainty"))return false;
    std::cout<<"Kit native stance duration="<<duration<<" left_mps="<<stanceSpeeds[0]<<" right_mps="<<stanceSpeeds[1]
        <<" inferred_cycle_m="<<meanSpeed*duration<<" pinned_visual_cycle_m="<<dialogue::CompanionLocomotion::kWalkCycleDistanceMetres<<'\n';

    // Generate start/stop snapshots through the actual route owner. This small
    // blockout support fixture is not a native chapter/terrain acceptance run.
    struct Frame {dialogue::CompanionSnapshot pose;float legacySeconds=0;unsigned stage=0;};
    dialogue::CompanionRouteFixture route;std::vector<Frame> frames;
    float legacySeconds=0;bool legacyWalking=false;
    constexpr float dt=1.f/60;
    const auto advance=[&](bool lagging,unsigned stage,bool retain){
        const auto before=route.State();
        route.Step(dt,before.x+(lagging?7.f:0),before.z,true,true,false);
        const auto state=route.State();
        legacySeconds=legacyWalking==state.walking?legacySeconds+dt:0;legacyWalking=state.walking;
        if(retain)frames.push_back({state,legacySeconds,stage});
        return state.grounded && state.walking!=lagging &&
            (lagging || std::abs(std::hypot(state.x-before.x,state.z-before.z)-1.8f*dt)<1e-4f);
    };
    for(unsigned i=0;i<20;++i)if(!check(advance(false,0,i==19),"legacy route compatibility primes unchanged accepted walking distance"))return false;
    for(unsigned i=0;i<12;++i)if(!check(advance(true,1,true),"legacy player-lagging stop retains grounded route root"))return false;
    for(unsigned i=0;i<12;++i)if(!check(advance(false,2,true),"legacy route compatibility resumes unchanged accepted walking distance"))return false;
    if(!check(frames[12].pose.locomotion.walkWeight==0 && frames.back().pose.locomotion.walkWeight==1,
        "legacy stop/start snapshots retain both exact blend endpoints"))return false;
    if(!check(actor.Pose(SkinnedClip::Idle,0,diagnostic),"boot subset reference admits"))return false;
    const auto contract=actor.Asset();std::vector<std::size_t> boots;
    for(std::size_t i=0;i<contract.vertices.size();++i)if(contract.vertices[i].position[1]<.25f)boots.push_back(i);
    if(!check(!boots.empty(),"nonempty low-boot subset is compared through route transitions"))return false;
    using Point=std::array<float,3>;
    const auto worldBoots=[&](const dialogue::CompanionSnapshot& pose){
        std::vector<Point> output;output.reserve(boots.size());
        const float yaw=CompanionModelYaw(pose.yaw),c=std::cos(yaw),s=std::sin(yaw);
        for(const auto index:boots){const auto& p=actor.Asset().vertices[index].position;
            output.push_back({c*p[0]+s*p[2]+pose.x,p[1]+pose.y,-s*p[0]+c*p[2]+pose.z});}
        return output;
    };
    const auto jump=[](const std::vector<Point>& previous,const std::vector<Point>& current){
        float maximum=0;
        for(std::size_t i=0;i<current.size();++i){float square=0;for(std::size_t axis=0;axis<3;++axis){const float d=current[i][axis]-previous[i][axis];square+=d*d;}maximum=std::max(maximum,std::sqrt(square));}
        return maximum;
    };
    std::array<float,3> oldPeak{},newPeak{};std::vector<Point> oldPrevious,newPrevious;
    for(const auto& frame:frames) {
        const auto& pose=frame.pose;
        const SkinnedClipBlend blend{SkinnedClip::Walking,pose.locomotion.walkPhase*duration,pose.locomotion.walkWeight};
        if(!check(actor.Pose(SkinnedClip::Idle,pose.animationSeconds,diagnostic,{},&blend) &&
            SameActorContract(contract,actor.Asset()) && ValidActorFrames(actor.Asset()),"production snapshot admits one grounded blended PBR pose"))return false;
        const auto newCurrent=worldBoots(pose);
        if(!check(actor.Pose(pose.walking?SkinnedClip::Walking:SkinnedClip::Idle,frame.legacySeconds,diagnostic),
            "pre-change hard-reset comparison pose admits on the same rig"))return false;
        const auto oldCurrent=worldBoots(pose);
        if(!newPrevious.empty()) {
            newPeak[frame.stage]=std::max(newPeak[frame.stage],jump(newPrevious,newCurrent));
            oldPeak[frame.stage]=std::max(oldPeak[frame.stage],jump(oldPrevious,oldCurrent));
        }
        newPrevious=newCurrent;oldPrevious=oldCurrent;
    }
    for(unsigned stage:{1u,2u}) {
        std::cout<<"Kit native route transition="<<(stage==1?"stop":"start")<<" frames=12 hard_reset_peak_boot_m="
            <<oldPeak[stage]<<" joint_blend_peak_boot_m="<<newPeak[stage]<<'\n';
        if(!check(newPeak[stage]+1e-4f<oldPeak[stage],
            "same-root native start and stop each reduce worst per-frame boot displacement versus hard reset"))return false;
    }
    return true;
}
}

// Explicit experiment only. The ordinary intake gate below still requires the
// admitted production asset/counts. A source-row map proves surviving vertices
// retain their actual rig, PBR frames and actor grounding through all clips.
int CompareCandidate(const std::filesystem::path& path,const std::filesystem::path& mapPath) {
    using namespace horde::scene;
    const std::filesystem::path originalDirectory=HORDE_KIT_RUNTIME_DIRECTORY;
    const auto originalPath=originalDirectory/"kit-warden-lod0.runtime.glb";
    std::ifstream mapFile(mapPath,std::ios::binary|std::ios::ate);
    if(!mapFile || mapFile.tellg()<=0 || mapFile.tellg()>26945*4)return 2;
    const auto bytes=static_cast<std::size_t>(mapFile.tellg());
    if(bytes%4!=0)return 2;
    std::vector<unsigned char> mapBytes(bytes);mapFile.seekg(0);
    if(!mapFile.read(reinterpret_cast<char*>(mapBytes.data()),bytes))return 2;
    std::vector<std::uint32_t> rows(bytes/4);
    for(std::size_t i=0;i<rows.size();++i) {
        for(unsigned b=0;b<4;++b)rows[i]|=std::uint32_t(mapBytes[i*4+b])<<(b*8);
        if(rows[i]>=26945)return 2;
    }
    constexpr std::array<const char*,7> names{{"Warden|idle","Warden|walk","Warden|run",
        "Warden|jump","Warden|fall","Warden|slide","Warden|mantle"}};
    std::string diagnostic;std::size_t poses=0,comparedVertices=0;
    for(const auto name:names) {
        SkinnedClipSet clips{};clips.clips[0]={name,false,true};
        for(std::size_t i=1;i<clips.clips.size();++i)clips.clips[i]={"",false,false};
        SkinnedMeshAsset source,candidate;
        assets::SkinnedPbrActor sourceActor,candidateActor;
        const auto filename=path.filename().string();
        if(!source.LoadClips(originalPath.string(),clips,diagnostic) ||
           !candidate.LoadClips(path.string(),clips,diagnostic) ||
           !sourceActor.Load(originalDirectory,"kit-warden-lod0.runtime.glb",clips,diagnostic) ||
           !candidateActor.Load(path.parent_path(),filename.c_str(),clips,diagnostic) ||
           candidateActor.Asset().vertices.size()!=rows.size() ||
           !candidate.ValidateStaticVertexLayout(candidateActor.Asset(),diagnostic) ||
           source.ClipDuration(SkinnedClip::Idle)!=candidate.ClipDuration(SkinnedClip::Idle)) {
            std::cerr<<"Candidate import/rig/layout failure: "<<name<<": "<<diagnostic<<'\n';return 1;
        }
        for(float phase:{0.f,.25f,.5f,.75f,1.f})for(bool acting:{false,true}) {
            horde::gameplay::dialogue::CompanionActingPose pose{};
            pose.headYaw=.18f;pose.headPitch=-.10f;pose.chestPitch=.04f;
            const auto rotations=CompanionUpperBodyRotations(pose);
            const auto additive=acting?std::span<const SkinnedNodeRotation>(rotations):std::span<const SkinnedNodeRotation>{};
            const float time=phase*source.ClipDuration(SkinnedClip::Idle);
            std::vector<TexturedSkinnedRtVertex> a,b;
            std::vector<SkinnedPbrTangent> at,bt;
            if(!source.SkinUniquePbr(SkinnedClip::Idle,time,a,at,diagnostic,additive) ||
               !candidate.SkinUniquePbr(SkinnedClip::Idle,time,b,bt,diagnostic,additive) ||
               b.size()!=rows.size() || bt.size()!=rows.size() ||
               !sourceActor.Pose(SkinnedClip::Idle,time,diagnostic,additive) ||
               !candidateActor.Pose(SkinnedClip::Idle,time,diagnostic,additive) ||
               !ValidActorFrames(candidateActor.Asset()) ||
               sourceActor.Asset().bounds.minimum[1]!=candidateActor.Asset().bounds.minimum[1] ||
               sourceActor.Asset().bounds.maximum[1]!=candidateActor.Asset().bounds.maximum[1]) {
                std::cerr<<"Candidate pose/frame/ground failure: "<<name<<" phase="<<phase<<" acting="<<acting<<": "<<diagnostic<<'\n';return 1;
            }
            for(std::size_t i=0;i<rows.size();++i)if(
                std::memcmp(&a[rows[i]],&b[i],sizeof(b[i])) ||
                std::memcmp(&at[rows[i]],&bt[i],sizeof(bt[i])) ||
                std::memcmp(&sourceActor.Asset().vertices[rows[i]],&candidateActor.Asset().vertices[i],sizeof(assets::StaticRtVertex))) {
                std::cerr<<"Candidate surviving-row mismatch: "<<name<<" phase="<<phase<<" acting="<<acting<<" row="<<i<<" source="<<rows[i]<<'\n';return 1;
            }
            ++poses;comparedVertices+=rows.size();
        }
    }
    // Live idle/walk blends and additive conversation motion use the same
    // surviving rows; exact clip-only checks do not establish blend parity.
    SkinnedClipSet blendClips{};
    blendClips.clips[0]={"Warden|idle",true,true};blendClips.clips[1]={"Warden|walk",true,true};
    for(std::size_t i=2;i<blendClips.clips.size();++i)blendClips.clips[i]={"",false,false};
    assets::SkinnedPbrActor sourceActor,candidateActor;
    SkinnedMeshAsset sourceBlend,candidateBlend;
    const auto filename=path.filename().string();
    if(!sourceActor.Load(originalDirectory,"kit-warden-lod0.runtime.glb",blendClips,diagnostic) ||
       !candidateActor.Load(path.parent_path(),filename.c_str(),blendClips,diagnostic) ||
       !sourceBlend.LoadClips(originalPath.string(),blendClips,diagnostic) ||
       !candidateBlend.LoadClips(path.string(),blendClips,diagnostic))return 1;
    for(float phase:{0.f,.25f,.5f,.75f,1.f})for(float weight:{0.f,.5f,1.f}) {
        const SkinnedClipBlend blend{SkinnedClip::Walking,phase*candidateActor.Duration(SkinnedClip::Walking),weight};
        horde::gameplay::dialogue::CompanionActingPose acting{};
        acting.headYaw=.18f;acting.headPitch=-.10f;acting.chestPitch=.04f;
        const auto rotations=CompanionUpperBodyRotations(acting);
        const float time=phase*sourceActor.Duration(SkinnedClip::Idle);
        std::vector<TexturedSkinnedRtVertex> a,b;
        std::vector<SkinnedPbrTangent> at,bt;
        if(!sourceBlend.SkinUniquePbr(SkinnedClip::Idle,time,a,at,diagnostic,rotations,&blend) ||
           !candidateBlend.SkinUniquePbr(SkinnedClip::Idle,time,b,bt,diagnostic,rotations,&blend) ||
           b.size()!=rows.size() || bt.size()!=rows.size() ||
           !sourceActor.Pose(SkinnedClip::Idle,time,diagnostic,rotations,&blend) ||
           !candidateActor.Pose(SkinnedClip::Idle,time,diagnostic,rotations,&blend) ||
           !ValidActorFrames(candidateActor.Asset()))return 1;
        for(std::size_t i=0;i<rows.size();++i)if(
            std::memcmp(&a[rows[i]],&b[i],sizeof(b[i])) || std::memcmp(&at[rows[i]],&bt[i],sizeof(bt[i])) ||
            std::memcmp(&sourceActor.Asset().vertices[rows[i]],&candidateActor.Asset().vertices[i],sizeof(assets::StaticRtVertex))) {
            std::cerr<<"Candidate blend/ground mismatch: phase="<<phase<<" weight="<<weight<<" row="<<i<<'\n';return 1;
        }
        ++poses;comparedVertices+=rows.size();
    }
    std::cout<<"Kit candidate clips=7 poses="<<poses<<" candidate_vertices="<<rows.size()
        <<" compared_vertex_poses="<<comparedVertices<<" exact_raw_and_grounded_pbr=PASS runtime_admission=NO\n";
    return 0;
}

// Validate the exact named roster shared with normal Kit loading. The optional
// CLI still accepts a source candidate; ordinary intake also checks the selected
// production derivative while retaining all original source/runtime gates.
int ValidateNamedTurnBindings(const std::filesystem::path& path,bool normalRuntime=false) {
    using namespace horde::scene;
    std::size_t checks=0,failures=0;
    std::string diagnostic;
    const auto check=[&](bool ok,const char* message) {
        ++checks;if(!ok) {++failures;std::cerr<<"FAIL: named turn bindings: "<<message<<": "<<diagnostic<<'\n';}
        return ok;
    };
    const auto finish=[&] {
        std::cout<<"Kit named turn bindings checks="<<checks<<" failures="<<failures
            <<(normalRuntime?" normal_runtime_contract=CHECKED":" runtime_admission=NO")<<'\n';
        return failures?1:0;
    };
    const auto bindings=CompanionTurnClipBindings();
    SkinnedClipSet legacy{};
    std::copy_n(bindings.begin(),legacy.clips.size(),legacy.clips.begin());
    const std::filesystem::path originalDirectory=HORDE_KIT_RUNTIME_DIRECTORY;
    const auto originalPath=originalDirectory/"kit-warden-lod0.runtime.glb";
    const auto filename=path.filename().string();
    SkinnedMeshAsset original,fourSlot,named;
    assets::SkinnedPbrActor originalActor,namedActor;
    if(!check(bindings.size()==6 && bindings[0].name=="Warden|idle" && bindings[0].loops && bindings[0].required &&
              bindings[1].name=="Warden|walk" && bindings[1].loops && bindings[1].required &&
              bindings[2].name.empty() && !bindings[2].loops && !bindings[2].required &&
              bindings[3].name.empty() && !bindings[3].loops && !bindings[3].required &&
              bindings[4].name=="KitProof|turn_left" && !bindings[4].loops && bindings[4].required &&
              bindings[5].name=="KitProof|turn_right" && !bindings[5].loops && bindings[5].required,
              "normal companion roster binds exactly the original Idle/Walk and two nonloop named turns with no combat aliases") ||
       !check(static_cast<unsigned>(SkinnedClip::Idle)==0 && static_cast<unsigned>(SkinnedClip::Walking)==1 &&
              static_cast<unsigned>(SkinnedClip::Attack)==2 && static_cast<unsigned>(SkinnedClip::Dead)==3 &&
              static_cast<unsigned>(SkinnedClip::TurnLeft)==4 && static_cast<unsigned>(SkinnedClip::TurnRight)==5,
              "existing enum IDs and appended named turn IDs remain stable") ||
       !check(original.LoadClips(originalPath.string(),legacy,diagnostic),"original four-slot runtime imports") ||
       !check(fourSlot.LoadClips(path.string(),legacy,diagnostic),"candidate retains the four-slot overload") ||
       !check(named.LoadClips(path.string(),bindings,diagnostic),"six-entry array binds both named turns") ||
       !check(originalActor.Load(originalDirectory,"kit-warden-lod0.runtime.glb",legacy,diagnostic),
              "original actor retains the four-slot overload") ||
       !check(namedActor.Load(path.parent_path(),filename.c_str(),bindings,diagnostic),
              "actor accepts the six-entry array overload"))return finish();

    struct Pose {
        std::vector<TexturedSkinnedRtVertex> vertices;
        std::vector<SkinnedPbrTangent> tangents;
    };
    const auto sample=[&](const SkinnedMeshAsset& model,SkinnedClip clip,float time,Pose& pose) {
        return model.SkinUniquePbr(clip,time,pose.vertices,pose.tangents,diagnostic);
    };
    const auto same=[](const Pose& a,const Pose& b) {
        return SameBytes(a.vertices,b.vertices) && SameBytes(a.tangents,b.tangents);
    };
    for(const auto clip:{SkinnedClip::Idle,SkinnedClip::Walking}) {
        const float duration=original.ClipDuration(clip);
        if(!check(std::isfinite(duration) && duration>0 && fourSlot.ClipDuration(clip)==duration &&
                  named.ClipDuration(clip)==duration,"extended binding retains original Idle/Walk duration"))return finish();
        for(float phase:{0.f,.25f,.5f,.75f,1.f}) {
            Pose a,b,c;
            if(!check(sample(original,clip,phase*duration,a) && sample(fourSlot,clip,phase*duration,b) &&
                      sample(named,clip,phase*duration,c) && same(a,b) && same(a,c),
                      "original and four/six-slot candidate Idle/Walk raw vertices and tangents are byte-identical") ||
               !check(originalActor.Pose(clip,phase*duration,diagnostic) &&
                      namedActor.Pose(clip,phase*duration,diagnostic) &&
                      SameAdmittedActor(originalActor.Asset(),namedActor.Asset()),
                      "six-slot actor preserves original grounded Idle/Walk geometry and PBR contract"))return finish();
        }
    }
    for(const auto clip:{SkinnedClip::Attack,SkinnedClip::Dead,SkinnedClip::TurnLeft,SkinnedClip::TurnRight}) {
        Pose unmapped;
        check(original.ClipDuration(clip)==0 && fourSlot.ClipDuration(clip)==0 &&
              !sample(fourSlot,clip,0,unmapped) && unmapped.vertices.empty() && unmapped.tangents.empty(),
              "legacy four-slot binding never discovers optional combat or new turn clips");
    }
    for(const auto clip:{SkinnedClip::Attack,SkinnedClip::Dead}) {
        Pose unmapped;
        const auto admitted=namedActor.Asset();
        check(named.ClipDuration(clip)==0 && namedActor.Duration(clip)==0 &&
              !sample(named,clip,0,unmapped) && unmapped.vertices.empty() && unmapped.tangents.empty() &&
              !namedActor.Pose(clip,0,diagnostic) && SameAdmittedActor(admitted,namedActor.Asset()),
              "explicit optional combat holes reject pose requests without corrupting the actor");
    }
    for(const auto clip:{SkinnedClip::TurnLeft,SkinnedClip::TurnRight}) {
        const auto slot=static_cast<std::size_t>(clip);
        const float duration=named.ClipDuration(clip);
        if(!check(std::isfinite(duration) && std::abs(duration-.75f)<1e-6f &&
                  namedActor.Duration(clip)==duration,"named turn retains the authored finite 0.75-second duration"))return finish();
        // Independently bind this exact source name into the old Idle slot to
        // detect swapped semantic slots or changed loop/name interpretation.
        SkinnedClipSet referenceBindings{};
        for(auto& binding:referenceBindings.clips)binding={"",false,false};
        referenceBindings.clips[0]=bindings[slot];
        SkinnedMeshAsset reference;
        if(!check(reference.LoadClips(path.string(),referenceBindings,diagnostic),
                  "named source clip also imports through an independent legacy slot"))return finish();
        for(float phase:{0.f,.25f,.5f,.75f,1.f}) {
            Pose a,b;
            if(!check(sample(named,clip,phase*duration,a) && sample(reference,SkinnedClip::Idle,phase*duration,b) && same(a,b),
                      "named slot matches exact source animation bytes through the whole turn"))return finish();
        }
        Pose start,end,middle,before,after;
        if(!check(sample(named,clip,0,start) && sample(named,clip,duration,end) &&
                  sample(named,clip,.5f*duration,middle) && !same(start,middle) &&
                  sample(named,clip,-duration,before) && same(start,before) &&
                  sample(named,clip,1.5f*duration,after) && same(end,after),
                  "nonloop turn clamps both endpoints and does not wrap into the distinct middle pose"))return finish();
        if(!check(namedActor.Pose(clip,duration,diagnostic),"actor evaluates the final turn endpoint"))return finish();
        const auto actorEnd=namedActor.Asset();
        check(namedActor.Pose(clip,1.5f*duration,diagnostic) && SameAdmittedActor(actorEnd,namedActor.Asset()),
              "grounded actor retains its nonloop final endpoint after duration");
    }

    SkinnedMeshAsset rejected;
    check(!rejected.LoadClips(originalPath.string(),bindings,diagnostic) && !rejected.IsLoaded() &&
          diagnostic=="Skinned GLB is missing required clip: KitProof|turn_left",
          "original runtime cannot silently satisfy a required named turn");
    auto missing=bindings;missing[5].name="KitNamedBindingTest|missing_turn_right";
    check(!rejected.LoadClips(path.string(),missing,diagnostic) && !rejected.IsLoaded() &&
          diagnostic=="Skinned GLB is missing required clip: KitNamedBindingTest|missing_turn_right",
          "missing required sixth slot fails rather than using another clip");
    missing[5].required=false;
    check(rejected.LoadClips(path.string(),missing,diagnostic) && rejected.IsLoaded() &&
          rejected.ClipDuration(SkinnedClip::TurnLeft)==named.ClipDuration(SkinnedClip::TurnLeft) &&
          rejected.ClipDuration(SkinnedClip::TurnRight)==0 && rejected.ClipDuration(SkinnedClip::Attack)==0 &&
          rejected.ClipDuration(SkinnedClip::Dead)==0,"optional missing turn retains its own empty slot");

    std::array<SkinnedClipBinding,SkinnedMeshAsset::kMaximumClipBindings+1> oversized{};
    std::copy(bindings.begin(),bindings.end(),oversized.begin());
    const std::string boundsDiagnostic="Skinned clip bindings must contain between one and seven semantic slots.";
    // Empty paths make precedence observable without creating a test file: an
    // allowed roster reaches the existing open error; invalid rosters do not.
    check(!rejected.LoadClips("",std::span<const SkinnedClipBinding>{},diagnostic) &&
          !rejected.IsLoaded() && diagnostic==boundsDiagnostic,"zero bindings reject before GLB file IO");
    check(!rejected.LoadClips("",oversized,diagnostic) && !rejected.IsLoaded() && diagnostic==boundsDiagnostic,
          "oversized named roster rejects before GLB file IO");
    check(!rejected.LoadClips("",bindings,diagnostic) && !rejected.IsLoaded() &&
          diagnostic.find("Could not open skeleton GLB:")==0,"six bindings reach the existing GLB open diagnostic");
    return finish();
}

bool CheckAuthoredKitClip(const std::filesystem::path& directory,
    const std::filesystem::path& reference, horde::scene::SkinnedClip clip, float end, bool loops=false) {
    using namespace horde::scene;
    const auto path=directory/kCompanionTurnRuntimeFile;
    const auto bindings=CompanionChapterClipBindings();
    SkinnedMeshAsset skin;
    assets::SkinnedPbrActor actor;
    std::string diagnostic;
    if(!skin.LoadClips(path.string(),bindings,diagnostic) ||
       !actor.Load(directory,kCompanionTurnRuntimeFile,bindings,diagnostic)) {
        std::cerr<<"Authored Kit clip import: "<<diagnostic<<'\n';return false;
    }
    if(std::abs(skin.ClipDuration(clip)-end)>1e-6f)return false;

    std::ifstream input(reference,std::ios::binary);
    auto read=[&](auto& value){return bool(input.read(reinterpret_cast<char*>(&value),sizeof(value)));};
    std::array<char,4> magic{};
    std::uint32_t samples=0;
    if(!read(magic) || magic!=std::array<char,4>{'K','S','P','1'} || !read(samples) || samples!=8)return false;
    std::vector<TexturedSkinnedRtVertex> vertices;
    std::vector<SkinnedPbrTangent> tangents;
    float maximum=0,previous=-1;
    unsigned vertexCount=0;
    for(unsigned sample=0;sample<samples;++sample) {
        float seconds=0;
        std::uint32_t count=0;
        if(!read(seconds) || !read(count) || !std::isfinite(seconds) || seconds<=previous || seconds>end ||
           count<64 || count>512 || !skin.SkinUniquePbr(clip,seconds,vertices,tangents,diagnostic) ||
           !actor.Pose(clip,seconds,diagnostic) || actor.Asset().vertices.size()!=vertices.size())return false;
        previous=seconds;
        for(unsigned i=0;i<count;++i) {
            std::uint32_t index=0;
            std::array<float,3> expected{};
            if(!read(index) || !read(expected) || index>=vertices.size())return false;
            const auto& position=vertices[index].position;
            for(unsigned axis=0;axis<3;++axis) {
                if(!std::isfinite(expected[axis]) || !std::isfinite(position[axis]) ||
                   position[axis]!=actor.Asset().vertices[index].position[axis])return false;
            }
            maximum=std::max(maximum,std::hypot(position[0]-expected[0],position[1]-expected[1],position[2]-expected[2]));
            ++vertexCount;
        }
    }
    if(std::abs(previous-end)>1e-6f || input.peek()!=std::char_traits<char>::eof())return false;
    const auto finalPose=actor.Asset();
    if(!actor.Pose(clip,loops ? end*2 : end+1,diagnostic) || !SameAdmittedActor(finalPose,actor.Asset()))return false;
    if(clip==SkinnedClip::Sit) {
        using namespace horde::gameplay::dialogue;
        constexpr std::array<std::string_view,2> names{"Head","headfront"};
        std::array<SkinnedNodeTransform,2> nodes{};
        if(!skin.NodeTransforms(clip,end,names,nodes,diagnostic))return false;
        const auto& [head,front]=nodes;
        const float pitch=std::atan2(head[13]-front[13],std::hypot(front[12]-head[12],front[14]-head[14]));
        if(std::hypot(head[12]-kTavernSeatedHead.x,head[13]-kTavernSeatedHead.y,
            head[14]-kTavernSeatedHead.z)>.001f || std::abs(pitch-kTavernSeatedHeadRestPitch)>.002f)return false;
        CompanionActing seated;
        Snapshot speech;
        speech.line=Line::TavernIntroduce;speech.duration=Spec(speech.line).duration;
        for(int tick=0;tick<126;++tick) {
            speech.elapsed=tick/60.f;
            seated.Step(1.f/60.f,speech,true,true,true,false,false,true,Tuple{.4f,-.48f,1.4f});
        }
        const auto rotations=CompanionUpperBodyRotations(seated.State());
        if(!actor.Pose(clip,end,diagnostic,rotations) ||
           actor.Asset().vertices.size()!=finalPose.vertices.size())return false;
        std::size_t changedHeadRows=0;
        for(std::size_t i=0;i<finalPose.vertices.size();++i) {
            const auto& before=finalPose.vertices[i].position;
            const auto& after=actor.Asset().vertices[i].position;
            if(before[1]<1.f && before!=after)return false;
            if(before[1]>1.33f && before!=after)++changedHeadRows;
        }
        if(changedHeadRows==0)return false;
    }
    std::cout<<reference.filename().string()<<" native samples="<<samples<<" compared_vertices="<<vertexCount
        <<" max_blender_error_m="<<maximum<<'\n';
    return maximum<.00015f;
}

int main(int argc,char** argv) {
    if(argc==3 && std::string_view(argv[1])=="--named-turn-bindings")return ValidateNamedTurnBindings(argv[2]);
    if(argc==4 && std::string_view(argv[1])=="--turn-contact")return MeasureKitTurnContact(argv[2],argv[3]);
    if(argc==4 && std::string_view(argv[1])=="--turn-proof")return ValidateKitTurnProof(argv[2],argv[3],std::filesystem::path(HORDE_KIT_RUNTIME_DIRECTORY)/"kit-warden-lod0.runtime.glb");
    if(argc==4 && std::string_view(argv[1])=="--compare-candidate")return CompareCandidate(argv[2],argv[3]);
    if(argc!=1)return 2;
    using namespace horde::scene;
    constexpr std::array<const char*,7> clips{{"Warden|idle","Warden|walk","Warden|run",
        "Warden|jump","Warden|fall","Warden|slide","Warden|mantle"}};
    std::size_t poses=0;int failures=CheckAnalyticTangentFrames()?0:1;
    const std::filesystem::path runtimeDirectory=HORDE_KIT_RUNTIME_DIRECTORY;
    const auto runtimePath=runtimeDirectory/"kit-warden-lod0.runtime.glb";
    const auto turnRuntimePath=runtimeDirectory/kCompanionTurnRuntimeFile;
    assets::AssetManifest manifest;assets::StaticMeshAsset staticAsset;std::string admission;
    if(!assets::AssetManifest::Load(runtimeDirectory/"asset.manifest.json",manifest,admission)||
       !assets::StaticMeshAsset::Load(runtimePath,manifest,staticAsset,admission)||
       staticAsset.vertices.size()!=26945u||staticAsset.indices.size()!=77904u||
       staticAsset.materials.size()!=1u) {
        std::cerr<<"Native Kit PBR admission failed: "<<admission<<'\n';return 1;
    }
    const auto& material=staticAsset.materials[0];
    assets::SkinnedPbrActor actor;
    SkinnedClipSet actorClips{};
    actorClips.clips[0]={"Warden|idle",true,true};
    actorClips.clips[1]={"Warden|walk",true,true};
    for(std::size_t i=2;i<actorClips.clips.size();++i) actorClips.clips[i]={"",false,false};
    if(!actor.Load(runtimeDirectory,"kit-warden-lod0.runtime.glb",actorClips,admission)) {
        std::cerr<<"Scene actor import failed: "<<admission<<'\n';return 1;
    }
    if(!CheckCompanionRig(actor,runtimePath,actorClips))++failures;
    if(!CheckCompanionBlend(actor,runtimePath,actorClips))++failures;
    for(const auto clip:{SkinnedClip::Idle,SkinnedClip::Walking}) {
        for(float fraction:{0.f,.25f,.5f,.75f}) {
            if(!actor.Pose(clip,fraction*actor.Duration(clip),admission)) return 1;
            const auto unobserved=actor.Asset();
            SkinWorkMetrics work{1,2,3,4,5,6,7};
            if(!actor.Pose(clip,fraction*actor.Duration(clip),admission,{},nullptr,&work) ||
               !SameAdmittedActor(unobserved,actor.Asset()) || work.vertices!=26945 || work.joints!=24 ||
               work.copies!=2 || work.copyBytes!=26945*(sizeof(TexturedSkinnedRtVertex)+sizeof(assets::StaticRtVertex))) {
                std::cerr<<"Optional skin attribution changed output or retained stale work counters\n";return 1;
            }
            const auto& pose=actor.Asset();
            if(std::abs(pose.bounds.minimum[1])>1e-5f ||
               pose.bounds.maximum[1]<1.4f || pose.bounds.maximum[1]>2.3f ||
               pose.indices!=staticAsset.indices) {
                std::cerr<<"Actor must retain indexed topology and human-scale ground contact\n";return 1;
            }
            for(const auto& node:pose.nodeTransforms)
                if(node.world!=std::array<float,16>{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1}) return 1;
            for(std::size_t i=0;i<pose.vertices.size();++i)
                if(pose.vertices[i].uv0!=staticAsset.vertices[i].uv0) return 1;
        }
    }
    if(material.baseColorTexture<0||material.normalTexture<0||material.ormTexture<0||
       material.emissiveTexture<0||std::abs(material.normalScale-.7f)>1e-5f||
       std::abs(material.emissiveFactor[0]-.55f)>1e-5f) {
        std::cerr<<"Kit's four authored PBR maps/factors must survive native import\n";return 1;
    }
    for(const auto name:clips) {
        SkinnedMeshAsset model;SkinnedClipSet bindings{};
        bindings.clips[0]={name,false,true};
        for(std::size_t i=1;i<bindings.clips.size();++i) bindings.clips[i]={"",false,false};
        std::string diagnostic;
        if(!model.LoadClips(HORDE_KIT_SOURCE_CANDIDATE,bindings,diagnostic)) {
            std::cerr<<"Native clip import rejected "<<name<<": "<<diagnostic<<'\n';++failures;continue;
        }
        SkinnedMeshAsset runtimeModel,turnRuntimeModel;
        if(!runtimeModel.LoadClips(runtimePath.string(),bindings,diagnostic)||
           !runtimeModel.ValidateStaticVertexLayout(staticAsset,diagnostic)||
           !turnRuntimeModel.LoadClips(turnRuntimePath.string(),bindings,diagnostic)||
           !turnRuntimeModel.ValidateStaticVertexLayout(staticAsset,diagnostic)) {
            std::cerr<<"Runtime Kit skin/static layout rejected: "<<diagnostic<<'\n';return 1;
        }
        const float duration=model.ClipDuration(SkinnedClip::Idle);
        if(!std::isfinite(duration)||duration<=0||!model.HasTexcoords()||!model.HasTangents()) {
            std::cerr<<"Missing finite clip duration/UV/tangent streams "<<name<<'\n';++failures;continue;
        }
        for(float fraction:{0.f,.25f,.5f,.75f,1.f}) {
            std::vector<TexturedSkinnedRtVertex> unique,reference;
            std::vector<SkinnedPbrTangent> tangents;
            if (!model.SkinUniqueTextured(SkinnedClip::Idle,fraction*duration,reference,diagnostic) ||
                !model.SkinUniquePbr(SkinnedClip::Idle,fraction*duration,unique,tangents,diagnostic) ||
                unique.size()!=reference.size() || tangents.size()!=unique.size() ||
                std::memcmp(unique.data(),reference.data(),unique.size()*sizeof(unique[0]))!=0) {
                std::cerr<<"PBR skin must preserve native unique positions/normals/UVs and supply tangents "<<name<<'\n';
                ++failures;
            } else {
                for(std::size_t v=0;v<unique.size();++v) {
                    const auto& t=tangents[v].tangent;const auto& n=unique[v].normal;
                    const float length=std::sqrt(t[0]*t[0]+t[1]*t[1]+t[2]*t[2]);
                    const float dot=t[0]*n[0]+t[1]*n[1]+t[2]*n[2];
                    if(!std::isfinite(length)||std::abs(length-1)>1e-4f||
                       !std::isfinite(dot)||std::abs(dot)>1e-4f||std::abs(t[3])!=1) {
                        std::cerr<<"PBR skin tangent frame is invalid "<<name<<'\n';++failures;break;
                    }
                }
                std::vector<TexturedSkinnedRtVertex> repeated;
                std::vector<SkinnedPbrTangent> repeatedTangents;
                if(!model.SkinUniquePbr(SkinnedClip::Idle,fraction*duration,repeated,repeatedTangents,diagnostic)||
                   repeated.size()!=unique.size()||repeatedTangents.size()!=tangents.size()||
                   std::memcmp(repeated.data(),unique.data(),unique.size()*sizeof(unique[0]))||
                   std::memcmp(repeatedTangents.data(),tangents.data(),tangents.size()*sizeof(tangents[0]))) ++failures;
                if(!runtimeModel.SkinUniquePbr(SkinnedClip::Idle,fraction*duration,repeated,repeatedTangents,diagnostic)||
                   repeated.size()!=unique.size()||repeatedTangents.size()!=tangents.size()||
                   std::memcmp(repeated.data(),unique.data(),unique.size()*sizeof(unique[0]))||
                   std::memcmp(repeatedTangents.data(),tangents.data(),tangents.size()*sizeof(tangents[0]))) {
                    std::cerr<<"Runtime derivative changed a native source skin pose/tangent\n";++failures;
                }
                if(!turnRuntimeModel.SkinUniquePbr(SkinnedClip::Idle,fraction*duration,repeated,repeatedTangents,diagnostic)||
                   repeated.size()!=unique.size()||repeatedTangents.size()!=tangents.size()||
                   std::memcmp(repeated.data(),unique.data(),unique.size()*sizeof(unique[0]))||
                   std::memcmp(repeatedTangents.data(),tangents.data(),tangents.size()*sizeof(tangents[0]))) {
                    std::cerr<<"Selected turn runtime changed an original native clip pose/tangent\n";++failures;
                }
            }
            std::vector<TexturedSkinnedRtVertex> vertices;
            if(!model.SkinTextured(SkinnedClip::Idle,fraction*duration,vertices,diagnostic)||vertices.empty()) {
                std::cerr<<"Native skin failed "<<name<<": "<<diagnostic<<'\n';++failures;continue;
            }
            if(vertices.size()!=staticAsset.indices.size()) ++failures;
            else for(std::size_t v=0;v<vertices.size();++v) {
                const auto index=staticAsset.indices[v];
                if(index>=unique.size() || std::memcmp(&vertices[v],&unique[index],sizeof(vertices[v]))) {
                    std::cerr<<"Expanded skin differs from indexed PBR skin\n";++failures;break;
                }
            }
            std::array<float,3> minimum{},maximum{};
            minimum.fill(std::numeric_limits<float>::infinity());
            maximum.fill(-std::numeric_limits<float>::infinity());
            bool finite=true;
            for(const auto& vertex:vertices) for(std::size_t axis=0;axis<3;++axis) {
                finite&=std::isfinite(vertex.position[axis])&&std::isfinite(vertex.normal[axis])&&
                    std::isfinite(vertex.texcoord[axis<2?axis:0]);
                minimum[axis]=std::min(minimum[axis],vertex.position[axis]);
                maximum[axis]=std::max(maximum[axis],vertex.position[axis]);
            }
            if(!finite||maximum[1]-minimum[1]<=.01f) ++failures;
            std::cout<<name<<" phase="<<fraction<<" duration="<<duration<<" vertices="<<vertices.size()
                <<" height="<<maximum[1]-minimum[1]<<" minY="<<minimum[1]<<" maxY="<<maximum[1]<<'\n';++poses;
        }
        std::vector<TexturedSkinnedRtVertex> rejected(1);
        std::vector<SkinnedPbrTangent> rejectedTangents(1);
        for(float badTime:{std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity()})
            if(model.SkinUniquePbr(SkinnedClip::Idle,badTime,rejected,rejectedTangents,diagnostic)||
               !rejected.empty()||!rejectedTangents.empty()) ++failures;
        if(model.SkinUniquePbr(static_cast<SkinnedClip>(255),0,rejected,rejectedTangents,diagnostic)||
           !rejected.empty()||!rejectedTangents.empty()) ++failures;
    }
    // Keep the original seven-clip/35-pose source guard above. The selected
    // runtime additionally has the two named turns; it must pass the shared
    // six-slot roster, optional-hole, endpoint and original Idle/Walk byte gates.
    if(ValidateNamedTurnBindings(runtimeDirectory/kCompanionTurnRuntimeFile,true)!=0)++failures;
    using namespace horde::gameplay::dialogue;
    const auto source=runtimeDirectory.parent_path().parent_path()/"source";
    const auto road=source/"kit-ankle-approach-v1/native";
    if(!CheckAuthoredKitClip(runtimeDirectory,source/"kit-hearth-sit-study-v1/native/native-sit-reference.bin",
        SkinnedClip::Sit,kTavernSitDurationSeconds)) { std::cerr<<"Native hearth sit correspondence failed.\n"; ++failures; }
    if(!CheckAuthoredKitClip(runtimeDirectory,road/"ankle_assess-reference.bin",
        SkinnedClip::AnkleAssessment,kAnkleAssessmentDurationSeconds) ||
       !CheckAuthoredKitClip(runtimeDirectory,road/"protective_walk-reference.bin",
        SkinnedClip::ProtectiveWalk,kProtectiveWalkDurationSeconds,true)) {
        std::cerr<<"Native Bellwether approach correspondence failed.\n";++failures;
    }
    if(const char* privateRoot=std::getenv("HORDE_BELLWETHER_PRIVATE_ROOT");
       privateRoot&&*privateRoot) {
        if(!CheckResidentAttentionRigs(privateRoot))++failures;
    } else {
        std::cout<<"Private Bellwether resident directional proof skipped (HORDE_BELLWETHER_PRIVATE_ROOT unset).\n";
    }
    std::cout<<"Kit source intake clips=7 sampled_poses="<<poses<<" failures="<<failures
        <<" normal_turn_runtime_contract=CHECKED\n";
    return failures?1:0;
}

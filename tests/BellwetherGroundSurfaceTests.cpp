#include "scene/BellwetherShell.h"
#include "scene/ChapterTerrainAdmission.h"
#include "scene/assets/AssetManifest.h"
#include "scene/assets/WorldTriangleKey.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <map>
#include <string>

namespace {
using namespace horde::scene;
using Surface=horde::gameplay::simulation::TriangleSupportSurface;

bool LoadTown(const std::filesystem::path& assetsRoot,assets::StaticMeshAsset& mesh,std::string& error) {
    const auto directory=assetsRoot/"models/world/runtime/bellwether-tavern-v1";
    assets::AssetManifest manifest;
    return assets::AssetManifest::Load(directory/"asset.manifest.json",manifest,error) &&
           assets::StaticMeshAsset::Load(directory/"bellwether-tavern-v1.glb",manifest,mesh,error);
}

auto OriginalWalkableTriangles(const assets::StaticMeshAsset& mesh) {
    std::map<assets::WorldTriangleKey,std::size_t> result;
    for(const auto& primitive:mesh.primitives) {
        if(mesh.nodeTransforms[primitive.nodeTransformIndex].name!="BellwetherWalkable")continue;
        const bool stone=mesh.materials[primitive.materialIndex].name=="HordeTownStone";
        const auto storeIndices=stone?3*(horde::gameplay::bellwether::kStoreRoomExtraGround+
            horde::gameplay::bellwether::kGardenInteriorFloor+horde::scene::kCivicFloors):0;
        if(primitive.indexCount<storeIndices)return decltype(result){};
        for(std::size_t i=0;i<primitive.indexCount-storeIndices;i+=3)
            ++result[assets::KeyWorldTriangle(mesh,primitive,i)];
    }
    return result;
}

std::uint64_t WalkableDigest(const std::map<assets::WorldTriangleKey,std::size_t>& triangles) {
    std::uint64_t hash=14695981039346656037ull;
    for(const auto& [triangle,count]:triangles)for(std::size_t repeat=0;repeat<count;++repeat)
        for(const auto& corner:triangle)for(const auto coordinate:corner) {
            const auto bits=static_cast<std::uint64_t>(coordinate);
            for(unsigned shift=0;shift<64;shift+=8) {
                hash^=(bits>>shift)&0xffu;
                hash*=1099511628211ull;
            }
        }
    return hash;
}

struct LoadedScene {
    assets::StaticMeshAsset world;
    std::shared_ptr<const Surface> support;
    std::size_t worldIndices=0;
    std::size_t ground=0,steps=0,baseObstacles=0,obstacles=0;
};

bool LoadScene(const std::filesystem::path& assetsRoot,LoadedScene& result,std::string& error) {
    result={};
    for(const auto* name:{"MedievalWall02","TombEarthenware","TombCharredWick"}) {
        assets::StaticMaterial material;material.name=name;result.world.materials.push_back(material);
    }
    result.world.nodeTransforms.push_back({"identity",{{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1}}});
    assets::StaticRtVertex v{};v.position[0]=-40.f;v.normal[1]=1.f;v.tangent[0]=1.f;v.tangent[3]=1.f;
    result.world.vertices.push_back(v);v.position[0]=-39.f;result.world.vertices.push_back(v);
    v.position[2]=1.f;result.world.vertices.push_back(v);
    result.world.indices={0,1,2};result.world.primitives.push_back({0,0,3,0,0});
    result.world.bounds={{{-40,0,0}},{{-39,0,1}}};
    if(!AppendChapterTerrain(assetsRoot,result.world,result.support,error))return false;
    result.baseObstacles=result.support->NonWalkableTriangleCount();
    if(!AppendBellwetherShell(assetsRoot,result.world,result.support,error))return false;
    result.worldIndices=result.world.indices.size();
    result.ground=result.support->TriangleCount();
    result.steps=result.support->StepTriangleCount();
    result.obstacles=result.support->NonWalkableTriangleCount();
    return true;
}
}

int main(int argc,char** argv) {
    if(argc!=1 && argc!=3) {
        std::cerr<<"Usage: horde_rt_bellwether_ground_surface_tests [--assets-root <assets directory>]\n";
        return 2;
    }
    auto root=std::filesystem::path(HORDE_RT_SOURCE_DIR)/"assets";
    if(argc==3) {
        if(std::string_view(argv[1])!="--assets-root")return 2;
        root=std::filesystem::path(argv[2]);
    }
    unsigned failures=0;
    const auto check=[&](bool condition,const char* label) {
        if(!condition) {++failures;std::cerr<<"FAIL: "<<label<<'\n';}
    };
    std::string error;
    assets::StaticMeshAsset candidate;
    const bool loadedTown = LoadTown(root,candidate,error);
    check(loadedTown,error.c_str());
    if(failures) return 1;
    const auto candidateFaces=OriginalWalkableTriangles(candidate);
    constexpr std::uint64_t pinnedParentWalkableDigest=0x5f3cbe2d8ff393eaull;
    const auto actualWalkableDigest=WalkableDigest(candidateFaces);
    if(candidateFaces.size()!=4947 || actualWalkableDigest!=pinnedParentWalkableDigest)
        std::cerr<<"walkable key diagnostic count="<<candidateFaces.size()<<" digest=0x"<<std::hex<<actualWalkableDigest<<std::dec<<'\n';
    check(candidateFaces.size()==4947 && actualWalkableDigest==pinnedParentWalkableDigest,
          "all 4,947 sorted walkable triangle keys match the untouched c768 parent GLB digest");
    std::array<std::size_t,2> materialFaces{};
    for(const auto& primitive:candidate.primitives) {
        if(candidate.nodeTransforms[primitive.nodeTransformIndex].name!="BellwetherWalkable")continue;
        const auto& name=candidate.materials[primitive.materialIndex].name;
        const std::size_t material=name=="HordeTownStone"?0u:
            name=="ChapterTrailDampSand"?1u:2u;
        if(material<2)materialFaces[material]+=primitive.indexCount/3u;
    }
    check(materialFaces[0]==2890+horde::gameplay::bellwether::kStoreRoomExtraGround+
          horde::gameplay::bellwether::kGardenInteriorFloor+horde::scene::kCivicFloors && materialFaces[1]==2057,
          "the original paving and trail roster gains only the admitted interior floors and thresholds");
    check(candidate.primitives.size()==8 && candidate.materials.size()==7,
          "the town GLB keeps the accepted earth-and-stone material roster");

    LoadedScene candidateScene;
    const bool loadedScene = LoadScene(root,candidateScene,error);
    check(loadedScene,error.c_str());
    if(failures)return 1;
    constexpr auto rayFootprintMip = static_cast<std::uint32_t>(
        horde::vulkan::raytracing::RtMaterialFlag::RayFootprintMip);
    for (const auto& material : candidateScene.world.materials) {
        const bool terrain = material.name == "ChapterTrailDampSand" ||
                             material.name == "ChapterForestGround";
        check(((material.flags & rayFootprintMip) != 0u) == terrain,
              "the terrain materials opt in to ray footprint mip selection");
    }
    check(candidateScene.ground>=4947 && candidateScene.obstacles>0,
          "terrain and non-walkable building contacts remain admitted");
    check(candidateScene.obstacles==candidateScene.baseObstacles+
              kBellwetherSolidTriangles-horde::gameplay::bellwether::kBellwetherHearthDressingVisualOnlyTriangles-
              horde::gameplay::bellwether::kStoreRoomStockTriangles-
              horde::gameplay::bellwether::kGardenInteriorDetailTriangles-kCivicFurnitureDetail+kBellwetherGlazingTriangles,
          "the town keeps the hearth and prop contacts and the physical store structure while ignoring render-only stock");
    const auto route=candidateScene.support->Query(48.3f,92.2f);
    check(route.found && route.walkable && route.surface==horde::gameplay::simulation::SupportSurface::Earth,
          "the mapped lower route uses Earth support under the authored soil material");
    const auto landing=candidateScene.support->Query(82.3f,123.7f);
    check(landing.found && landing.walkable && landing.surface==horde::gameplay::simulation::SupportSurface::Stone,
          "the tavern ramp threshold keeps its existing stone support");
    if(failures) return 1;
    std::cout<<"PASS: ground faces stone="<<materialFaces[0]<<" trail="<<materialFaces[1]
             <<"; original walkable-key digest and support checks match.\n";
    return 0;
}

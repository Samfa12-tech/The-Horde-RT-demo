#include "gameplay/simulation/GameSimulation.h"
#include "scene/BellwetherShell.h"
#include "gameplay/effects/BellwetherHearth.h"
#include "gameplay/simulation/DevelopmentWorldRoute.h"
#include "gameplay/traversal/BellwetherEastRoute.h"
#include "gameplay/traversal/ChapterTerrainMovement.h"
#include "gameplay/traversal/BellwetherNorthRoute.h"
#include "gameplay/traversal/WaysideArchive.h"
#include "gameplay/traversal/BellwetherTavernDoor.h"
#include "gameplay/traversal/BellwetherWestRoute.h"
#include "scene/ChapterTerrainSurface.h"
#include "scene/ChapterRegionalWater.h"
#include "scene/assets/AssetManifest.h"
#include "scene/atmosphere/ChimneySmoke.h"
#include "scene/assets/StaticPrimitiveGrouping.h"
#include "scene/assets/WorldTriangleKey.h"
#include "../assets/models/world/source/bellwether-tavern-v1/staging.generated.h"
#include "../assets/models/world/source/bellwether-hearth-service-v1/geometry.generated.h"
#include "../assets/models/world/source/bellwether-square-waymarker-v1/geometry.generated.h"
#include <algorithm>
#include <cstring>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <map>
#include <string_view>
#include <utility>
#include <vector>
#include "gameplay/traversal/BellwetherStock.h"

namespace {
bool CheckTavernDetailCandidates(const std::filesystem::path& directory, const horde::scene::assets::StaticMeshAsset& town) {
    using namespace horde::scene::assets;
    using namespace horde::gameplay::bellwether;
    using Surface=horde::gameplay::simulation::TriangleSupportSurface;
    constexpr std::array identity{1.f,0.f,0.f,0.f, 0.f,1.f,0.f,0.f, 0.f,0.f,1.f,0.f, 0.f,0.f,0.f,1.f};
    std::string diagnostic;
    const auto load=[&](const std::string& name,const char* node,std::size_t triangles,StaticMeshAsset& mesh) {
        AssetManifest manifest;
        return AssetManifest::Load(directory/(name+".manifest.json"),manifest,diagnostic) &&
               StaticMeshAsset::Load(directory/(name+".glb"),manifest,mesh,diagnostic) &&
               mesh.indices.size()==triangles*3 && mesh.nodeTransforms.size()==1 &&
               mesh.nodeTransforms.front().name==node && mesh.nodeTransforms.front().world==identity;
    };
    const auto triangles=[](const StaticMeshAsset& mesh) {
        std::vector<Surface::Triangle> result;
        result.reserve(mesh.indices.size()/3);
        for(const auto& primitive:mesh.primitives) {
            for(std::size_t i=0;i<primitive.indexCount;i+=3) {
                Surface::Triangle triangle;
                for(unsigned j=0;j<3;++j) {
                    const auto index=mesh.indices[primitive.indexOffset+i+j];
                    const auto& p=mesh.vertices[primitive.vertexOffset+index].position;
                    triangle.points[j]={p[0],p[1],p[2]};
                }
                result.push_back(triangle);
            }
        }
        return result;
    };
    const auto keys=[](const StaticMeshAsset& mesh) {
        std::map<WorldTriangleKey,std::size_t> result;
        for(const auto& primitive:mesh.primitives) {
            for(std::size_t i=0;i<primitive.indexCount;i+=3)++result[KeyWorldTriangle(mesh,primitive,i)];
        }
        return result;
    };
    StaticMeshAsset shared,near,mid,far;
    constexpr auto furnitureNode="BellwetherTavernFurniture";
    if(!load("tavern-architecture","BellwetherTavernArchitecture",542,shared) ||
       !load("tavern-furniture-lod0",furnitureNode,1012,near) ||
       !load("tavern-furniture-lod1",furnitureNode,276,mid) ||
       !load("tavern-furniture-lod2",furnitureNode,144,far)) {
        std::cerr<<"B01 detail candidate import: "<<diagnostic<<'\n';return false;
    }
    auto townTriangles=keys(town);
    for(const auto* selected:{&shared,&near}) {
        for(const auto& [triangle,count]:keys(*selected)) {
            const auto found=townTriangles.find(triangle);
            if(found==townTriangles.end() || found->second<count)return false;
            found->second-=count;
        }
    }
    const auto sharedTriangles=triangles(shared);
    const auto architecture=Surface::Build(sharedTriangles,diagnostic);
    constexpr float floorY=kSouthDoorHinge[1];
    if(!architecture ||
       !architecture->HorizontalVolumeClear(82.3f,120.f,82.3f,118.55f,floorY+.05f,floorY+2.45f,.10f) ||
       architecture->HorizontalVolumeClear(84.f,120.f,84.f,118.55f,floorY+.05f,floorY+2.45f,.10f) ||
       !architecture->HorizontalVolumeClear(86.88f,119.3f,86.88f,118.7f,floorY+2.03f,floorY+2.05f,.01f))
        return false;
    for(const auto* mesh:{&near,&mid,&far}) {
        const auto furnitureTriangles=triangles(*mesh);
        const auto furniture=Surface::Build(furnitureTriangles,diagnostic);
        if(!furniture || mesh->bounds.minimum!=near.bounds.minimum || mesh->bounds.maximum!=near.bounds.maximum ||
           mesh->materials.size()!=1 || mesh->materials.front().name!="HordeTavernTimber")return false;
        for(const auto& mark:{kChairSeat,kTableTop}) {
            if(furniture->HorizontalVolumeClear(mark[0],mark[2],mark[0],mark[2],mark[1]-.002f,mark[1]+.002f,.025f))
                return false;
        }
    }
    return true;
}
}

int main(int argc,char** argv) {
    const bool alternateAssets=argc==3 && std::string_view(argv[1])=="--assets-root";
    if((argc>2 && !alternateAssets) || (argc==2 && std::string_view(argv[1])=="--assets-root")) {
        std::cerr<<"Usage: horde_rt_bellwether_shell_tests [detail-directory | --assets-root directory]\n";return 2;
    }
    using namespace horde::scene;
    bool ok=true;
    const auto check=[&](bool v,const char* m){if(!v){ok=false;std::cerr<<"FAIL: "<<m<<'\n';}};
    {
        using namespace horde::gameplay::bellwether;
        BellwetherStockIdle idle;
        const auto& [x, z] = kBellwetherStockPigXZ;
        const auto advance = [&](float playerX, unsigned ticks) {
            for (unsigned tick=0; tick<ticks; ++tick) idle.Step(playerX,z,1.f/60.f);
        };
        advance(x+20.f,140);
        check(idle.Poses()==StockHeadPoses{},"stock settles outside the yard without consuming its idle sequence");
        advance(x,140);
        const auto sniff=idle.Poses();
        check(sniff[0].yawRadians>.12f && sniff[1]==StockHeadPose{} && sniff[2]==StockHeadPose{},
            "the pig sniffs while both hens remain settled");
        idle.Step(x,z,0.f);
        check(idle.Poses()==sniff,"zero elapsed simulation time preserves the livestock pose");
        advance(x+20.f,20);
        check(idle.Poses()[0].yawRadians>0.f && idle.Poses()[0].yawRadians<sniff[0].yawRadians,
            "leaving the livestock yard eases the head back toward rest");
        advance(x+20.f,60);
        check(idle.Poses()==StockHeadPoses{},"livestock returns fully to rest when the player leaves");
        advance(x,120);
        check(idle.Poses()[0]==StockHeadPose{} && idle.Poses()[1].yawRadians<-.25f && idle.Poses()[2]==StockHeadPose{},
            "only the roost hen turns during its fixed-tick gesture");
    }
    assets::StaticMeshAsset world;
    for(const auto* name:{"MedievalWall02","TombEarthenware","TombCharredWick"}) {
        assets::StaticMaterial m;m.name=name;world.materials.push_back(m);
    }
    world.nodeTransforms.push_back({"identity",{{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1}}});
    assets::StaticRtVertex v{};v.position[0]=-40;v.normal[1]=1;v.tangent[0]=1;v.tangent[3]=1;
    world.vertices.push_back(v);v.position[0]=-39;world.vertices.push_back(v);
    v.position[2]=1;world.vertices.push_back(v);world.indices={0,1,2};world.primitives.push_back({0,0,3,0,0});
    world.bounds={{{-40,0,0}},{{-39,0,1}}};
    std::string error;
    const auto root=alternateAssets?std::filesystem::path(argv[2]):std::filesystem::path(HORDE_RT_SOURCE_DIR)/"assets";
    const auto terrainRoot=root/"models/world/runtime/chapter-terrain-v1";
    assets::AssetManifest terrainManifest;
    assets::StaticMeshAsset terrainMesh;
    if(!assets::AssetManifest::Load(terrainRoot/"asset.manifest.json",terrainManifest,error) ||
       !assets::StaticMeshAsset::Load(terrainRoot/"chapter-terrain-lod0.runtime.glb",terrainManifest,terrainMesh,error)) {
        std::cerr<<error<<'\n';return 1;
    }
    const auto originalTerrain=PrepareChapterTerrainSurface(terrainMesh,error);
    if(!originalTerrain) {
        std::cerr<<error<<'\n';
        return 1;
    }
    // The standalone shell fixture starts with only the historic stone rows.
    // Provide the exact chapter material rows the production scene admits
    // before the Bellwether earth primitives are mapped into the world owner.
    for(std::size_t i=0;i<terrainMesh.materials.size();++i) {
        auto material=terrainMesh.materials[i];
        material.textureGroup=static_cast<std::int32_t>(4+i);
        material.deferTextureAllocation=true;
        world.materials.push_back(std::move(material));
    }
    const auto before=world;
    // Use the actual RT vertices and the same native support query as walking.
    // The end segments taper beneath the main river. Interior samples cover
    // the bed, the retaining banks and the short drop through the wheel bay.
    // Physical wheel envelope from the linked Blender source layout.
    constexpr std::array<float,3> axle{137.2f,-21.10f,109.35f};
    constexpr float radius=1.50f,halfWidth=.88f;
    const auto& waterFaces=ChapterRegionalWaterTriangles();
    for(std::size_t section=1;section+2<kBellwetherMillraceStations.size();++section) {
        const auto face=kChapterOriginalRegionalWaterTriangleCount+section*2;
        const auto& first=waterFaces[face];
        const auto& second=waterFaces[face+1];
        bool bed=true,banks=true;
        for(int step=0;step<=12;++step) {
            const float t=float(step)/12;
            const float surface=std::lerp(first[0][1],second[1][1],t);
            for(float across:{0.f,.15f,.5f,.85f,1.f}) {
                const auto coordinate=[&](std::size_t axis) {
                    const float left=std::lerp(first[0][axis],second[1][axis],t);
                    const float right=std::lerp(first[2][axis],first[1][axis],t);
                    return std::lerp(left,right,across);
                };
                const float z=coordinate(2);
                const auto ground=originalTerrain->Query(coordinate(0),z);
                const bool wheelBay=z>axle[2]-radius-1.f && z<axle[2]+radius+.18f;
                const float cover=ground.worldY-surface;
                if(across==0.f || across==1.f) banks=banks && ground.found && cover>.025f;
                else bed=bed && ground.found && (wheelBay || cover>-.43f) && cover<-.34f;
            }
        }
        check(bed,"millrace has continuous native bed support under each graded RT segment");
        check(banks,"millrace water ends inside raised terrain along both bed edges");
    }
    bool wheelClearsTerrain=true;
    for(int step=-32;step<=32;++step) {
        const float dz=radius*static_cast<float>(step)/32.f;
        const float rimBottom=axle[1]-std::sqrt(std::max(0.f,radius*radius-dz*dz));
        for(float dx:{-halfWidth,-halfWidth*.5f,0.f,halfWidth*.5f,halfWidth}) {
            const auto bed=originalTerrain->Query(axle[0]+dx,axle[2]+dz);
            wheelClearsTerrain=wheelClearsTerrain && bed.found && bed.worldY<rimBottom-.15f;
        }
    }
    check(wheelClearsTerrain,"the complete wheel rotation envelope clears the actual native terrain by at least 15 cm");
    auto support=originalTerrain;
    assets::StaticMeshAsset glazing,cover,ledger,door;
    const auto result=AppendBellwetherShell(root,world,support,error,&glazing,&cover,&ledger,&door);
    if(!result)std::cerr<<error<<'\n';
    check(result,"real exported town and its tavern interior enter the native world owner");
    if(result) {
        using namespace horde::gameplay::bellwether;
        const auto& cookpot=kBellwetherHearthDressingCookpot;
        const auto& fire=horde::gameplay::effects::kBellwetherHearthFlame;
        constexpr float hearthFireRadius=.42f;
        const float cookpotFireDistance=std::hypot(cookpot[0]-fire[0],cookpot[2]-fire[2]);
        check(kBellwetherHearthDressingRenderTriangles==520u &&
              kBellwetherHearthDressingContactTriangles==128u &&
              kBellwetherHearthDressingVisualOnlyTriangles==392u &&
              std::abs(cookpotFireDistance-.78339f)<.001f &&
              cookpotFireDistance>hearthFireRadius+.225f,
              "the 520-triangle hearth layer keeps 128 physical and 392 visual-only triangles on existing rows");
        const auto hearthView=support->Query(83.8044f,109.9605f);
        check(hearthView.found && support->NonWalkableVolumeClear(
                  83.8044f,109.9605f,83.8044f,109.9605f,
                  hearthView.worldY+.05f,hearthView.worldY+1.80f,horde::gameplay::kPlayerCollisionRadius),
              "the recorded first-person hearth view keeps its standing capsule clear of the new dressing");
        const auto woodXZ=kBellwetherHearthDressingWoodStackXZ;
        const auto woodGround=support->Query(woodXZ[0],woodXZ[1]);
        check(woodGround.found && !support->NonWalkableVolumeClear(
                  woodXZ[0]-.25f,woodXZ[1],woodXZ[0]+.25f,woodXZ[1],
                  woodGround.worldY+.06f,woodGround.worldY+.33f,.04f),
              "the split billets rest on native ground and have solid contact on the hearth shoulder");
        constexpr float hearthSillY=-8.7095508f;
        check(!support->NonWalkableVolumeClear(80.85f,109.90f,80.85f,109.90f,
                  hearthSillY+1.84f-.015f,hearthSillY+1.84f+.015f,.025f),
              "the projecting stone mantel remains a physical ledge");
        const auto& foot=kMillBenchLampFoot;
        const auto& flame=kMillBenchLampFlame;
        const auto& light=kMillBenchLampLight;
        check(std::abs(foot[1]+.16f-kMillComparison[1])<.002f &&
              !support->NonWalkableVolumeClear(foot[0]-.14f,foot[2],foot[0],foot[2],
                  foot[1]+.01f,foot[1]+.04f,.012f) &&
              support->NonWalkableVolumeClear(flame[0],flame[2],flame[0],flame[2],
                  flame[1]+.005f,flame[1]+.121f,.043f) &&
              support->NonWalkableVolumeClear(light[0],light[2],light[0],light[2],light[1]-.015f,light[1]+.015f,.012f),
              "mill lamp clamps to the admitted bench and leaves a clear open wick and emitting point below the hood");
    }
    using Tier=BellwetherFurnitureDetail;
    const auto select=[](float beyond,Tier current) {
        return SelectBellwetherFurnitureDetail(82.3f,
            horde::gameplay::bellwether::kRoomMax[2]+beyond,current);
    };
    const std::array approach{std::pair{30.f,Tier::Far},std::pair{17.f,Tier::Far},
        std::pair{15.f,Tier::Mid},std::pair{5.f,Tier::Mid},std::pair{3.f,Tier::Near},
        std::pair{0.f,Tier::Near},std::pair{5.f,Tier::Near},std::pair{7.f,Tier::Mid},
        std::pair{19.f,Tier::Mid},std::pair{21.f,Tier::Far},std::pair{19.f,Tier::Far},
        std::pair{8.f,Tier::Mid},std::pair{2.f,Tier::Near}};
    auto tier=Tier::Near;
    for(const auto& [position,wanted]:approach) {
        tier=select(position,tier);
        check(tier==wanted,"room entry, retreat and repeat approach keep the tier through hysteresis bands");
    }
    check(SelectBellwetherFurnitureDetail(100.f,108.f,Tier::Far)==Tier::Near,
          "the full interior perimeter selects original furniture");
    if(result) {
        if(argc==2) {
            auto base=before;
            auto baseSupport=originalTerrain;
            horde::scene::assets::StaticMeshAsset furniture;
            const bool isolated=AppendBellwetherShell(root,base,baseSupport,error,
                nullptr,nullptr,nullptr,nullptr,Tier::Near,&furniture);
            if(!isolated)std::cerr<<error<<'\n';
            check(isolated && base.indices.size()+kBellwetherFurnitureTriangles.front()*3==world.indices.size() &&
                  furniture.materials.size()==1 && furniture.primitives.size()==kBellwetherFurnitureTriangles.size() &&
                  baseSupport->RetainedBytes()==support->RetainedBytes(),
                  "staging tiers separates the original triangles once and preserves authored collision");
            if(isolated && furniture.primitives.size()==kBellwetherFurnitureTriangles.size())
                for(std::size_t lod=0;lod<furniture.primitives.size();++lod)
                    check(furniture.primitives[lod].indexCount==kBellwetherFurnitureTriangles[lod]*3,
                          "each isolated tier owns exactly its admitted triangles");
            check(CheckTavernDetailCandidates(argv[1],world),
                  "source-review detail candidates match the tavern registration, apertures and furniture levels");
            for(const auto detail:{BellwetherFurnitureDetail::Mid,BellwetherFurnitureDetail::Far}) {
                auto comparison=before;
                auto comparisonSupport=originalTerrain;
                const auto level=static_cast<std::size_t>(detail);
                const auto delta=kBellwetherFurnitureTriangles.front()-kBellwetherFurnitureTriangles[level];
                const bool admitted=AppendBellwetherShell(root,comparison,comparisonSupport,error,
                    nullptr,nullptr,nullptr,nullptr,detail);
                if(!admitted)std::cerr<<error<<'\n';
                check(admitted && comparison.indices.size()+delta*3==world.indices.size() &&
                      comparison.vertices.size()<world.vertices.size() && comparison.materials.size()==world.materials.size() &&
                      comparison.primitives.size()==world.primitives.size(),
                      "each fixed render tier replaces only the source furniture under the same owning primitive");
                if(admitted)check(comparisonSupport->RetainedBytes()==support->RetainedBytes() &&
                      comparisonSupport->Query(82.3f,119.2f).worldY==support->Query(82.3f,119.2f).worldY &&
                      !comparisonSupport->NonWalkableVolumeClear(82.f,107.3f,82.f,107.3f,
                          horde::gameplay::bellwether::kChairSeat[1]-.002f,horde::gameplay::bellwether::kChairSeat[1]+.002f,.025f),
                      "render detail preserves the original gameplay contact and route support");
            }
        }
        check(world.indices.size()==before.indices.size()+(
                  horde::scene::kBellwetherSolidTriangles-
                  horde::gameplay::bellwether::kBellwetherTownPropContactProxyTriangles+
                  horde::gameplay::bellwether::kBellwetherTownPropVisualOnlyTriangles+
                  horde::scene::kBellwetherGroundTriangles)*3,
            "the complete bounded town and tavern geometry is rendered");
        using namespace horde::gameplay::bellwether;
        std::size_t visualOnlyTownProps=0;
        for(const auto& span:kBellwetherTownPropVisualOnlyMaterialSpans)visualOnlyTownProps+=span.triangles;
        const auto pailIronContact=std::find_if(kBellwetherTownPropContactProxyMaterialSpans.begin(),
            kBellwetherTownPropContactProxyMaterialSpans.end(),[](const auto& span) {
                return span.material=="HordeHearthChar";
            });
        check(visualOnlyTownProps==kBellwetherTownPropVisualOnlyTriangles &&
              kBellwetherTownPropContactProxyTriangles==4164u &&
              pailIronContact!=kBellwetherTownPropContactProxyMaterialSpans.end() &&
              pailIronContact->triangles==428u && kStoreRoomStockTriangles==1556u &&
              kStoreRoomExtraSolid-kStoreRoomStockTriangles==328u,
              "market render-only detail uses original material tails and B07 adds its measured 328 contact triangles");
        check(kSquareWaymarkerSolidTriangles==1972u &&
              kSquareWaymarkerSignTriangles==752u && kSquareWaymarkerCaskTriangles==1100u &&
              kSquareWaymarkerLampTriangles==120u,
            "the south square fingerpost and paired cask keep their authored solid triangle budgets");
        {
            // Cross the delivery cart bed and the two wash posts at player height.
            // Starting at the centre of a closed object would miss its outside faces.
            for(const auto& mark:std::array<std::array<float,3>,3>{{
                    {85.8f,122.2f,.64f},{43.95f,114.95f,.80f},{48.5f,113.35f,.80f}}}) {
                const auto base=originalTerrain->Query(mark[0],mark[1]);
                check(base.found && !support->NonWalkableVolumeClear(
                          mark[0],mark[1]-.70f,mark[0],mark[1]+.70f,
                          base.worldY+mark[2]-.10f,base.worldY+mark[2]+.10f,.06f),
                      "the cart and household wash posts have solid contact in the rendered yard");
            }
        }
        const auto tile=std::find_if(world.materials.begin(),world.materials.end(),
            [](const auto& material){return material.name=="HordeVillageRoofTiles";});
        const auto linen=std::find_if(world.materials.begin(),world.materials.end(),
            [](const auto& material){return material.name=="HordePrivyLinen";});
        check(world.materials.size()==before.materials.size()+2 &&
              tile!=world.materials.end() && tile->deferTextureAllocation &&
              linen!=world.materials.end() && linen->textureGroup<0 && !linen->deferTextureAllocation,
              "village roofs share one tile family and market canopies use opaque untextured linen");
        check(support->NonWalkableTriangleCount()==
                  kBellwetherSolidTriangles-kBellwetherHearthDressingVisualOnlyTriangles-
                      kStoreRoomStockTriangles-kGardenInteriorDetailTriangles-kCivicFurnitureDetail+kBellwetherGlazingTriangles &&
              support->TriangleCount()==originalTerrain->TriangleCount()+kBellwetherGroundTriangles,
            "render contact preserves the authored distinction between solids and walkable surfaces");
        {
            constexpr float radius=horde::gameplay::kPlayerCollisionRadius;
            constexpr std::array<std::array<float,5>,4> spans{{
                {61.70f,71.11f,1.f,0.f,-2.13f}, {62.15f,73.63f,1.f,0.f,-2.66f},
                {63.38f,76.00f,.7f,-.7f,-3.01f}, {65.70f,77.f,0.f,1.f,-2.76f}}};
            for(const auto& [x,z,dx,dz,y]:spans) {
                check(!support->NonWalkableVolumeClear(x-dx*.5f,z-dz*.5f,x+dx*.5f,z+dz*.5f,
                          y-.08f,y+.08f,radius) &&
                      !support->NonWalkableVolumeClear(x+dx*.5f,z+dz*.5f,x-dx*.5f,z-dz*.5f,
                          y-.08f,y+.08f,radius),
                      "authored church return rail faces obstruct crossing each span in both directions");
            }
        }
        {
            using namespace horde::gameplay::traversal;
            constexpr float radius=horde::gameplay::kPlayerCollisionRadius;
            for(std::size_t station=0;station<kHouseBStations.size();++station) {
                const auto [x,z]=kHouseBStations[station];
                const auto point=support->Query(x,z);
                const auto expected=station==0?horde::gameplay::simulation::SupportSurface::Earth:
                    horde::gameplay::simulation::SupportSurface::Stone;
                if(!point.found || !point.walkable || point.surface!=expected)
                    std::cerr<<"House B support witness at "<<x<<','<<z<<" surface="
                             <<static_cast<unsigned>(point.surface)<<" expected="
                             <<static_cast<unsigned>(expected)<<'\n';
                check(point.found && point.walkable &&
                      point.surface==expected &&
                      support->NonWalkableVolumeClear(x,z,x,z,point.worldY+.12f,point.worldY+1.78f,radius),
                      "House B keeps its stone doorstep and capsule clearance from the earth lane to the room");
            }
            const auto [houseX,houseZ]=kHouseBStations.back();
            check(std::abs(support->Query(houseX,houseZ).worldY-kHouseBFloorY)<.01f &&
                  !support->NonWalkableVolumeClear(houseX,houseZ,houseX,105.f,
                      kHouseBFloorY+.12f,kHouseBFloorY+1.78f,radius),
                  "House B has a real room floor inside its original solid perimeter");
            const auto [lampX,lampY,lampZ]=kHouseBLampLight;
            const auto [approachX,approachZ]=kHouseBStations[3];
            check(!support->NonWalkableVolumeClear(lampX,lampZ,lampX,lampZ,
                      kHouseBLampFlame[1]-.147f,kHouseBLampFlame[1]-.138f,.025f) &&
                  support->NonWalkableVolumeClear(lampX,lampZ,approachX,approachZ,
                      lampY-.005f,lampY+.005f,.015f),
                  "the oil cup has solid contact and its light can reach the ramp through the open door");
            const auto [churchLampX,churchLampY,churchLampZ]=kChurchRecordStationLight;
            const auto [bookX,bookY,bookZ]=kChurchRecordStationDaybook;
            const auto [keeperX,keeperZ]=kBellwetherRecordKeeperMark;
            check(!support->NonWalkableVolumeClear(bookX,bookZ,bookX,bookZ,
                      bookY-.045f,bookY-.035f,.035f) &&
                  support->NonWalkableVolumeClear(churchLampX,churchLampZ,keeperX,keeperZ,
                      churchLampY-.006f,churchLampY+.006f,.015f),
                  "the wall ledge holds the daybook and the oil cup has a clear light path to its keeper");
            using SupportSurface=horde::gameplay::simulation::SupportSurface;
            struct GroundWitness {float x,z;SupportSurface surface;};
            constexpr std::array pathCentres{
                GroundWitness{41.f,87.9f,SupportSurface::Earth},        // Lower cart road
                GroundWitness{45.f,74.75f,SupportSurface::Earth},       // Church foot lane
                GroundWitness{61.7f,53.2f,SupportSurface::Earth},       // Wayside spur
                GroundWitness{92.8f,128.45f,SupportSurface::Earth},     // Mill cart lane
                GroundWitness{109.f,125.72f,SupportSurface::Earth},     // River fork
                GroundWitness{68.f,131.7f,SupportSurface::Earth},       // West cart lane
                GroundWitness{43.58f,131.9f,SupportSurface::Stone},     // Household garden branch
                GroundWitness{41.7f,127.95f,SupportSurface::Stone},     // Wash place
                GroundWitness{45.74f,120.3f,SupportSurface::Stone},    // East doorstep
                GroundWitness{62.1f,130.45f,SupportSurface::Earth},    // Dealer aisle
                GroundWitness{74.75f,120.f,SupportSurface::Earth},     // Service yard
                GroundWitness{88.25f,141.75f,SupportSurface::Earth},   // Smith cart lane
                GroundWitness{74.35f,136.86f,SupportSurface::Earth},   // Market passage
            };
            for(const auto witness:pathCentres) {
                const auto original=originalTerrain->Query(witness.x,witness.z);
                const auto laid=support->Query(witness.x,witness.z);
                if(!original.found || !laid.found || !laid.walkable || laid.surface!=witness.surface ||
                   std::abs((laid.worldY-original.worldY)-.018f)>=.002f)
                    std::cerr<<"Lane witness at "<<witness.x<<','<<witness.z<<" surface="
                             <<static_cast<unsigned>(laid.surface)<<" expected="
                             <<static_cast<unsigned>(witness.surface)<<" lift="
                             <<(laid.worldY-original.worldY)<<'\n';
                check(original.found && laid.found && laid.walkable &&
                    laid.surface==witness.surface && std::abs((laid.worldY-original.worldY)-.018f)<.002f,
                    "mapped lane material classification follows the fitted town ground without moving its support");
            }
            for(const auto [x,z]:std::array{BellwetherStation{63.4f,70.7f},
                                           BellwetherStation{64.3f,75.2f}}) {
                const auto contact=support->Query(x,z);
                if(!contact.found || !contact.walkable ||
                   contact.surface!=horde::gameplay::simulation::SupportSurface::Stone)
                    std::cerr<<"Church-lane witness at "<<x<<','<<z<<" surface="
                             <<static_cast<unsigned>(contact.surface)<<'\n';
                check(contact.found && contact.walkable &&
                    contact.surface==horde::gameplay::simulation::SupportSurface::Stone,
                    "the church approach retains its authored stone surface across the terrain cut");
            }
            const auto centre=kBellwetherWellCentre;
            const auto view=kBellwetherWellView;
            const auto ground=support->Query(centre[0],centre[2]);
            check(ground.found && ground.walkable && std::abs(ground.worldY-centre[1])<.03f &&
                  !support->NonWalkableVolumeClear(centre[0]-1.5f,centre[2],centre[0]+1.5f,centre[2],
                      ground.worldY+.05f,ground.worldY+1.8f,radius),
                  "the covered well joins the opaque town collision and blocks a player sweep across its footprint");
            const auto square=kBellwetherTavernRoute[kBellwetherWestJunction];
            const auto markerGround=support->Query(kSquareWaymarkerPost[0],kSquareWaymarkerPost[2]);
            check(markerGround.found && !support->NonWalkableVolumeClear(kSquareWaymarkerPost[0],kSquareWaymarkerPost[2],
                    kSquareWaymarkerPost[0],kSquareWaymarkerPost[2],
                    markerGround.worldY+.18f,markerGround.worldY+2.4f,.18f),
                  "the south square fingerpost has grounded authored contact without becoming walkable");
            for(const auto [x,z]:std::array{BellwetherStation{82.3f,131.7f},
                                           BellwetherStation{80.8f,130.5f},
                                           BellwetherStation{83.6f,133.6f}}) {
                const auto routeContact=support->Query(x,z);
                check(routeContact.found && routeContact.walkable,
                      "the decision-point route mouths remain grounded and walkable around the marker");
            }
            const auto follow=[&](BellwetherStation start, BellwetherStation target, bool requireStone=false) {
                auto point=start;
                auto contact=ChapterExteriorStepSupport(*support,point.x,point.z,radius,1.8f);
                const float length=std::hypot(target.x-point.x,target.z-point.z);
                const int steps=std::max(1,static_cast<int>(std::ceil(length/.05f)));
                for(int i=1;i<=steps && contact.grounded;++i) {
                    const float t=static_cast<float>(i)/steps;
                    const BellwetherStation next{std::lerp(start.x,target.x,t),std::lerp(start.z,target.z,t)};
                    const auto move=ResolveChapterStepMovement(*support,point.x,point.z,next.x,next.z,
                        contact.worldY,radius);
                    if(!move.accepted || (requireStone && move.support.surface!=
                        horde::gameplay::simulation::SupportSurface::Stone)) {
                        const auto ground=support->Query(next.x,next.z);
                        std::cerr<<"Bellwether route lost movement or requested stone contact from "<<start.x<<","<<start.z<<" to "<<target.x<<","<<target.z
                            <<" at "<<point.x<<","<<point.z<<" -> "<<next.x<<","<<next.z
                            <<" foot "<<contact.worldY<<" next ground "<<ground.worldY<<" walkable "<<ground.walkable<<'\n';
                        return false;
                    }
                    contact=move.support;
                    point=next;
                }
                return contact.grounded;
            };
            constexpr auto lookout=horde::gameplay::simulation::kWorldRoutePoints.back();
            for(float dx : {-.04f,0.f,.04f}) {
                for(float dz : {-.04f,0.f,.04f}) {
                    const auto legacy=ChapterExteriorSupport(originalTerrain.get(),lookout.x+dx,lookout.z+dz);
                    const auto current=ChapterExteriorSupport(support.get(),lookout.x+dx,lookout.z+dz);
                    check(legacy.grounded && current.grounded && current.surface==legacy.surface &&
                          std::abs(current.worldY-legacy.worldY)<.001f,
                          "the terrain height across the ForestEndpoint save window admits the legacy checkpoint");
                }
            }
            constexpr std::array forestArrival{
                BellwetherStation{14.10f,37.51f}, BellwetherStation{17.6f,43.1f},
                BellwetherStation{20.7f,49.0f}, BellwetherStation{22.16f,54.0f},
                BellwetherStation{21.1f,61.2f}, BellwetherStation{19.3f,68.2f},
                BellwetherStation{23.1f,73.7f}, BellwetherStation{31.3f,82.2f},
                BellwetherStation{41.f,87.9f},
            };
            check(follow({lookout.x,lookout.z},forestArrival.front()) &&
                  follow(forestArrival.front(),{lookout.x,lookout.z}),
                  "lookout dirt joins the stone road without interrupting capsule movement");
            for(std::size_t i=1;i<forestArrival.size();++i)
                check(follow(forestArrival[i-1],forestArrival[i]) &&
                      follow(forestArrival[i],forestArrival[i-1]),
                      "the mapped earth-and-stone route carries the walking capsule from the dirt join to the village in both directions");
            constexpr std::array<BellwetherStation,5> millFloor{{
                {116.85f,113.2f},{118.85f,113.2f},{122.4f,113.2f},{125.15f,112.1f},{126.8f,110.95f}}};
            for(std::size_t i=1;i<millFloor.size();++i)
                check(follow(millFloor[i-1],millFloor[i]) && follow(millFloor[i],millFloor[i-1]),
                      "the mill landing and grinding floor carry the capsule in both directions");
            constexpr std::array<BellwetherStation,6> nave{{
                {76.3f,75.2f},{76.3f,74.1f},{76.3f,73.2f},{76.3f,69.7f},{76.3f,64.5f},{76.3f,58.5f}}};
            check(follow(kBellwetherRecordKeeperApproach,nave.front()) &&
                  follow(nave.front(),kBellwetherRecordKeeperApproach),
                  "a player can cross from the record keeper to the church aisle mouth and back");
            for(std::size_t i=1;i<nave.size();++i)
                check(follow(nave[i-1],nave[i]) && follow(nave[i],nave[i-1]),
                      "the player crosses the south church door, walks the central aisle and returns outside");
            constexpr std::array<BellwetherStation,8> forgeApproach{{
                {94.66f,154.05f},{96.65f,155.2f},{97.35f,155.2f},{98.7f,155.2f},
                {100.4f,155.2f},{103.7f,155.2f},{106.f,153.2f},{110.5f,151.4f}}};
            for(std::size_t i=1;i<forgeApproach.size();++i)
                check(follow(forgeApproach[i-1],forgeApproach[i]) && follow(forgeApproach[i],forgeApproach[i-1]),
                      "the outdoor smith yard connects to the forge and back through the west entrance");
            // Enter from the market, cross the store, then return to the lane through the east loading door.
            constexpr std::array<BellwetherStation,7> storeCrossing{{
                {56.30f,145.95f},{56.30f,148.18f},{56.30f,150.10f},
                {58.20f,153.35f},{58.65f,154.20f},{62.0f,154.20f},{63.82f,154.20f}}};
            for(std::size_t i=1;i<storeCrossing.size();++i) {
                const auto a=storeCrossing[i-1],b=storeCrossing[i];
                check(follow(a,b) && follow(b,a),"market and east doors both carry the walking capsule through the store");
            }
            const auto shopFloor=support->Query(58.65f,154.20f);
            check(shopFloor.found && shopFloor.walkable && std::abs(shopFloor.worldY+11.65f)<.01f,
                  "market store has a standing-height floor at the surveyed elevation");
            constexpr std::array<BellwetherStation,6> gardenHome{{
                {47.f,120.05f},{44.6f,118.2f},{43.f,118.2f},{40.2f,118.2f},{37.f,118.2f},{34.f,118.2f}}};
            for(unsigned visit=0;visit<2;++visit) {
                for(std::size_t i=1;i<gardenHome.size();++i)
                    check(follow(gardenHome[i-1],gardenHome[i]),"the walking capsule enters the furnished garden home");
                for(std::size_t i=gardenHome.size()-1;i>0;--i)
                    check(follow(gardenHome[i],gardenHome[i-1]),"the walking capsule leaves through the same mapped doorway");
            }
            const auto homeFloor=support->Query(37.f,118.2f);
            check(homeFloor.found && homeFloor.walkable && std::abs(homeFloor.worldY-kGardenInteriorThreshold[1])<.01f,
                  "garden home admits the surveyed standing floor inside the doorway");
            for (std::size_t i=1;i<kHouseBStations.size();++i) {
                const auto& a=kHouseBStations[i-1];
                const auto& b=kHouseBStations[i];
                check(follow({a[0],a[1]},{b[0],b[1]}) && follow({b[0],b[1]},{a[0],a[1]}),
                      "the walking capsule clears each segment from the lower road into House B and back");
            }
            const auto [doorX,doorZ]=kHouseBEastDoorXZ;
            for (float offset : {-.48f,.48f}) {
                const BellwetherStation ramp{doorX+1.7f,doorZ+offset};
                const BellwetherStation room{doorX-.75f,doorZ+offset};
                check(follow(ramp,room) && follow(room,ramp),
                      "an off-centre capsule crosses the House B threshold in both directions");
            }
            const auto clearFrontage=[&](BellwetherStation from, BellwetherStation to, float y) {
                return support->NonWalkableVolumeClear(from.x,from.z,to.x,to.z,y-.02f,y+.02f,.025f);
            };
            // Look across the yard from inside B01, then back through the far
            // end of the open bay. The wall still carries its head and sill.
            check(clearFrontage({90.93f,117.95f},{90.93f,119.72f},-6.60f) &&
                  clearFrontage({93.58f,119.72f},{93.58f,117.95f},-6.60f) &&
                  !clearFrontage({90.04f,118.30f},{90.04f,119.72f},-6.60f) &&
                  !clearFrontage({92.30f,118.35f},{92.30f,119.72f},-7.98f) &&
                  !clearFrontage({92.30f,118.35f},{92.30f,119.72f},-5.58f),
                  "the taproom bay opens through both masonry faces above its table and below its lintel");
            check(clearFrontage({35.55f,89.8f},{35.55f,91.f},-4.56f) &&
                  !clearFrontage({33.75f,89.8f},{33.75f,91.f},-4.56f),
                  "the B04 north window opens through both stone faces with a solid adjacent wall");
            check(clearFrontage({39.70f,99.77f},{38.63f,99.77f},-5.47f) &&
                  !clearFrontage({39.70f,101.30f},{38.63f,101.30f},-5.47f),
                  "the B04 ledger window opens directly into the sorting room without removing the adjacent masonry");
            check(clearFrontage({43.62f,121.79f},{42.91f,121.79f},-8.52f) &&
                  !clearFrontage({42.91f,121.79f},{42.55f,121.79f},-8.52f) &&
                  clearFrontage({43.62f,114.60f},{43.15f,114.60f},-8.52f) &&
                  !clearFrontage({43.15f,114.60f},{42.90f,114.60f},-8.52f),
                  "the two B03 domestic openings have visible depth and remain bounded by their back and shutters");
            const auto [washFlameX,washFlameY,washFlameZ]=kGardenWashLampFlame;
            const auto [washLightX,washLightY,washLightZ]=kGardenWashLampLight;
            check(!support->NonWalkableVolumeClear(washFlameX,washFlameZ,washFlameX,washFlameZ,
                      washFlameY-.010f,washFlameY-.005f,.009f) &&
                  support->NonWalkableVolumeClear(washFlameX,washFlameZ,washLightX,washLightZ,
                      washFlameY+.009f,washLightY+.015f,.009f) &&
                  clearFrontage({washLightX,washLightZ},{45.55f,washLightZ},washLightY),
                  "the wash shelf wick has solid contact and an open flame and light path beneath its rain hood");
            check(follow({44.32f,121.32f},{44.32f,122.85f}) &&
                  follow({44.32f,122.85f},{44.32f,121.32f}),
                  "the full player capsule clears the wash shelf and its lamp in both directions");
            for (float offset : {0.f,.35f}) {
                const BellwetherStation churchLane{69.6f,75.28f+offset};
                const BellwetherStation yardTurn{73.65f,75.35f+offset};
                check(follow(churchLane,yardTurn) && follow(yardTurn,churchLane),
                      "the keeper's wall furniture clears the full walking capsule in the church and graveyard lane");
            }
            check(follow(square,{view[0],view[1]}) && follow({view[0],view[1]},square),
                  "the validated south well view is reachable from the square and back along grounded collision support");
            const BellwetherStation apronView{horde::gameplay::bellwether::kWellApronView[0],
                                               horde::gameplay::bellwether::kWellApronView[1]};
            const BellwetherStation fetching{horde::gameplay::bellwether::kWellApronFetching[0],
                                              horde::gameplay::bellwether::kWellApronFetching[1]};
            const BellwetherStation rampLane{80.8f,130.5f};
            const auto viewContact=support->Query(view[0],view[1]);
            const auto fetchingContact=support->Query(fetching.x,fetching.z);
            const auto terrainAtFetching=originalTerrain->Query(fetching.x,fetching.z);
            if(fetchingContact.found && fetchingContact.surface!=SupportSurface::Stone)
                std::cerr<<"Well fetching support surface="<<static_cast<unsigned>(fetchingContact.surface)<<'\n';
            check(viewContact.found && viewContact.walkable &&
                  fetchingContact.found && fetchingContact.walkable && fetchingContact.surface==
                      horde::gameplay::simulation::SupportSurface::Stone && terrainAtFetching.found &&
                  std::abs(fetchingContact.worldY-terrainAtFetching.worldY)<.025f &&
                  support->NonWalkableVolumeClear(fetching.x,fetching.z,fetching.x,fetching.z,
                      fetchingContact.worldY+.03f,fetchingContact.worldY+1.8f,radius),
                  "the lane camera mark and fetching stance have grounded stone contact and capsule clearance");
            check(follow(apronView,fetching) && follow(fetching,apronView) &&
                  follow(square,apronView) && follow(apronView,square) &&
                  follow(apronView,rampLane) && follow(rampLane,apronView),
                  "a grounded player can walk from the lane view to the pail, back, and toward the ramp toe");
            // These first-visit stances were recorded between the old table and the well.
            // Leave the fetching aisle facing the market, then turn toward the foot of the ramp.
            constexpr BellwetherStation waterAisleExit{78.45f,129.55f};
            for(const BellwetherStation stance:std::array{BellwetherStation{78.4511f,127.5896f},
                                                          BellwetherStation{78.6105f,127.5663f}}) {
                check(follow(stance,waterAisleExit) && follow(waterAisleExit,stance),
                      "the visitor can turn out of the fetching aisle without lining up with a narrow gap");
            }
            check(follow(waterAisleExit,rampLane) && follow(rampLane,waterAisleExit),
                  "the fetching aisle joins the market-side approach to the tavern ramp");
            const BellwetherStation marketWest{71.f,134.85f}, marketEast{76.15f,135.15f};
            check(follow(marketWest,marketEast) && follow(marketEast,marketWest),
                  "both market pitches open onto a continuous pedestrian apron");
            const auto marketPaving=support->Query(71.47f,134.84f);
            check(marketPaving.found && marketPaving.walkable && marketPaving.surface==
                      horde::gameplay::simulation::SupportSurface::Stone,
                  "the market apron paving supplies actual walkable stone contact");
            const auto& storePath=horde::gameplay::bellwether::kWorkingSquareStorePath;
            check(follow({storePath.front()[0],131.7f},{storePath.front()[0],storePath.front()[1]}),
                  "the store lane opens directly from the public lane beside the square");
            for(std::size_t station=1;station<storePath.size();++station) {
                const auto& a=storePath[station-1];
                const auto& b=storePath[station];
                check(follow({a[0],a[1]},{b[0],b[1]}) && follow({b[0],b[1]},{a[0],a[1]}),
                      "the store lane stays clear in both directions beside the market wall and loading gear");
            }
            const auto barrelGround=support->Query(65.15f,150.86f);
            check(barrelGround.found &&
                  !support->NonWalkableVolumeClear(65.70f,150.86f,65.15f,150.86f,
                      barrelGround.worldY+.27f,barrelGround.worldY+.75f,radius),
                  "the loaded cask uses the visible barrel faces for contact");
            const auto& storeFlame=horde::gameplay::bellwether::kWorkingSquareStoreFlame;
            const auto& storeLight=horde::gameplay::bellwether::kWorkingSquareStoreLight;
            check(support->NonWalkableVolumeClear(storeFlame[0],storeFlame[2],storeLight[0],storeLight[2],
                      storeFlame[1]-.008f,storeLight[1]+.008f,.012f) &&
                  support->NonWalkableVolumeClear(storeLight[0],storeLight[2],65.45f,151.62f,
                      storeLight[1]-.018f,storeLight[1]+.018f,.012f),
                  "the sheltered store flame and light have a clear opening toward the casks");
            const auto& lampFlame=horde::gameplay::bellwether::kWorkingSquareLampFlame;
            const auto& lampLight=horde::gameplay::bellwether::kWorkingSquareLampLight;
            check(support->NonWalkableVolumeClear(lampFlame[0],lampFlame[2],lampLight[0],lampLight[2],
                      lampFlame[1]-.01f,lampLight[1]+.01f,.014f),
                  "the market flame and light sample sit clear of the cup and its timber bracket");
            const auto marketWall=support->Query(72.f,141.f);
            check(marketWall.found &&
                  !support->NonWalkableVolumeClear(72.f,140.50f,72.f,141.50f,
                      marketWall.worldY+.16f,marketWall.worldY+1.8f,radius),
                  "the low market wall stops a grounded capsule crossing the yard boundary");
            constexpr std::array marketPassage{
                BellwetherStation{75.2f,131.7f}, BellwetherStation{74.50f,133.4f},
                BellwetherStation{74.40f,135.15f}, BellwetherStation{74.35f,136.86f},
                BellwetherStation{74.45f,139.10f}, BellwetherStation{74.63f,141.15f},
                BellwetherStation{74.65f,143.15f},
            };
            for(std::size_t i=1;i<marketPassage.size();++i)
                check(follow(marketPassage[i-1],marketPassage[i]) &&
                      follow(marketPassage[i],marketPassage[i-1]),
                      "the worn lane clears the market stalls and passes through the actual wall opening in both directions");
            const BellwetherStation supplyTurn{87.32f,138.05f}, supplyBend{92.5f,137.74f},
                                    supplyYard{94.7f,138.17f};
            check(follow(supplyTurn,supplyBend) && follow(supplyBend,supplyYard) &&
                  follow(supplyYard,supplyBend) && follow(supplyBend,supplyTurn),
                  "the smith lane spur remains grounded and clear in both directions");
            for (float side : {-1.f,1.f}) {
                const BellwetherStation foot{82.3f+side*.85f,131.7f};
                const BellwetherStation landing{82.3f+side*.85f,120.4f};
                const BellwetherStation door{82.3f+side*.62f,119.2f};
                check(follow(foot,landing) && follow(landing,door) &&
                      follow(door,landing) && follow(landing,foot),
                      "both sides of the dressed tavern approach remain walkable in both directions");
            }
            const auto ramp=support->Query(83.15f,125.2f);
            check(ramp.found && ramp.walkable &&
                  !support->NonWalkableVolumeClear(83.15f,125.2f,83.85f,125.2f,
                      ramp.worldY+.85f,ramp.worldY+.90f,.025f) &&
                  support->NonWalkableVolumeClear(83.15f,125.2f,83.85f,125.2f,
                      ramp.worldY+1.18f,ramp.worldY+1.23f,.025f),
                  "the sloping handrail has solid contact at hand height and open sight above");
            const auto& porchLight=kSquarePorchLampLight;
            check(support->NonWalkableVolumeClear(porchLight[0],porchLight[2],84.66f,120.44f,
                        porchLight[1]-.02f,porchLight[1],.014f),
                  "the suspended lamp has a clear path to the tankard relief");
            const auto& garden=kBellwetherGardenApproach;
            const auto stall=kBellwetherWestApproach[1];
            const auto westLane=kBellwetherWestApproach.front();
            for(float side : {-1.f,1.f}) {
                const BellwetherStation entry{westLane.x,westLane.z+side*.6f};
                const BellwetherStation cartSide{65.12f,westLane.z+side*.6f};
                // The stall's corner pier stands beside the turn into the south opening.
                const BellwetherStation corner{63.65f,stall.z+side*.38f};
                const BellwetherStation turn{stall.x,stall.z+side*.38f};
                check(follow(entry,cartSide) && follow(cartSide,corner) && follow(corner,turn) &&
                      follow(turn,corner) && follow(corner,cartSide) && follow(cartSide,entry),
                      "both shoulders pass the handcart and round the corner pier in both directions");
            }
            const auto cartGround=support->Query(65.12f,129.36f);
            check(cartGround.found && !support->NonWalkableVolumeClear(65.12f,130.65f,65.12f,129.36f,
                    cartGround.worldY+.1f,cartGround.worldY+1.35f,radius),
                  "the cart has physical contact at the loading bay");
            check(follow(stall,kBellwetherRelicDealerApproach) && follow(kBellwetherRelicDealerApproach,stall),
                  "the dealer's counter and the west through-lane remain connected");
            check(follow(stall,garden[0]) && follow(garden[0],garden[1]) && follow(garden[1],garden.back()) &&
                  follow(garden.back(),kBellwetherGardenView) && follow(kBellwetherGardenView,garden.back()) &&
                  follow(garden.back(),kBellwetherGardenAisle) && follow(kBellwetherGardenAisle,garden.back()) &&
                  follow(garden.back(),garden[1]) && follow(garden[1],garden[0]) && follow(garden[0],stall),
                  "the west stall connects to the dry garden aisle and view without crossing the raised beds");
            check(follow(garden[1],kGardenHouseCorner) && follow(kGardenHouseCorner,kGardenHouseWashView) &&
                  follow(kGardenHouseWashView,kGardenHouseCorner) && follow(kGardenHouseCorner,kGardenHouseDoorView) &&
                  follow(kGardenHouseDoorView,kGardenHouseCorner) && follow(kGardenHouseCorner,garden[1]),
                  "a grounded player can visit both cottage frontages and return around the grate");
            check(follow(kGardenHouseWashView,{35.2f,127.15f}) && follow({35.2f,127.15f},{34.85f,125.78f}) &&
                  follow({34.85f,125.78f},{35.2f,127.15f}) && follow({35.2f,127.15f},kGardenHouseWashView) &&
                  follow({45.74f,120.3f},{45.63f,119.05f}) && follow({45.63f,119.05f},{45.18f,118.42f}) &&
                  follow({45.18f,118.42f},{45.63f,119.05f}) && follow({45.63f,119.05f},{45.74f,120.3f}),
                  "the domestic paths reach the washing bench and the foot of the stone steps in both directions");
            constexpr auto& windowFlame=horde::gameplay::bellwether::kGardenHouseWindowFlame;
            constexpr auto& windowLight=horde::gameplay::bellwether::kGardenHouseWindowLight;
            check(support->NonWalkableVolumeClear(windowFlame[0],125.1f,windowFlame[0],123.55f,
                      windowFlame[1]+.025f,windowFlame[1]+.045f,.008f),
                  "the garden-facing aperture and shallow pocket admit a clear sightline to the wick");
            check(!support->NonWalkableVolumeClear(windowFlame[0],123.55f,windowFlame[0],123.34f,
                      windowFlame[1]-.035f,windowFlame[1]+.035f,.012f),
                  "the opaque inner cheek bounds the window pocket behind the lamp");
            check(!support->NonWalkableVolumeClear(39.40f,125.1f,39.40f,124.55f,-8.80f,-8.76f,.012f) &&
                  support->NonWalkableVolumeClear(40.00f,125.1f,40.00f,123.55f,-8.80f,-8.76f,.012f),
                  "the open shutter occupies one edge while leaving the other half of the aperture clear");
            check(std::abs(windowFlame[1]-(-9.1585254f))<.002f &&
                  std::abs((windowFlame[1]-.25f)-(-9.4085254f))<.003f &&
                  std::abs(windowLight[1]-windowFlame[1]-.09f)<.002f &&
                  std::abs(windowLight[0]-windowFlame[0])<.04f &&
                  std::abs(windowLight[2]-windowFlame[2])<.05f &&
                  !support->NonWalkableVolumeClear(windowFlame[0],windowFlame[2],windowFlame[0],windowFlame[2],
                      windowFlame[1]-.006f,windowFlame[1]+.006f,.003f) &&
                  support->NonWalkableVolumeClear(windowLight[0],windowLight[2],windowLight[0],windowLight[2],
                      windowLight[1]-.015f,windowLight[1]+.015f,.012f),
                  "the wick tip contacts the flame anchor and the light point retains local clearance");
            constexpr float pocketSillY=-9.4085254f;
            constexpr float rayStartZ=125.1f,rayEndZ=123.8f;
            const float rayStartY=pocketSillY+.40f,rayEndY=pocketSillY-.15f;
            const float sillT=(rayStartY-pocketSillY)/(rayStartY-rayEndY);
            const float sillZ=std::lerp(rayStartZ,rayEndZ,sillT);
            bool clearToSill=true;
            const auto rayPoint=[&](float t) {
                return std::array{std::lerp(rayStartY,rayEndY,t),std::lerp(rayStartZ,rayEndZ,t)};
            };
            const float clearEnd=sillT-.025f;
            for(int step=0;step<32;++step) {
                const float t0=clearEnd*float(step)/32.f,t1=clearEnd*float(step+1)/32.f;
                const auto a=rayPoint(t0),b=rayPoint(t1);
                clearToSill=clearToSill && support->NonWalkableVolumeClear(40.12f,a[1],40.12f,b[1],
                    std::min(a[0],b[0])-.002f,std::max(a[0],b[0])+.002f,.003f);
            }
            const auto beforeSill=rayPoint(sillT-.012f),afterSill=rayPoint(sillT+.012f);
            const bool sillStopsRay=!support->NonWalkableVolumeClear(40.12f,beforeSill[1],40.12f,afterSill[1],
                std::min(beforeSill[0],afterSill[0])-.002f,
                std::max(beforeSill[0],afterSill[0])+.002f,.003f);
            check(clearToSill && sillStopsRay && sillZ<124.2f-.02f && sillZ>123.44f+.02f &&
                  std::abs(windowFlame[0]-40.12f)<.35f,
                  "an angled ray enters above the sill and first meets the full pocket floor between the wall and back");
            // At the mapped height the east stone jamb stands proud of the wall.
            // Its old position ahead of the solid north wall is clear.
            check(!support->NonWalkableVolumeClear(43.42f,116.7f,43.42f,117.5f,-9.28f,-9.22f,.025f) &&
                   support->NonWalkableVolumeClear(33.8f,112.065f,34.65f,112.065f,-9.28f,-9.22f,.025f),
                  "House A's original surround belongs to the mapped east entrance only");
            constexpr auto gardenCentre=kBellwetherGardenCentre;
            const auto gardenGround=support->Query(gardenCentre[0],gardenCentre[1]);
            check(gardenGround.found && gardenGround.walkable &&
                  !support->NonWalkableVolumeClear(gardenCentre[0],gardenCentre[1],gardenCentre[0],gardenCentre[1]+1.f,
                      gardenGround.worldY+.04f,gardenGround.worldY+1.8f,radius) &&
                  !support->NonWalkableVolumeClear(gardenCentre[0],gardenCentre[1],gardenCentre[0],gardenCentre[1]-1.f,
                      gardenGround.worldY+.04f,gardenGround.worldY+1.8f,radius),
                  "both timber bed edges remain solid on either side of the garden aisle");
            constexpr auto& stock=kBellwetherStockApproach;
            check(follow(garden.back(),stock[0]) && follow(stock[0],stock[1]) && follow(stock[1],stock.back()) &&
                  follow(stock.back(),kBellwetherStockRoostWitness) && follow(kBellwetherStockRoostWitness,stock.back()) &&
                  follow(stock.back(),stock[1]) && follow(stock[1],stock[0]) && follow(stock[0],garden.back()),
                  "the domestic animals have a separate dry viewing path from the kitchen plots");
            constexpr auto viewOfStock=stock.back();
            const auto stockGround=support->Query(viewOfStock.x,viewOfStock.z);
            check(stockGround.found && stockGround.walkable &&
                  !support->NonWalkableVolumeClear(viewOfStock.x,viewOfStock.z,33.95f,142.76f,
                      stockGround.worldY+.055f,stockGround.worldY+1.8f,radius),
                  "the closed stock gate prevents the player from walking into the settled animals");
            constexpr auto grate=kBellwetherGardenGrateApproach;
            constexpr auto grateListen=kBellwetherGrateListenPoint;
            constexpr auto grateMouth=kBellwetherGrateMouth;
            const auto grateGround=support->Query(grate.x,grate.z);
            check(follow(garden.back(),grate) && follow(grate,garden.back()) &&
                  support->NonWalkableVolumeClear(grate.x,grate.z,grateListen[0],grateListen[2],
                      grateListen[1]-.025f,grateListen[1]+.025f,.025f) &&
                  grateGround.found && !support->NonWalkableVolumeClear(grate.x,grate.z,
                      grateMouth[0],grateMouth[2],grateGround.worldY+.06f,grateGround.worldY+1.8f,radius),
                  "the dry west lane reaches the locked grate while its stone lip blocks entry");
            const auto& yard=kBellwetherServiceYardApproach;
            const auto branch=kBellwetherWestApproach.front();
            check(follow(branch,yard[0]) && follow(yard[0],yard[1]) && follow(yard[1],yard.back()) &&
                  follow(yard.back(),kBellwetherServiceYardView) && follow(kBellwetherServiceYardView,yard[1]) &&
                  follow(yard[1],yard[0]) && follow(yard[0],branch),
                  "the service yard is accessible from the west lane and stays off the tavern ramp");
            const auto& listen=kBellwetherPrivyListenPoint;
            const auto& mouth=kBellwetherPrivyMouth;
            check(support->NonWalkableVolumeClear(yard.back().x,yard.back().z,listen[0],listen[2],
                      listen[1]-.025f,listen[1]+.025f,.025f) &&
                  !support->NonWalkableVolumeClear(listen[0],listen[2],mouth[0],mouth[2],
                      mouth[1]-.025f,mouth[1]+.025f,.025f),
                  "the listener can approach the door while the solid leaf conceals the occupant");
            for(const auto& rag:{kPrivyRagBasket,kPrivyRagShelf}) {
                check(follow(yard[1],yard.back()) && std::hypot(yard.back().x-rag[0],yard.back().z-rag[2])<2.f &&
                      support->NonWalkableVolumeClear(yard.back().x,yard.back().z,rag[0],rag[2],
                          rag[1]+.07f,rag[1]+.11f,.025f),
                      "a grounded visitor can reach the cloth above both the basket and the door shelf");
            }
            const auto smithStation=[](const auto& point) { return BellwetherStation{point[0],point[1]}; };
            const auto& smith=kBellwetherSmithApproachXZ;
            bool smithRoundTrip=follow(square,smithStation(smith.front())) &&
                follow(smithStation(smith.front()),square);
            for(std::size_t i=1;i<smith.size();++i) {
                const auto before=smithStation(smith[i-1]), after=smithStation(smith[i]);
                smithRoundTrip=smithRoundTrip && follow(before,after) && follow(after,before);
            }
            const auto covered=smithStation(smith.back());
            const auto& door=kBellwetherSmithDoorApproachXZ;
            const auto turn=smithStation(door.front()), step=smithStation(door.back());
            check(smithRoundTrip && follow(covered,turn) && follow(turn,step) &&
                  follow(step,turn) && follow(turn,covered),
                  "the square, open smith yard and west door approach stay connected over grounded support");
            const auto roadNorth=BellwetherMapStation(9.f,-18.f), roadSouth=BellwetherMapStation(18.f,-37.f);
            check(follow(roadNorth,roadSouth) && follow(roadSouth,roadNorth),
                  "the mapped southeast road remains walkable past the smith yard in both directions");
            using horde::gameplay::effects::SelectBellwetherExteriorLamp;
            const auto& wick=kBellwetherSmithLampLight;
            check(SelectBellwetherExteriorLamp(wick[0],wick[2])==4 &&
                  SelectBellwetherExteriorLamp(square.x,square.z)==7 &&
                  SelectBellwetherExteriorLamp(kRelicStallLampLight[0],kRelicStallLampLight[2])==3,
                  "the smith, tavern porch and west stall each light their own approach");
            const auto anvil=smithStation(kBellwetherSmithAnvilXZ);
            const auto floor=support->Query(anvil.x,anvil.z);
            check(floor.found && floor.walkable &&
                  !support->NonWalkableVolumeClear(anvil.x-1.f,anvil.z,anvil.x+1.f,anvil.z,
                      floor.worldY+.08f,floor.worldY+1.8f,radius),
                  "the anvil and its stump are solid above the walkable hardstand");
            const auto& graveyard=kBellwetherGraveyardApproach;
            const auto church=kBellwetherChurchApproach.back();
            bool graveyardRoundTrip=follow(church,graveyard.front()) && follow(graveyard.front(),church);
            for(std::size_t i=1;i<graveyard.size();++i) {
                if(follow(graveyard[i-1],graveyard[i]) && follow(graveyard[i],graveyard[i-1]))continue;
                std::cerr<<"Graveyard path blocked between stations "<<i-1<<" and "<<i<<'\n';
                graveyardRoundTrip=false;
            }
            check(graveyardRoundTrip,
                  "the original church service connects to the last grave row and back through the dry south entrance");
            const auto wallGround=support->Query(98.2f,71.25f);
            check(wallGround.found && !support->NonWalkableVolumeClear(98.2f,72.2f,98.2f,70.3f,
                      wallGround.worldY+.08f,wallGround.worldY+.85f,radius),
                  "the dry-stone boundary blocks a player sweep alongside the open gate");
            for(const auto& marker:kBellwetherGraveyardMarkers) {
                const auto ground=support->Query(marker[0],marker[1]);
                check(ground.found && ground.walkable &&
                      !support->NonWalkableVolumeClear(marker[0]-.54f,marker[1],marker[0]+.54f,marker[1],
                          ground.worldY+.04f,ground.worldY+.80f,radius),
                      "each original marker has contact on the authored terrain");
            }
        }
        {
            using namespace horde::gameplay::traversal;
            const auto& cache=kRoadSilverCacheReach;
            const auto& approach=kRoadSilverCacheApproach;
            const auto fork=kBellwetherTavernRoute[kBellwetherChurchJunction];
            const auto nextRoad=kBellwetherTavernRoute[kBellwetherChurchJunction+1];
            const auto church=kBellwetherNorthApproach[1];
            const float floor=cache[1]-.64f;
            constexpr float radius=horde::gameplay::kPlayerCollisionRadius;
            check(support->NonWalkableVolumeClear(approach[0],approach[1],cache[0],cache[2],
                      cache[1]-.025f,cache[1]+.025f,.025f),
                "the road cache has a clear reach mark above the lid");
            check(!support->NonWalkableVolumeClear(approach[0],approach[1],cache[0],cache[2],
                      floor+.21f,floor+.47f,radius),
                "the box blocks movement through its solid side");
            constexpr float stepMetres=.05f;
            const auto walkPolyline=[&](const auto& points,const char* routeName,const bool reportReadout=false,
                    const horde::gameplay::simulation::PlayerSupportResolution* initialSupport=nullptr,
                    horde::gameplay::simulation::PlayerSupportResolution* finalSupport=nullptr) {
                if(points.size()<2)return false;
                auto last=points.front();
                auto contact=initialSupport?*initialSupport:
                    ChapterExteriorStepSupport(*support,last.x,last.z,radius,1.78f);
                if(!contact.grounded) {
                    std::cerr<<"Church return blocked at start route="<<routeName<<" x="<<last.x
                             <<" z="<<last.z<<" footY="<<contact.worldY<<'\n';
                    return false;
                }
                const float startFootY=contact.worldY;
                float minFootY=startFootY,maxFootY=startFootY;
                std::size_t acceptedSteps=0;
                for(std::size_t leg=1;leg<points.size();++leg) {
                    const auto start=last;
                    const auto end=points[leg];
                    const int steps=static_cast<int>(std::ceil(std::hypot(end.x-start.x,end.z-start.z)/stepMetres));
                    for(int sample=1;sample<=steps;++sample) {
                        const float t=static_cast<float>(sample)/steps;
                        const BellwetherStation next{std::lerp(start.x,end.x,t),std::lerp(start.z,end.z,t)};
                        const float previousFootY=contact.worldY;
                        const auto movement=ResolveChapterStepMovement(*support,last.x,last.z,next.x,next.z,
                            previousFootY,radius,1.78f);
                        if(!movement.accepted) {
                            const auto startGround=ChapterExteriorSupport(support.get(),last.x,last.z);
                            const auto targetGround=ChapterExteriorSupport(support.get(),next.x,next.z);
                            const auto targetStep=ChapterExteriorStepSupport(*support,next.x,next.z,radius,1.78f);
                            std::cerr<<"Church return blocked route="<<routeName<<" leg="<<leg-1
                                <<" sample="<<sample<<'/'<<steps<<" from=("<<last.x<<','<<last.z<<')'
                                <<" to=("<<next.x<<','<<next.z<<") previousFootY="<<previousFootY
                                <<" startGroundY="<<startGround.worldY<<" targetGroundY="<<targetGround.worldY
                                <<" targetStepY="<<targetStep.worldY<<'\n';
                            return false;
                        }
                        contact=movement.support;
                        minFootY=std::min(minFootY,contact.worldY);
                        maxFootY=std::max(maxFootY,contact.worldY);
                        ++acceptedSteps;
                        last=next;
                    }
                }
                if(finalSupport)*finalSupport=contact;
                if(reportReadout)
                    std::cout<<"Church route readout route="<<routeName<<" samples="<<acceptedSteps
                             <<" startY="<<startFootY<<" footY=["<<minFootY<<','<<maxFootY<<"] endY="<<contact.worldY<<'\n';
                return contact.grounded;
            };
            const auto walkFixedHeading=[&](BellwetherStation start,const char* routeName,bool stepMotor,
                                             BellwetherStation* reached=nullptr) {
                constexpr float southYaw=3.09763f; // Windows mouse input at the photographed stop
                constexpr float speed=horde::gameplay::simulation::ProductionGameSimulationConfig().movementSpeedMetresPerSecond;
                constexpr float tickSeconds=1.f/60.f;
                const float dx=std::sin(southYaw)*speed*tickSeconds;
                const float dz=-std::cos(southYaw)*speed*tickSeconds;
                auto point=start;
                auto contact=ChapterExteriorStepSupport(*support,point.x,point.z,radius,1.8f);
                if(!contact.grounded)return false;
                const int ticks=static_cast<int>(std::ceil((75.2f-start.z)/dz));
                for(int tick=1;tick<=ticks;++tick) {
                    const BellwetherStation next{point.x+dx,point.z+dz};
                    const auto ground=ChapterExteriorSupport(support.get(),next.x,next.z);
                    bool accepted=false;
                    if(stepMotor) {
                        const auto movement=ResolveChapterStepMovement(*support,point.x,point.z,next.x,next.z,
                            contact.worldY,radius,1.8f);
                        accepted=movement.accepted;
                        if(accepted)contact=movement.support;
                    } else {
                        accepted=ground.grounded &&
                            std::abs(ground.worldY-contact.worldY)<=horde::gameplay::simulation::kWorldRouteMaximumStep &&
                            ChapterExteriorMovementClear(*support,point.x,point.z,next.x,next.z,contact.worldY,radius);
                        if(accepted)contact=ground;
                    }
                    if(!accepted) {
                        std::cerr<<"Keeper approach MOVE blocked route="<<routeName<<" mode="
                            <<(stepMotor?"step":"ordinary")<<" tick="<<tick<<" from=("<<point.x<<','<<point.z
                            <<") to=("<<next.x<<','<<next.z<<") groundFound="<<ground.grounded
                            <<" groundY="<<ground.worldY<<" footY="<<contact.worldY<<'\n';
                        return false;
                    }
                    point=next;
                }
                std::cout<<"Keeper approach MOVE readout route="<<routeName<<" mode="
                    <<(stepMotor?"step":"ordinary")<<" ticks="<<ticks<<" end=("<<point.x<<','<<point.z
                    <<") footY="<<contact.worldY<<'\n';
                if(reached)*reached=point;
                return true;
            };
            for(const auto& [routeName,start]:std::array{
                    std::pair{"west-ramp-bound",BellwetherStation{64.008f,66.910f}},
                    std::pair{"east-ramp-bound",BellwetherStation{64.077f,66.930f}}}) {
                BellwetherStation reached{};
                check(walkFixedHeading(start,routeName,false),
                      "both measured ramp bounds admit the fixed-heading walking capsule to the church bend");
                const bool entered=walkFixedHeading(start,routeName,true,&reached);
                check(entered,
                      "both measured ramp bounds admit the fixed-heading step motor to the church bend");
                const std::array finalEntry{reached,kBellwetherRecordKeeperApproach};
                check(entered && walkPolyline(finalEntry,routeName) &&
                      walkPolyline(std::array{finalEntry[1],finalEntry[0]},routeName),
                      "each southbound verge walk connects around the church bend to the writing ledge and back");
            }
            const auto keeperWallGround=support->Query(67.036f,72.328f);
            check(keeperWallGround.found &&
                  !support->NonWalkableVolumeClear(66.5f,72.328f,67.5f,72.328f,
                      keeperWallGround.worldY+.05f,keeperWallGround.worldY+1.8f,radius),
                  "the church wall at the keeper lane remains solid across the player sweep");
            const auto clearFork=[&](BellwetherStation start,BellwetherStation end) {
                const std::array points{start,end};
                return walkPolyline(points,"straight-two-point");
            };
            check(clearFork(fork,nextRoad) && clearFork(nextRoad,fork),"the tavern branch clears in both directions");
            check(clearFork(fork,church) && clearFork(church,fork),"the church branch clears in both directions");
            const BellwetherStation cacheMark{approach[0],approach[1]};
            check(clearFork(fork,cacheMark) && clearFork(cacheMark,fork),"the road cache is reachable beside the sign");
            // The 24 November phone walk departed just off the centre of the junction.
            const BellwetherStation phoneStart{31.85f,82.51f};
            check(clearFork(phoneStart,church) && clearFork(church,phoneStart),
                  "the off-centre phone approach clears the church fingerboard in both directions");
            const float run=std::hypot(church.x-fork.x,church.z-fork.z);
            const BellwetherStation side{(fork.z-church.z)/run,(church.x-fork.x)/run};
            for(float sign : {-1.f,1.f}) {
                // The paved half-width grows from .65 m to .95 m along this leg.
                const BellwetherStation entry{fork.x+side.x*.4f*sign,fork.z+side.z*.4f*sign};
                const BellwetherStation exit{church.x+side.x*.65f*sign,church.z+side.z*.65f*sign};
                check(clearFork(entry,exit) && clearFork(exit,entry),
                      "both shoulders of the paved church lane clear in both directions");
            }

            // The shrine return uses the church-side leg and final frontage,
            // not the distant tavern sign fork covered by clearFork above.
            const BellwetherStation shrineFork=kBellwetherNorthApproach.back();
            const BellwetherStation bend=kBellwetherChurchApproach.front();
            const BellwetherStation keeperApproach=kBellwetherRecordKeeperApproach;
            // Match the final town's rounded_route corner formula at the
            // shrine fork and southwest bend before walking its centerline.
            const auto roundedCorner=[](BellwetherStation a,BellwetherStation b,BellwetherStation c) {
                const float before=std::min(.22f,1.6f/std::hypot(a.x-b.x,a.z-b.z));
                const float after=std::min(.22f,1.6f/std::hypot(c.x-b.x,c.z-b.z));
                const BellwetherStation start{b.x+before*(a.x-b.x),b.z+before*(a.z-b.z)};
                const BellwetherStation end{b.x+after*(c.x-b.x),b.z+after*(c.z-b.z)};
                const BellwetherStation middle{(start.x+2*b.x+end.x)*.25f,
                    (start.z+2*b.z+end.z)*.25f};
                return std::array{start,middle,end};
            };
            const auto previous=kBellwetherNorthApproach[kBellwetherNorthApproach.size()-2];
            const auto churchLaneEnd=kBellwetherGraveyardApproach.front();
            const auto forkCurve=roundedCorner(previous,shrineFork,bend);
            const auto bendCurve=roundedCorner(shrineFork,bend,churchLaneEnd);
            const std::vector<BellwetherStation> churchLaneReturn{
                shrineFork,forkCurve[1],forkCurve[2],bendCurve[0],bendCurve[1],bendCurve[2],keeperApproach};
            const auto spurJoin=kBellwetherWaysideApproach.front();
            std::vector<BellwetherStation> churchReturn{spurJoin};
            churchReturn.insert(churchReturn.end(),churchLaneReturn.begin(),churchLaneReturn.end());
            horde::gameplay::simulation::PlayerSupportResolution centerAtKeeper;
            const bool centerOut=walkPolyline(churchReturn,"rounded-center-shrine-to-keeper",true,
                nullptr,&centerAtKeeper);
            auto churchReturnReverse=churchReturn;
            std::reverse(churchReturnReverse.begin(),churchReturnReverse.end());
            check(centerOut && walkPolyline(churchReturnReverse,"rounded-center-keeper-to-shrine",true,
                      &centerAtKeeper),
                  "the final rounded church-side return from shrine fork to keeper approach is supported both ways");

            const auto buildShoulder=[&](const std::vector<BellwetherStation>& center,const float sideSign) {
                std::vector<BellwetherStation> result;
                result.reserve(center.size()*2);
                constexpr float shoulder=.35f;
                for(std::size_t i=1;i<center.size();++i) {
                    const auto from=center[i-1],to=center[i];
                    const float length=std::hypot(to.x-from.x,to.z-from.z);
                    const auto offset=[&](const BellwetherStation p) {
                        return BellwetherStation{p.x-(to.z-from.z)/length*shoulder*sideSign,
                            p.z+(to.x-from.x)/length*shoulder*sideSign};
                    };
                    // Both offset endpoints are retained, bridging adjoining
                    // legs instead of making an abrupt miter at the corner.
                    result.push_back(offset(from));
                    result.push_back(offset(to));
                }
                return result;
            };
            for(const float sign:{-1.f,1.f}) {
                auto shoulderRoute=std::vector<BellwetherStation>{spurJoin,shrineFork};
                auto churchShoulder=buildShoulder(churchLaneReturn,sign);
                shoulderRoute.insert(shoulderRoute.end(),churchShoulder.begin(),churchShoulder.end());
                horde::gameplay::simulation::PlayerSupportResolution shoulderAtKeeper;
                const std::string label=sign<0?"rounded-left-shoulder":"rounded-right-shoulder";
                const bool shoulderOut=walkPolyline(shoulderRoute,label.c_str(),true,nullptr,&shoulderAtKeeper);
                auto shoulderRouteReverse=shoulderRoute;
                std::reverse(shoulderRouteReverse.begin(),shoulderRouteReverse.end());
                const bool clear=shoulderOut && walkPolyline(shoulderRouteReverse,
                    (label+"-reverse").c_str(),true,&shoulderAtKeeper);
                check(clear,"both 0.35 m church-lane shoulders join the bend and remain supported both ways");
            }
        }
        {
            using namespace horde::gameplay::traversal;
            const auto stand=kBellwetherRelicDealerStand;
            const auto approach=kBellwetherRelicDealerApproach;
            const auto ground=support->Query(stand.x,stand.z);
            const float sight=ground.worldY+1.55f;
            check(ground.found && ground.walkable &&
                  support->NonWalkableVolumeClear(approach.x,approach.z,stand.x,stand.z,sight-.02f,sight+.02f,.02f) &&
                  !support->NonWalkableVolumeClear(82.3f,131.7f,stand.x,stand.z,sight-.02f,sight+.02f,.02f) &&
                  !support->NonWalkableVolumeClear(96.f,127.5f,stand.x,stand.z,sight-.02f,sight+.02f,.02f),
                  "the authored stock wing screens the dealer from the square and east road and keeps the talk aisle open");
            check(!support->NonWalkableVolumeClear(66.f,129.2f,approach.x,approach.z,
                      ground.worldY+.06f,ground.worldY+1.72f,horde::gameplay::kPlayerCollisionRadius) &&
                  support->NonWalkableVolumeClear(kRelicStallApproachTurn[0],kRelicStallApproachTurn[1],approach.x,
                      approach.z,ground.worldY+.06f,ground.worldY+1.72f,horde::gameplay::kPlayerCollisionRadius),
                  "the player must go round the solid display and reaches the dealer along the clear return aisle");
        }
        constexpr auto mill=horde::gameplay::traversal::kBellwetherMillApproach.back();
        const auto landing=support->Query(mill.x,mill.z);
        check(landing.found && landing.walkable && landing.triangle>=originalTerrain->TriangleCount() &&
              std::abs(landing.worldY-(kMillWestDoor[1]-.015f))<.001f &&
              support->NonWalkableVolumeClear(mill.x,mill.z,kMillWestDoor[0]+.3f,kMillWestDoor[2],
                  landing.worldY+.05f,landing.worldY+1.8f,.24f),
              "the original mill landing now carries the player through its open west door");
        const auto workGround=support->Query(kMillWorkMark[0],kMillWorkMark[2]);
        check(workGround.found && workGround.walkable && std::abs(workGround.worldY-kMillWorkMark[1])<.001f &&
              support->NonWalkableVolumeClear(kMillWorkMark[0],kMillWorkMark[2],kMillWorkMark[0],kMillWorkMark[2],
                  workGround.worldY+.05f,workGround.worldY+1.8f,.24f) &&
              !support->NonWalkableVolumeClear(kMillWorkMark[0],kMillWorkMark[2],kMillWorkMark[0]+1.2f,kMillWorkMark[2],
                  workGround.worldY+.05f,workGround.worldY+1.8f,.24f),
              "the workbench has a clear standing mark but blocks movement through its timber");
        for(float pierX:{135.82f,138.60f}) {
            check(!support->NonWalkableVolumeClear(pierX,108.6f,pierX,110.1f,-21.82f,-21.26f,.08f),
                  "each dressed bearing pier is an admitted physical world solid");
        }
        check(!support->NonWalkableVolumeClear(137.33f,106.2f,137.33f,107.2f,-19.85f,-19.12f,.04f) &&
              support->NonWalkableVolumeClear(137.33f,106.2f,137.33f,107.2f,-20.23f,-20.01f,.04f),
              "the raised sluice boards have collision and leave the headrace clear below");
        constexpr auto shore=horde::gameplay::traversal::kBellwetherRiverLanding.back();
        const auto shoreGround=support->Query(shore.x,shore.z);
        const auto riverY=ChapterRegionalWaterSurfaceAt(shore.x,shore.z);
        check(shoreGround.found && shoreGround.walkable && shoreGround.triangle>=originalTerrain->TriangleCount() &&
              riverY && *riverY-shoreGround.worldY>.15f && *riverY-shoreGround.worldY<.28f &&
              !support->NonWalkableVolumeClear(shore.x,shore.z,shore.x+.55f,shore.z,
                  shoreGround.worldY+.05f,shoreGround.worldY+1.8f,.24f),
              "the river terrace supplies shallow stone support and the timber rail blocks the end of the landing");
        {
            using namespace horde::gameplay::traversal;
            auto point=kBellwetherMillApproach[1];
            constexpr float radius=horde::gameplay::kPlayerCollisionRadius;
            float foot=ChapterExteriorStepSupport(*support,point.x,point.z,radius,1.8f).worldY;
            const auto follow=[&](BellwetherStation target, bool dry=false, float stride=.05f) {
                const auto start=point;
                const int steps=std::max(1,static_cast<int>(std::ceil(std::hypot(target.x-start.x,target.z-start.z)/stride)));
                for(int i=1;i<=steps;++i) {
                    const float t=static_cast<float>(i)/steps;
                    const BellwetherStation next{std::lerp(start.x,target.x,t),std::lerp(start.z,target.z,t)};
                    const auto result=ResolveChapterStepMovement(*support,point.x,point.z,next.x,next.z,foot,radius);
                    if(!result.accepted) {
                        std::cerr<<"Mill or river sweep blocked at "<<next.x<<','<<next.z
                                 <<" from "<<point.x<<','<<point.z<<" foot "<<foot
                                 <<" next foot "<<result.support.worldY<<'\n';
                        return false;
                    }
                    const auto water=ChapterRegionalWaterSurfaceAt(next.x,next.z);
                    if(dry && water && result.support.worldY<=*water+.05f) {
                        std::cerr<<"Dry mill path meets water at "<<next.x<<','<<next.z<<'\n';
                        return false;
                    }
                    point=next;
                    foot=result.support.worldY;
                }
                return true;
            };
            const auto& route=kBellwetherRiverLanding;
            check(follow(kBellwetherSalvagerMark) && std::all_of(route.begin(),route.end(),follow) &&
                  std::all_of(route.rbegin(),route.rend(),follow) && follow(kBellwetherSalvagerMark),
                  "ground and body sweeps stay continuous on the way into the river and back");
            const auto dry=[&](BellwetherStation target) { return follow(target,true); };
            check(std::all_of(route.begin(),route.end()-2,dry) &&
                  std::all_of(kBellwetherMillCrossing.begin(),kBellwetherMillCrossing.end(),dry) &&
                  std::all_of(kBellwetherMillCrossing.rbegin(),kBellwetherMillCrossing.rend(),dry),
                  "the ordinary standing capsule walks dry from the old causeway to the wheel and across the millrace in both directions");
            for(float offset:{-.55f,-.35f,0.f,.35f,.55f}) {
                const float z=kBellwetherRiverDryMark.z+offset;
                const BellwetherStation upstream{132.5f,z}, downstream{137.5f,z};
                for(const auto& [start,end]:{std::pair{upstream,downstream},std::pair{downstream,upstream}}) {
                    point=start;
                    foot=ChapterExteriorStepSupport(*support,point.x,point.z,radius,1.8f).worldY;
                    check(follow(end,false,.032f),"the standing capsule crosses the footway junction at walking speed in the causeway lane");
                }
            }
            const auto turnout=kBellwetherMillCrossing.back();
            const auto turnoutGround=support->Query(turnout.x,turnout.z);
            check(!support->NonWalkableVolumeClear(turnout.x,turnout.z,turnout.x+1.f,turnout.z,
                      turnoutGround.worldY+.1f,turnoutGround.worldY+1.8f,radius),
                  "the turnout fence blocks a walk off the elevated east end");
        }
        constexpr auto wayside=horde::gameplay::traversal::kBellwetherWaysideApproach.back();
        auto waysideGround=support->Query(wayside.x,wayside.z);
        check(std::abs(wayside.x-kWaysideInspection[0])<.001f && std::abs(wayside.z-kWaysideInspection[2])<.001f &&
              waysideGround.found && waysideGround.walkable && std::abs(waysideGround.worldY-kWaysideInspection[1])<.001f,
            "the mapped wayside route ends on the authored archive inspection mark");
        check(support->NonWalkableVolumeClear(wayside.x,wayside.z,wayside.x,wayside.z-.55f,
                  waysideGround.worldY+.20f,waysideGround.worldY+1.7f,.32f) &&
              support->NonWalkableVolumeClear(kWaysideMechanism[0],kWaysideMechanism[2]+.2f,
                  kWaysideMechanism[0],kWaysideMechanism[2]-.25f,
                  kWaysideMechanism[1]-.05f,kWaysideMechanism[1]+.05f,.01f),
            "the inspection approach is clear and the moving stone has no duplicate static contact");
        const auto* hinged=support->HingedContact();
        check(hinged && hinged->TriangleCount()==kWaysideCoverTriangles && cover.indices.size()==kWaysideCoverTriangles*3,
            "the one local cover mesh supplies native ray geometry and the independent contact owner");
        check(ledger.indices.size()==kWaysideRegisterTriangles*3 &&
              ledger.bounds.minimum[0]<kWaysideRoadRegister[0] && ledger.bounds.maximum[0]>kWaysideRoadRegister[0] &&
              ledger.bounds.minimum[1]<kWaysideRoadRegister[1] && ledger.bounds.maximum[1]>kWaysideRoadRegister[1] &&
              ledger.bounds.minimum[2]<kWaysideRoadRegister[2] && ledger.bounds.maximum[2]<kWaysideMechanism[2],
            "the register is rendered inside the stone niche at its authored pickup mark");
        if(hinged) {
            const auto straight=[&](const ArchivePose& pose) {
                return pose.VolumeClear(*hinged,kWaysideMechanism[0],kWaysideMechanism[2]+.2f,
                    kWaysideMechanism[0],kWaysideMechanism[2]-.25f,kWaysideMechanism[1]-.05f,kWaysideMechanism[1]+.05f,.01f);
            };
            const auto open=ArchivePose::AtOpening(1.f);
            check(!straight({}) && straight(open) &&
                  !open.VolumeClear(*hinged,kWaysideHinge[0]-.05f,kWaysideHinge[2]+.65f,
                      kWaysideHinge[0]+.25f,kWaysideHinge[2]+.65f,kWaysideMechanism[1]-.05f,kWaysideMechanism[1]+.05f,.01f),
                "the opened cover clears its former contact and blocks at the actual rotated pose");
        }
        constexpr float southDoorX=82.3f,southWallZ=119.2f;
        const auto bare=originalTerrain->Query(southDoorX,southWallZ);
        const auto after=support->Query(southDoorX,southWallZ);
        check(glazing.primitives.size()==1 && glazing.materials.size()==1 &&
              (glazing.materials[0].flags & assets::kStaticMaterialCertifiedClosedVolume) &&
              glazing.indices.size()==kBellwetherGlazingTriangles*3 &&
              !support->NonWalkableVolumeClear(86.88f,118.7f,86.88f,119.3f,
                  after.worldY+2.03f,after.worldY+2.05f,.01f),
            "the separately rendered dielectric is a closed volume with contact across the clear pane");
        check(bare.found && after.found && after.walkable && after.triangle>=originalTerrain->TriangleCount() &&
              std::abs(after.worldY-(-8.70955f))<.001f && after.worldY-bare.worldY>2.5f,
            "real ramp and floor meet at the original tavern floor height above current ground");
        const auto clearsFrame=[&](float offset) {
            const float x=southDoorX+offset;
            return support->NonWalkableVolumeClear(x,121.f,x,118.8f,after.worldY+.01f,after.worldY+1.8f,
                horde::gameplay::kPlayerCollisionRadius);
        };
        check(clearsFrame(0.f) && clearsFrame(.88f) && !clearsFrame(1.10f),
              "the widened opening clears both approach lanes while the east jamb stays solid");
        const auto& hinge=kSouthDoorHinge;
        const auto* doorContact=support->HingedContact(
            horde::gameplay::simulation::TriangleSupportSurface::HingedPart::TavernDoor);
        check(doorContact && doorContact->TriangleCount()==kSouthDoorTriangles &&
              door.indices.size()==kSouthDoorTriangles*3 && door.bounds.minimum[0]>-.05f &&
              door.bounds.maximum[0]<TavernDoor::kSwingRadius && door.bounds.minimum[1]>=0.f,
              "the dedicated render leaf and contact have identical hinge-local geometry");
        if(doorContact) {
            const auto open=TavernDoor::PoseAt(1.f);
            const auto closed=TavernDoor::PoseAt(0.f);
            const auto clearsLeaf=[&](const auto& pose,float offset) {
                const float x=southDoorX+offset;
                return pose.VolumeClear(*doorContact,x,121.f,x,116.1f,
                    after.worldY+.01f,after.worldY+1.8f,.28f);
            };
            check(clearsLeaf(open,0.f) && clearsLeaf(open,.88f) && !clearsLeaf(closed,0.f) && !clearsLeaf(closed,.88f) &&
                  !open.VolumeClear(*doorContact,hinge[0]-.43f,hinge[2]-1.1f,hinge[0]+.42f,hinge[2]-1.1f,
                      after.worldY+.9f,after.worldY+1.22f,.07f),
                  "the same leaf blocks the mapped threshold closed and swings clear when open");
            const auto beforeArc=TavernDoor::PoseAt(.40f);
            const auto afterArc=TavernDoor::PoseAt(.60f);
            const float midAngle=kSouthDoorOpenRadians*.5f;
            const float arcX=hinge[0]+1.6f*std::cos(midAngle),arcZ=hinge[2]-1.6f*std::sin(midAngle);
            const float feet=after.worldY+.01f,head=after.worldY+1.8f;
            check(beforeArc.VolumeClear(*doorContact,arcX,arcZ,arcX,arcZ,feet,head,.12f) &&
                  afterArc.VolumeClear(*doorContact,arcX,arcZ,arcX,arcZ,feet,head,.12f) &&
                  !beforeArc.RotatingVolumeClear(*doorContact,afterArc,kSouthDoorOpenRadians*.20f,
                      arcX,arcZ,feet,head,.12f),
                  "the continuous swing detects a body in the arc with both endpoint poses clear");
        }
        using namespace horde::gameplay::bellwether;
        const auto exactHorizontalFace=[&](const auto& mark) {
            constexpr float epsilon=.001f;
            return !support->NonWalkableVolumeClear(mark[0],mark[2],mark[0],mark[2],
                mark[1]-epsilon,mark[1]+epsilon,.025f) &&
                support->NonWalkableVolumeClear(mark[0],mark[2],mark[0],mark[2],
                mark[1]+epsilon,mark[1]+2*epsilon,.025f);
        };
        check(exactHorizontalFace(kChairSeat) && exactHorizontalFace(kTableTop) &&
              std::abs(support->Query(kChairSeat[0],kChairSeat[2]).worldY-after.worldY)<.001f,
            "the authored contact marks match the seat and table surfaces above the shared floor");
        const auto horizontalContact=[&](const auto& mark,float halfSpan,float height) {
            return !support->NonWalkableVolumeClear(mark[0]-halfSpan,mark[2],mark[0]+halfSpan,mark[2],
                mark[1]+height-.004f,mark[1]+height+.004f,.008f);
        };
        check(horizontalContact(kTavernJugBase,.12f,.13f) &&
              horizontalContact(kTavernBeakerBase,.07f,.08f) &&
              horizontalContact(kTavernTrencherBase,.16f,.03f) &&
              std::abs(kTavernJugBase[1]-kTableTop[1])<.001f &&
              std::abs(kTavernBeakerBase[1]-kTableTop[1])<.001f &&
              std::abs(kTavernTrencherBase[1]-kTableTop[1])<.001f &&
              support->NonWalkableVolumeClear(kTavernJugBase[0]-.12f,kTavernJugBase[2],
                  kTavernJugBase[0]+.12f,kTavernJugBase[2],kTavernJugBase[1]+.335f,
                  kTavernJugBase[1]+.35f,.012f),
            "the jug, beaker and trencher intersect their authored tabletop placement while the jug clears overhead");
        constexpr float dresserAisleZ=104.80f;
        check(!support->NonWalkableVolumeClear(kTavernDresserTop[0],kTavernDresserTop[2],
                  kTavernDresserTop[0],kTavernDresserTop[2],kTavernDresserTop[1]-.06f,
                  kTavernDresserTop[1]+.06f,.008f) &&
              !support->NonWalkableVolumeClear(kTavernDresserFoot[0]-.08f,kTavernDresserFoot[2],
                  kTavernDresserFoot[0]+.08f,kTavernDresserFoot[2],kTavernDresserFoot[1]+.28f,
                  kTavernDresserFoot[1]+.34f,.008f) &&
              support->NonWalkableVolumeClear(83.50f,dresserAisleZ,85.30f,dresserAisleZ,
                  after.worldY+.05f,after.worldY+1.80f,horde::gameplay::kPlayerCollisionRadius),
            "the north dresser top and front leg occupy their authored positions while its full front aisle clears a player capsule");
        check(support->NonWalkableVolumeClear(kConversation[0],kConversation[2],
                  kConversation[0],kConversation[2],after.worldY+.05f,after.worldY+1.80f,
                  horde::gameplay::kPlayerCollisionRadius),
            "the legal conversation mark retains a clear first-person standing volume");
        check(support->NonWalkableVolumeClear(kChairTurn[0],kChairTurn[2],kChairApproach[0],kChairApproach[2],
                  after.worldY+.001f,after.worldY+1.8f,.24f) &&
              !support->NonWalkableVolumeClear(kChairApproach[0],kChairApproach[2],kChairSeat[0],kChairSeat[2],
                  after.worldY+.001f,after.worldY+1.8f,.24f),
            "the real chair leaves a clear approach and blocks the standing player from walking through the seat");
        check(std::memcmp(world.vertices.data(),before.vertices.data(),before.vertices.size()*sizeof(v))==0,
            "accepted geometry prefix remains byte-identical");
        check(world.bounds.maximum[0]>120 && world.bounds.maximum[2]>170,
            "town retains the map's southeast footprint");
        for(const auto& cap:atmosphere::kBellwetherChimneyCaps) {
            unsigned topCorners=0;
            for(std::size_t i=before.vertices.size();i<world.vertices.size();++i) {
                const auto& vertex=world.vertices[i];const auto& p=vertex.position;
                if(vertex.normal[1]>.99f && std::abs(p[1]-cap[1])<.001f &&
                   std::abs(std::abs(p[0]-cap[0])-.55f)<.001f &&
                   std::abs(std::abs(p[2]-cap[2])-.5f)<.001f)++topCorners;
            }
            check(topCorners==4,"each smoke origin matches four actual native chimney cap corners");
        }
        bool slopingNormal=false;
        for(std::size_t i=before.vertices.size();i<world.vertices.size();++i) {
            const auto& n=world.vertices[i].normal;
            slopingNormal|=std::abs(n[1])>.1f && std::abs(n[1])<.99f;
        }
        check(slopingNormal,"real pitched roof normals survive native import");
        // The v4 decorative north doorway was replaced by real wall geometry.
        // A ray at the old portal post now hits the preserved north wall plane.
        float closestZ=104.2f;
        for(std::size_t j=1;j<world.primitives.size();++j) {
            const auto& p=world.primitives[j];
            for(std::size_t k=0;k<p.indexCount;k+=3) {
                const auto& a=world.vertices[p.vertexOffset+world.indices[p.indexOffset+k]].position;
                const auto& b=world.vertices[p.vertexOffset+world.indices[p.indexOffset+k+1]].position;
                const auto& c=world.vertices[p.vertexOffset+world.indices[p.indexOffset+k+2]].position;
                const float determinant=(b[0]-a[0])*(c[1]-a[1])-(c[0]-a[0])*(b[1]-a[1]);
                if(std::abs(determinant)<1e-6f)continue;
                const float x=89.26f-a[0],y=-7.4845508f-a[1];
                const float u=(x*(c[1]-a[1])-(c[0]-a[0])*y)/determinant;
                const float v=((b[0]-a[0])*y-x*(b[1]-a[1]))/determinant;
                if(u<0 || v<0 || u+v>1)continue;
                const float z=a[2]+u*(b[2]-a[2])+v*(c[2]-a[2]);
                if(z>=102.f)closestZ=std::min(closestZ,z);
            }
        }
        check(std::abs(closestZ-103.2f)<.001f,
            "the north facade is closed at the original footprint");
        const auto admittedIndices=world.indices;
        const auto admittedSupport=support;
        check(!AppendBellwetherShell(root,world,support,error) && world.indices==admittedIndices &&
              support==admittedSupport,
            "repeated admission preserves the existing render owner and contact");
        // The gables, tiled slopes and soffits form closed roofs across three material ranges.
        double masonryAndClayVolume=0.;
        unsigned tiledTriangles=0;
        // The three backed B03/B04 panels and upper tie use four source finish
        // rows (two rows merge to TombEarthenware at runtime). Select them by
        // their authored planes and bounds so later village additions in the
        // same material primitives cannot be mistaken for panel faces.
        struct PanelTriangle { std::array<std::array<double,3>,3> p; };
        std::array<std::vector<PanelTriangle>,4> panelFaces;
        const auto panelForFace=[](const PanelTriangle& face) {
            const auto within=[](const auto& p,double x0,double x1,double y0,double y1,double z0,double z1) {
                return p[0]>=x0-.00005 && p[0]<=x1+.00005 && p[1]>=y0-.00005 && p[1]<=y1+.00005 &&
                       p[2]>=z0-.00005 && p[2]<=z1+.00005;
            };
            const auto all=[&](double x0,double x1,double y0,double y1,double z0,double z1) {
                return std::all_of(face.p.begin(),face.p.end(),[&](const auto& p){return within(p,x0,x1,y0,y1,z0,z1);});
            };
            const auto plane=[](const PanelTriangle& f,unsigned axis,double a,double b) {
                return std::all_of(f.p.begin(),f.p.end(),[&](const auto& p) {
                    return std::min(std::abs(p[axis]-a),std::abs(p[axis]-b))<.00005;
                });
            };
            if(all(29.08,34.60,-5.88961,-2.71960,90.154,90.199) && plane(face,2,90.155,90.198))return 0;
            if(all(43.3015,43.346,-9.72853,-9.22852,112.35,116.30) && plane(face,0,43.302,43.345))return 1;
            if(all(43.3015,43.346,-9.72853,-9.22852,120.05,123.95) && plane(face,0,43.302,43.345))return 2;
            if(all(43.335,43.425,-7.62853,-7.50852,112.20,124.20))return 3;
            return -1;
        };
        // Market geometry is replaced in the render town while its exact old
        // contact faces live in a support-only proxy. Join those two owners to
        // check that the original closed linen source still has outward volume.
        const auto townDirectory=root/"models/world/runtime/bellwether-tavern-v1";
        assets::AssetManifest propProxyManifest;
        assets::StaticMeshAsset propContactProxy;
        std::string propProxyDiagnostic;
        const bool propProxyLoaded=assets::AssetManifest::Load(
            townDirectory/"town-prop-contact-proxies.manifest.json",propProxyManifest,propProxyDiagnostic) &&
            assets::StaticMeshAsset::Load(townDirectory/"town-prop-contact-proxies.glb",propProxyManifest,
                                           propContactProxy,propProxyDiagnostic);
        const auto originalLinenSpan=std::find_if(
            horde::gameplay::bellwether::kBellwetherTownPropOriginalMaterialSpans.begin(),
            horde::gameplay::bellwether::kBellwetherTownPropOriginalMaterialSpans.end(),
            [](const auto& span){return span.material=="HordePrivyLinen";});
        const auto proxyLinenSpan=std::find_if(
            horde::gameplay::bellwether::kBellwetherTownPropContactProxyMaterialSpans.begin(),
            horde::gameplay::bellwether::kBellwetherTownPropContactProxyMaterialSpans.end(),
            [](const auto& span){return span.material=="HordePrivyLinen";});
        std::size_t visualLinenTriangles=0u,stockLinenTriangles=0u;
        for(const auto& span:horde::gameplay::bellwether::kBellwetherTownPropVisualOnlyMaterialSpans)
            if(span.material=="HordePrivyLinen")visualLinenTriangles+=span.triangles;
        for(const auto& span:horde::gameplay::bellwether::kStoreRoomStockByMaterial)
            if(span.first=="HordePrivyLinen")stockLinenTriangles+=span.second;
        const std::size_t originalLinenTriangles=originalLinenSpan==
            horde::gameplay::bellwether::kBellwetherTownPropOriginalMaterialSpans.end()?0u:
            originalLinenSpan->triangles;
        const std::size_t proxyLinenTriangles=proxyLinenSpan==
            horde::gameplay::bellwether::kBellwetherTownPropContactProxyMaterialSpans.end()?0u:
            proxyLinenSpan->triangles;
        std::size_t retainedOriginalLinenTriangles=0u;
        bool originalLinenFound=false;
        double originalLinenVolume=0.;
        std::vector<assets::WorldTriangleKey> originalLinenKeys;
        for(std::size_t j=1;j<world.primitives.size();++j) {
            const auto& p=world.primitives[j];
            if(world.nodeTransforms[p.nodeTransformIndex].name!="BellwetherSolid")continue;
            const auto& finish=world.materials[p.materialIndex].name;
            for(std::size_t k=0;k<p.indexCount;k+=3u) {
                PanelTriangle face{};
                for(unsigned corner=0;corner<3;++corner) {
                    const auto& v=world.vertices[p.vertexOffset+world.indices[p.indexOffset+k+corner]].position;
                    face.p[corner]={v[0],v[1],v[2]};
                }
                const auto panel=panelForFace(face);
                if(panel>=0)panelFaces[static_cast<std::size_t>(panel)].push_back(face);
            }
            double volume=0;
            std::size_t sweepCount=p.indexCount;
            if(finish=="HordePrivyLinen") {
                const auto materialTriangles=static_cast<std::size_t>(p.indexCount/3u);
                const auto visualSuffix=visualLinenTriangles+stockLinenTriangles;
                check(visualSuffix<=materialTriangles,"linen render-only suffix stays inside its source primitive");
                retainedOriginalLinenTriangles=materialTriangles>=visualSuffix?materialTriangles-visualSuffix:0u;
                sweepCount=retainedOriginalLinenTriangles*3u;
            }
            for(std::size_t k=0;k<sweepCount;k+=3) {
                if(finish=="HordePrivyLinen")originalLinenKeys.push_back(assets::KeyWorldTriangle(world,p,k));
                const auto& a=world.vertices[p.vertexOffset+world.indices[p.indexOffset+k]].position;
                const auto& b=world.vertices[p.vertexOffset+world.indices[p.indexOffset+k+1]].position;
                const auto& c=world.vertices[p.vertexOffset+world.indices[p.indexOffset+k+2]].position;
                if(finish=="HordeVillageRoofTiles") {
                    ++tiledTriangles;
                    const auto crossY=(b[2]-a[2])*(c[0]-a[0])-(b[0]-a[0])*(c[2]-a[2]);
                    check(crossY>0.f,"tile planes face outwards on both sides of each ridge");
                    for(unsigned edge=0;edge<3;++edge) {
                        const auto& from=world.vertices[p.vertexOffset+world.indices[p.indexOffset+k+edge]];
                        const auto& to=world.vertices[p.vertexOffset+world.indices[p.indexOffset+k+(edge+1)%3]];
                        check(from.normal[1]>0.f && from.tangent[2]>.999f && from.normal[0]*from.tangent[3]<0.f,
                              "the tangent basis carries the upward tile normal on either slope, including at the ridge");
                        const auto dx=to.position[0]-from.position[0], dy=to.position[1]-from.position[1];
                        const auto dz=to.position[2]-from.position[2];
                        const float du=to.uv0[0]-from.uv0[0], dv=to.uv0[1]-from.uv0[1];
                        check(std::abs(std::abs(du)*2.4f-std::abs(dz))<.003f &&
                              std::abs(std::abs(dv)*2.4f-std::hypot(dx,dy))<.003f && dy*dv>=0.f,
                              "roof tile courses follow the ridge at the authored metre scale on both slopes");
                    }
                }
                volume+=(double(a[0])*(double(b[1])*c[2]-double(b[2])*c[1])+
                    double(a[1])*(double(b[2])*c[0]-double(b[0])*c[2])+
                    double(a[2])*(double(b[0])*c[1]-double(b[1])*c[0]))/6;
            }
            if(finish=="HordePrivyLinen") {
                originalLinenVolume=volume;
            }
            if(finish=="MedievalWall02" || finish=="TombEarthenware" || finish=="HordeVillageRoofTiles")
                masonryAndClayVolume+=volume;
            else if(finish!="HordePrivyLinen") {
                if(volume<=.005)std::cerr<<"nonpositive closed fitting volume material="<<finish<<" volume="<<volume<<'\n';
                check(volume>.005,"closed town fittings have outward native winding");
            }
        }
        std::size_t loadedProxyLinenTriangles=0u;
        double proxyLinenVolume=0.;
        if(propProxyLoaded) {
            for(const auto& primitive:propContactProxy.primitives) {
                if(propContactProxy.materials[primitive.materialIndex].name!="HordePrivyLinen")continue;
                loadedProxyLinenTriangles+=primitive.indexCount/3u;
                for(std::size_t k=0;k<primitive.indexCount;k+=3u) {
                    originalLinenKeys.push_back(assets::KeyWorldTriangle(propContactProxy,primitive,k));
                    const auto& a=propContactProxy.vertices[primitive.vertexOffset+
                        propContactProxy.indices[primitive.indexOffset+k]].position;
                    const auto& b=propContactProxy.vertices[primitive.vertexOffset+
                        propContactProxy.indices[primitive.indexOffset+k+1]].position;
                    const auto& c=propContactProxy.vertices[primitive.vertexOffset+
                        propContactProxy.indices[primitive.indexOffset+k+2]].position;
                    proxyLinenVolume+=(double(a[0])*(double(b[1])*c[2]-double(b[2])*c[1])+
                        double(a[1])*(double(b[2])*c[0]-double(b[0])*c[2])+
                        double(a[2])*(double(b[0])*c[1]-double(b[1])*c[0]))/6;
                }
            }
        } else {
            std::cerr<<propProxyDiagnostic<<'\n';
        }
        originalLinenFound=propProxyLoaded && originalLinenSpan!=
            horde::gameplay::bellwether::kBellwetherTownPropOriginalMaterialSpans.end() &&
            proxyLinenSpan!=horde::gameplay::bellwether::kBellwetherTownPropContactProxyMaterialSpans.end() &&
            retainedOriginalLinenTriangles+loadedProxyLinenTriangles==originalLinenTriangles &&
            loadedProxyLinenTriangles==proxyLinenTriangles;
        originalLinenVolume+=proxyLinenVolume;
        std::sort(originalLinenKeys.begin(),originalLinenKeys.end());
        std::uint64_t linenDigest=14695981039346656037ull;
        for(const auto& key:originalLinenKeys)for(const auto& vertex:key)for(auto coordinate:vertex)
            for(unsigned shift=0;shift<64;shift+=8) {
                linenDigest^=(static_cast<std::uint64_t>(coordinate)>>shift)&0xffu;
                linenDigest*=1099511628211ull;
            }
        // Parent 1248c440 includes open awnings in addition to the closed fittings.
        // Retain every oriented original triangle across the render and contact owners.
        check(originalLinenFound && linenDigest==0xbcf7cd73aa211670ull &&
              std::abs(originalLinenVolume-(-105.5256147581))<.001,
              "all 1,146 linen faces retain the pinned parent positions, winding and signed volume");
        constexpr std::array<std::size_t,4> expectedPanelFaces{60u,20u,20u,12u};
        std::size_t wallPanelTriangleCount=0;
        for(std::size_t i=0;i<panelFaces.size();++i) {
            wallPanelTriangleCount+=panelFaces[i].size();
            check(panelFaces[i].size()==expectedPanelFaces[i],
                  "each authored braced or framed wall panel retains its exact face inventory");
        }
        check(wallPanelTriangleCount==112u,"the wall variation retains exactly 112 triangles across four material rows");
        using WeldedPoint=std::array<std::int64_t,3>;
        using WeldedEdge=std::pair<WeldedPoint,WeldedPoint>;
        const auto weldPoint=[](const std::array<double,3>& p) {
            return WeldedPoint{std::llround(p[0]*100000.),std::llround(p[1]*100000.),std::llround(p[2]*100000.)};
        };
        struct EdgeUse { std::size_t face; bool forward; };
        constexpr std::array<const char*,4> panelLabels{"B04 braced bays","B03 south frame","B03 north frame","B03 upper tie"};
        for(std::size_t panel=0;panel<panelFaces.size();++panel) {
            const auto& faces=panelFaces[panel];
            std::map<WeldedEdge,std::vector<EdgeUse>> edges;
            for(std::size_t face=0;face<faces.size();++face)for(unsigned edge=0;edge<3;++edge) {
                auto from=weldPoint(faces[face].p[edge]);
                auto to=weldPoint(faces[face].p[(edge+1u)%3u]);
                const bool forward=from<to;
                if(!forward)std::swap(from,to);
                edges[{from,to}].push_back({face,forward});
            }
            bool closed=true;
            for(const auto& [edge,uses]:edges) {
                (void)edge;
                closed &= uses.size()==2u && uses[0].forward!=uses[1].forward;
            }
            double volume=0.;
            for(const auto& face:faces) {
                const auto& a=face.p[0]; const auto& b=face.p[1]; const auto& c=face.p[2];
                volume+=(a[0]*(b[1]*c[2]-b[2]*c[1])+
                    a[1]*(b[2]*c[0]-b[0]*c[2])+
                    a[2]*(b[0]*c[1]-b[1]*c[0]))/6.;
            }
            check(closed,(std::string(panelLabels[panel])+" closes across its authored material rows").c_str());
            check(volume>.005,(std::string(panelLabels[panel])+" has positive welded-component volume").c_str());
        }
        check(tiledTriangles==32 && masonryAndClayVolume>.005,
              "only the eight pitched main roofs use tiles and the combined masonry and clay encloses positive volume");
        const bool consolidated=assets::ConsolidateWorldBakedMaterialFamilies(world,error);
        if(!consolidated || world.primitives.size()!=6)
            std::cerr<<"world material consolidation: "<<error<<" primitives="<<world.primitives.size()<<'\n';
        check(consolidated && world.primitives.size()==6,
            "the original finishes, route earth, roof tiles and market linen consolidate by material");
        const auto withoutCrops=world.indices.size();
        check(!AppendBellwetherGardenCrops(root,world,error) && world.indices.size()==withoutCrops,
              "garden foliage cannot allocate a replacement for a missing alder family");
        assets::StaticMaterial alder;
        alder.name="ForestAlder";
        alder.textureGroup=3;
        alder.deferTextureAllocation=true;
        world.materials.push_back(alder);
        const auto alderRow=world.materials.size()-1;
        world.primitives.front().materialIndex=static_cast<std::uint32_t>(alderRow);
        const auto withCrops=withoutCrops+3*kBellwetherFoliageTriangles;
        const bool cropsAdded=AppendBellwetherGardenCrops(root,world,error);
        if(!cropsAdded)std::cerr<<"garden crop admission: "<<error<<'\n';
        check(cropsAdded && world.indices.size()==withCrops &&
              world.primitives.back().materialIndex==alderRow && world.materials.size()==alderRow+1 &&
              world.triangleRegions.back()==assets::StaticTriangleRegion::Shared,
              "garden crop geometry joins the existing atlas family as shared world detail without contact");
        check(!AppendBellwetherGardenCrops(root,world,error) && world.indices.size()==withCrops &&
              assets::ConsolidateWorldBakedMaterialFamilies(world,error) && world.primitives.size()==6,
              "garden foliage rejects duplicate admission while route earth remains one consolidated material range");
    }
    auto missing=before;missing.materials[1].name="Missing";
    auto fallback=originalTerrain;
    check(!AppendBellwetherShell(root,missing,fallback,error) && missing.indices==before.indices &&
          fallback==originalTerrain,"missing admitted clay rejects without partial publication");
    auto absent=before;
    check(!AppendBellwetherShell(root/"missing",absent,fallback,error) && absent.indices==before.indices &&
          fallback==originalTerrain,"missing native source rejects without partial publication");
    fallback.reset();
    check(!AppendBellwetherShell(root,absent,fallback,error) && absent.indices==before.indices &&
          !fallback,"unavailable terrain cannot publish render geometry without matching contact");
    std::cout<<"Bellwether native placement/material/rollback "<<(ok?"passed":"failed")<<".\n";
    return ok?0:1;
}

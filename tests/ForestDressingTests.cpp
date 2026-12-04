#include "gameplay/simulation/DevelopmentWorldRoute.h"
#include "platform/android/GameplayEventMetadata.h"
#include "gameplay/DevelopmentCheckpointSimulation.h"
#include "gameplay/campaign/CampaignCheckpointCodec.h"
#include "gameplay/dialogue/BellwetherRoadStone.h"
#include "gameplay/effects/BellwetherHearth.h"
#include "gameplay/items/HeldItemKinematics.h"
#include "gameplay/simulation/GameSimulation.h"
#include "gameplay/simulation/ForestTreePlacementContract.h"
#include "scene/ForestDressing.h"
#include "scene/ForestSurroundings.h"
#include "ForestSurroundingsTestContract.h"
#include "../assets/models/world/source/bellwether-woodland-v1/placements.h"
#include "../assets/models/world/source/bellwether-tavern-v1/staging.generated.h"
#include "scene/CorridorRegionalWaterClosure.h"
#include "scene/ForestUnderstory.h"
#include "scene/ForestRockDressing.h"
#include "scene/ForestDeadwood.h"
#include "scene/ForestRoadClue.h"
#include "scene/FlaskRestBasins.h"
#include "scene/BellwetherShell.h"
#include "scene/GraveyardDressing.h"
#include "scene/ChapterTerrainSurface.h"
#include "scene/ChapterTerrainAdmission.h"
#include "scene/TombDressing.h"
#include "scene/assets/StaticPrimitiveGrouping.h"
#include "scene/assets/StaticTriangleSelection.h"
#include "vulkan/raytracing/RtStaticMeshSlot.h"
#include "gameplay/traversal/ChapterTerrainMovement.h"
#include "gameplay/traversal/BellwetherEastRoute.h"
#include "gameplay/traversal/BellwetherNorthRoute.h"
#include "gameplay/validation/BellwetherDoorwayProbe.h"
#include "scene/assets/AssetManifest.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <limits>
#include <string>
#include <string_view>
#include <vector>
#include <set>
#include <deque>

namespace
{

using namespace horde::scene;
using namespace horde::scene::assets;
namespace gameplay = horde::gameplay;
int failures = 0;
bool auditRestBasins=false;
const std::filesystem::path kRoot{HORDE_RT_SOURCE_DIR};

void Check(bool condition, std::string_view message)
{
    if (!condition)
    {
        ++failures;
        std::cerr << "FAIL: " << message << '\n';
    }
}

StaticMeshAsset LoadCollapse(std::string& diagnostic)
{
    AssetManifest manifest;
    StaticMeshAsset owner;
    const auto directory = kRoot / "assets/models/world/runtime/collapsed-entry";
    Check(AssetManifest::Load(directory / "asset.manifest.json", manifest, diagnostic),
          "existing collapsed owner manifest loads");
    Check(StaticMeshAsset::Load(directory / "collapsed-entry-lod0.runtime.glb", manifest,
                                owner, diagnostic),
          "existing collapsed owner imports through the production static loader");
    return owner;
}

bool Near(float left, float right, float tolerance = 0.001f)
{
    return std::abs(left - right) <= tolerance;
}

bool FiniteBounds(const ForestDressingBounds& bounds)
{
    for (std::size_t axis = 0u; axis < 3u; ++axis)
        if (!std::isfinite(bounds.minimum[axis]) || !std::isfinite(bounds.maximum[axis]) ||
            bounds.minimum[axis] > bounds.maximum[axis]) return false;
    return true;
}

bool OverlapXZ(const ForestDressingBounds& left, const ForestDressingBounds& right)
{
    return left.minimum[0] < right.maximum[0] && right.minimum[0] < left.maximum[0] &&
           left.minimum[2] < right.maximum[2] && right.minimum[2] < left.maximum[2];
}

// Stable semantic receipt for matched same-toolchain control/candidate runs.
// No pointer values, std::string storage or struct padding enters this digest.
std::uint64_t ForestRepresentationDigest(const StaticMeshAsset& mesh,const ForestDressingBuildReport& report) {
    std::uint64_t hash=14695981039346656037ull;
    const auto bytes=[&](const auto* data,std::size_t count) {
        const auto* p=reinterpret_cast<const unsigned char*>(data);
        for(std::size_t i=0;i<count*sizeof(*data);++i){hash^=p[i];hash*=1099511628211ull;}
    };
    const auto scalar=[&](const auto& v){bytes(&v,1);};
    const auto text=[&](std::string_view v){scalar(std::uint64_t(v.size()));bytes(v.data(),v.size());};
    scalar(std::uint64_t(mesh.vertices.size()));
    for(const auto& v:mesh.vertices){bytes(v.position.data(),4);bytes(v.normal.data(),4);bytes(v.tangent.data(),4);bytes(v.uv0.data(),4);}
    scalar(std::uint64_t(mesh.indices.size()));bytes(mesh.indices.data(),mesh.indices.size());
    scalar(std::uint64_t(mesh.triangleRegions.size()));bytes(mesh.triangleRegions.data(),mesh.triangleRegions.size());
    for(const auto& v:mesh.primitives){scalar(v.vertexOffset);scalar(v.indexOffset);scalar(v.indexCount);scalar(v.materialIndex);scalar(v.nodeTransformIndex);}
    for(const auto& v:mesh.nodeTransforms){text(v.name);bytes(v.world.data(),16);}
    for(const auto& v:mesh.materials) {
        text(v.name);bytes(v.baseColorFactor.data(),4);bytes(v.emissiveFactor.data(),3);bytes(v.attenuationColor.data(),3);
        scalar(v.emissiveStrength);scalar(v.metallicFactor);scalar(v.roughnessFactor);scalar(v.occlusionStrength);scalar(v.normalScale);
        bytes(v.textureScale.data(),2);scalar(v.transmissionFactor);scalar(v.ior);scalar(v.thicknessFactor);scalar(v.attenuationDistance);
        scalar(v.numericalSpawnMinimumWidth);scalar(v.numericalSpawnGeometryError);scalar(v.baseColorTexture);scalar(v.normalTexture);
        scalar(v.ormTexture);scalar(v.emissiveTexture);scalar(v.textureGroup);scalar(v.deferTextureAllocation);scalar(v.flags);
    }
    for(const auto& v:mesh.sockets){text(v.name);scalar(v.nodeTransformIndex);bytes(v.world.data(),16);}
    bytes(mesh.bounds.minimum.data(),3);bytes(mesh.bounds.maximum.data(),3);
    scalar(std::uint64_t(report.addedVertices));scalar(std::uint64_t(report.addedIndices));scalar(std::uint64_t(report.addedTriangles));
    scalar(std::uint64_t(report.addedPrimitives));scalar(std::uint64_t(report.addedMaterials));scalar(std::uint64_t(report.placedInstances));
    bytes(report.addedBounds.minimum.data(),3);bytes(report.addedBounds.maximum.data(),3);
    for(const auto& v:report.placements){text(v.asset?v.asset:"");bytes(v.origin.data(),3);scalar(v.yawRadians);scalar(v.supportY);
        bytes(v.worldBounds.minimum.data(),3);bytes(v.worldBounds.maximum.data(),3);bytes(v.trunkBounds.minimum.data(),3);bytes(v.trunkBounds.maximum.data(),3);}
    return hash;
}
void PrintForestDigest(const char* label,const StaticMeshAsset& mesh,const ForestDressingBuildReport& report) {
    std::cout<<"FOREST_REPRESENTATION "<<label<<" fnv1a64="<<ForestRepresentationDigest(mesh,report)
        <<" vertices="<<mesh.vertices.size()<<" indices="<<mesh.indices.size()<<" placements="<<report.placedInstances<<'\n';
}

void TestFlaskPickup(const std::shared_ptr<const gameplay::simulation::TriangleSupportSurface>& terrain,
                     const gameplay::healing::FlaskUpgradeSite& site)
{
    namespace sim=gameplay::simulation;namespace cp=gameplay::campaign;
    auto config=sim::ProductionGameSimulationConfig();config.healingFlask1_7=config.flaskUtilityCandidate=true;
    sim::GameSimulation game(config);cp::Checkpoint original;
    const auto end=sim::kWorldRoutePoints.back();const auto ground=terrain->Query(end.x,end.z);
    original.schema=3;original.contentRevision=2;original.id=cp::CheckpointId::ForestEndpoint;
    original.zone=sim::WorldZoneId::Lookout;original.position={end.x,ground.worldY,end.z};
    original.vitality=2;original.halfHeart=true;original.flask={false,1};original.firstAscentCompleted=true;
    original.swordStowed=true;original.dialogue.grateConsumed=original.dialogue.rescueConsumed=true;
    original.dialogue.reunionStarted=original.dialogue.proofAccepted=true;
    original.dialogue.forestNightConsumed=original.dialogue.forestWaystoneConsumed=true;
    original.dialogue.forestClueConsumed=original.dialogue.forestVillageConsumed=true;
    sim::InputSnapshot input;input.tutorialEnabled=input.damageEnabled=false;
    const auto restore=[&](auto& target,const cp::Checkpoint& record) {
        input.yawRadians=record.yaw;input.pitchRadians=record.pitch;input.moveForward=input.moveStrafe=0;
        const auto token=target.BeginCampaignRestore(record);
        return token && target.CommitCampaignRestore(*token,{token->worldGeneration,record.zone},terrain,input);
    };
    if(!restore(game,original)){Check(false,"pickup fixture restores an actual earned F04 record");return;}
    const auto tick=[&](auto& target,auto& in,int count=1){for(int i=0;i<count;++i)target.StepFixed(in);};
    tick(game,input);
    const auto token=sim::WorldZoneToken{game.Snapshot().worldRoute.generation,sim::WorldZoneId::Lookout};
    const bool published=game.PublishFlaskUpgradeReadiness(token,{7,site});
    if(!published || !game.Snapshot().flaskUpgrade.site) {
        std::string diagnostic;const auto under=terrain->Query(site.supportPoint[0],site.supportPoint[2]);
        std::cerr<<"Pickup bind: accepted="<<published<<" enabled="<<game.Snapshot().healingFlaskEnabled
            <<" candidate="<<game.Snapshot().flaskUtilityCandidate<<" world="<<token.generation
            <<" supportGen="<<game.Snapshot().playerSupportGeneration<<" paused="<<game.Snapshot().paused
            <<" rigid="<<gameplay::healing::ValidateFlaskUpgradeSite(site,diagnostic)<<" error="<<diagnostic
            <<" ground="<<under.worldY<<" declared="<<site.supportPoint[1]<<'\n';
    }
    Check(published && game.Snapshot().flaskUpgrade.site &&
          !game.Snapshot().flaskUpgrade.interactEligible,"actual imported F03 item is visible but cannot be reached from F04");
    ++input.commands.interact;tick(game,input);
    Check(!game.Snapshot().healingFlask.resources.upgraded,"far fresh interaction cannot collect a visible distant item");
    const auto walk=[&](auto& target,auto& in,float x,float z) {
        for(int step=0;step<1600;++step) {
            const auto& s=target.Snapshot();const float dx=x-s.playerX,dz=z-s.playerZ;
            if(std::hypot(dx,dz)<.07f){in.moveForward=0;tick(target,in);return true;}
            in.yawRadians=std::atan2(dx,-dz);in.moveForward=1;tick(target,in);
        }
        std::cerr<<"Pickup walk stopped at "<<target.Snapshot().playerX<<','<<target.Snapshot().playerZ<<'\n';
        in.moveForward=0;return false;
    };
    const auto clue=sim::kWorldRoutePoints[6];const auto p=site.supportPoint;
    const float dx=clue.x-p[0],dz=clue.z-p[2],length=std::hypot(dx,dz);
    if(!walk(game,input,p[0]+dx/length,p[2]+dz/length)){Check(false,"pickup is reachable through actual unchanged route/contact");return;}
    input.yawRadians=std::atan2(p[0]-game.Snapshot().playerX,-(p[2]-game.Snapshot().playerZ));tick(game,input);
    if(!game.Snapshot().flaskUpgrade.interactEligible) {
        std::cerr<<"Pickup context: distance="<<std::hypot(p[0]-game.Snapshot().playerX,p[2]-game.Snapshot().playerZ)
            <<" zone="<<unsigned(game.Snapshot().worldRoute.current)<<" line="<<unsigned(game.Snapshot().chapterDialogue.line)<<'\n';
        Check(false,"reached dry approach offers actual facing/reach pickup");return;
    }
    for(int mode=0;mode<4;++mode) {
        auto interrupted=game;auto trialInput=input;
        if(mode==0)trialInput.guardHeld=true;
        if(mode==1)trialInput.paused=true;
        if(mode==2)trialInput.yawRadians+=3.14159265f;
        if(mode==3)++trialInput.commands.attack;
        ++trialInput.commands.interact;tick(interrupted,trialInput);
        Check(!interrupted.Snapshot().healingFlask.resources.upgraded,
              "guard/pause/looking away/attack rejects contextual pickup without consuming resources");
        trialInput.guardHeld=trialInput.paused=false;trialInput.yawRadians=input.yawRadians;tick(interrupted,trialInput);
        Check(!interrupted.Snapshot().healingFlask.resources.upgraded,"rejected or paused pickup never queues for later");
    }
    {
        auto occupied=game;auto trialInput=input;++trialInput.commands.drinkFlask;tick(occupied,trialInput,25);
        ++trialInput.commands.interact;tick(occupied,trialInput);
        Check(!occupied.Snapshot().healingFlask.resources.upgraded && occupied.Snapshot().healingFlask.resources.charges==1,
              "interact cancels drink without collecting through the occupied hand return or spending a charge");
        tick(occupied,trialInput,100);
        Check(!occupied.Snapshot().healingFlask.resources.upgraded,"settled hand return never replays rejected pickup");
    }
    {
        auto unavailable=game;auto trialInput=input;
        Check(unavailable.PublishFlaskUpgradeReadiness(token,{8,std::nullopt}) && !unavailable.Snapshot().flaskUpgrade.site,
              "current resource loss withdraws world item and interaction immediately");
        ++trialInput.commands.interact;tick(unavailable,trialInput);
        Check(!unavailable.Snapshot().healingFlask.resources.upgraded &&
              !unavailable.PublishFlaskUpgradeReadiness(token,{7,site}) &&
              unavailable.PublishFlaskUpgradeReadiness(token,{8,site}),
              "old resource callback cannot rearm withdrawn pickup; current receipt restores without awarding it");
        tick(unavailable,trialInput);
        Check(!unavailable.Snapshot().healingFlask.resources.upgraded,"restoration cannot replay the rejected pickup edge");
    }
    const auto before=game.Snapshot();const auto revision=game.CampaignBoundaryRevision();
    ++input.commands.interact;tick(game,input);
    Check(game.Snapshot().healingFlask.resources==gameplay::healing::FlaskResources{true,1} &&
          !game.Snapshot().flaskUpgrade.site && game.Snapshot().playerVitals.vitality==before.playerVitals.vitality &&
          game.Snapshot().playerVitals.halfHeart==before.playerVitals.halfHeart &&
          game.Snapshot().flaskHandReturn==before.flaskHandReturn &&
          game.Snapshot().heldItems[0].parentMode==before.heldItems[0].parentMode &&
          game.Snapshot().interaction.heldLightKind==before.interaction.heldLightKind &&
          game.CampaignBoundaryRevision()==revision,"fresh pickup removes only world entitlement with exact health/charges/light/hand and no eager saved-boundary rewrite");
    ++input.commands.interact;tick(game,input,3);
    Check(game.Snapshot().healingFlask.resources==gameplay::healing::FlaskResources{true,1},"repeated input cannot stack capacity or refill");
    if(!walk(game,input,end.x,end.z)){Check(false,"pickup can return through unchanged contact to real F04 save anchor");return;}
    input.yawRadians=original.yaw;tick(game,input,20);
    const auto saved=game.CaptureAuthoredCampaignBoundary(cp::CheckpointId::ForestEndpoint);
    if(!saved) {
        const auto& s=game.Snapshot();
        std::cerr<<"Pickup save: player="<<s.playerX<<','<<s.playerZ<<" speed="<<s.playerMovementSpeedMetresPerSecond
            <<" kit="<<s.chapterCompanion.x<<','<<s.chapterCompanion.z<<" walking="<<s.chapterCompanion.walking
            <<" waypoint="<<s.chapterCompanion.waypoint<<" line="<<unsigned(s.chapterDialogue.line)
            <<" charges="<<s.healingFlask.resources.charges<<" upgraded="<<s.healingFlask.resources.upgraded<<'\n';
    }
    Check(saved && saved->flask==gameplay::healing::FlaskResources{true,1},"earned save captures actual acquired entitlement and exact charge count");
    if(saved) {
        Check(restore(game,*saved),"saved upgrade restores through existing campaign transaction");tick(game,input);
        const auto current=sim::WorldZoneToken{game.Snapshot().worldRoute.generation,sim::WorldZoneId::Lookout};
        Check(!game.PublishFlaskUpgradeReadiness(token,{7,site}) && game.PublishFlaskUpgradeReadiness(current,{1,site}) &&
              !game.Snapshot().flaskUpgrade.site && game.Snapshot().healingFlask.resources==saved->flask,
              "old-world receipts reject and upgraded exact load never resurrects pickup or refills");
        sim::GameSimulation independent(config);Check(restore(independent,original),"separate campaign slot restores its own record");
        const auto otherToken=sim::WorldZoneToken{independent.Snapshot().worldRoute.generation,sim::WorldZoneId::Lookout};
        Check(independent.PublishFlaskUpgradeReadiness(otherToken,{1,site}) && independent.Snapshot().flaskUpgrade.site &&
              independent.Snapshot().healingFlask.resources==original.flask && game.Snapshot().healingFlask.resources.upgraded,
              "one slot's acquired upgrade never grants or removes another slot's item/resources");
        ++input.commands.rest;tick(game,input,121);
        Check(game.Snapshot().healingFlask.resources==gameplay::healing::FlaskResources{true,3},"only deliberate earned Rest fills third slot");
    }
    Check(restore(game,original),"older same-slot record may legitimately rewind upgrade");tick(game,input);
    const auto rewind=sim::WorldZoneToken{game.Snapshot().worldRoute.generation,sim::WorldZoneId::Lookout};
    Check(game.PublishFlaskUpgradeReadiness(rewind,{1,site}) && game.Snapshot().flaskUpgrade.site &&
          game.Snapshot().healingFlask.resources==original.flask,"exact older load restores item and saved resources, without free charges");
}

void TestNativeTreePairAndAppend()
{
    Check(gameplay::simulation::kForestTreePlacementContract.size() >= 64u,
          "chapter woodland requires an authored near/mid stand rather than ten isolated demonstration trees");
    std::string diagnostic;
    StaticMeshAsset owner = LoadCollapse(diagnostic);
    if (owner.vertices.empty()) return;
    const auto oldVertices = owner.vertices;
    const auto oldIndices = owner.indices;
    const auto oldMaterials = owner.materials.size();
    const auto oldPrimitives = owner.primitives.size();

    ForestDressingBuildReport report;
    const bool appended = AppendPreparedForestDressing(kRoot / "assets", owner, report, diagnostic);
    Check(appended, diagnostic.empty() ? "prepared tree pair imports and appends to the existing static owner"
                                      : diagnostic.c_str());
    if (!appended) {
        for (const auto& tree : gameplay::simulation::kForestTreePlacementContract)
            if (!gameplay::simulation::ResolveWorldRouteSupport(tree.x,tree.z).grounded)
                std::cerr << "Unbacked placement: " << tree.x << ", " << tree.z << '\n';
        return;
    }
    PrintForestDigest("ribbon",owner,report);
    Check(report.addedTriangles == 323264u && report.addedIndices == 323264u * 3u,
          "64 authored-scale instances contribute 32 LOD1 pine and 32 LOD1 alder triangle costs");
    Check(report.placedInstances == 64u && report.addedPrimitives == 4u && report.addedMaterials == 4u,
          "64 tree placements share exactly four material-family groups on the existing owner");
    Check(owner.primitives.size() == oldPrimitives + 4u && owner.materials.size() == oldMaterials + 4u,
          "forest adds no asset owner and stays within four appended materials and primitives");
    Check(owner.primitives.size() <= 32u && owner.materials.size() <= 32u,
          "existing shared 32 primitive/material limits remain intact");
    Check(owner.vertices.size() == oldVertices.size() + report.addedVertices &&
              owner.indices.size() == oldIndices.size() + report.addedIndices,
          "append report accounts for each forest vertex and index");
    Check(owner.triangleRegions.size() == owner.indices.size()/3u &&
              std::count(owner.triangleRegions.begin(), owner.triangleRegions.end(),
                  StaticTriangleRegion::ExteriorDressing) == static_cast<std::ptrdiff_t>(report.addedTriangles),
          "every prepared tree triangle has exterior ownership while the existing prefix stays shared");
    Check(std::memcmp(owner.vertices.data(), oldVertices.data(), oldVertices.size() * sizeof(oldVertices[0])) == 0 &&
              std::equal(oldIndices.begin(), oldIndices.end(), owner.indices.begin()),
          "existing collapsed-owner geometry and index prefix remain byte-identical");
    Check(FiniteBounds(report.addedBounds), "combined forest world bounds are finite and ordered");

    constexpr std::array<std::string_view, 4u> families{{
        "ForestBark", "ForestPine", "ForestMoss", "ForestAlder"}};
    constexpr std::array<std::int32_t, 4u> groups{{0, 1, 2, 3}};
    for (std::size_t i = 0u; i < families.size(); ++i)
    {
        const auto found = std::find_if(owner.materials.begin() + static_cast<std::ptrdiff_t>(oldMaterials),
            owner.materials.end(), [family = families[i]](const StaticMaterial& material) {
                return material.name == family;
            });
        Check(found != owner.materials.end(), "canonical forest material family is present");
        if (found == owner.materials.end()) continue;
        Check(found->deferTextureAllocation && found->textureGroup == groups[i] &&
                  found->baseColorTexture >= 0 && found->emissiveTexture < 0,
              "forest family uses its stable deferred atlas group without emissive sampling");
        Check((i == 0u) == (found->normalTexture >= 0) &&
                  (i == 0u) == (found->ormTexture >= 0),
              "only source-mapped bark carries original normal and roughness/ORM maps");
        Check(found->metallicFactor == 0.0f && found->transmissionFactor == 0.0f &&
                  found->emissiveFactor == std::array<float, 3u>{},
              "tree material stays opaque, dielectric, and non-emissive");
        const auto& primitive = owner.primitives[oldPrimitives + i];
        Check(primitive.materialIndex < owner.materials.size() &&
                  owner.materials[primitive.materialIndex].name == families[i] &&
                  primitive.indexCount > 0u && primitive.indexCount % 3u == 0u,
              "one bounded imported primitive is grouped for each tree material family");
    }

    std::size_t pineCount = 0u;
    std::size_t alderCount = 0u;
    for (std::size_t i = 0u; i < report.placements.size(); ++i)
    {
        const auto& placement = report.placements[i];
        const auto& contract = gameplay::simulation::kForestTreePlacementContract[i];
        Check(placement.asset != nullptr && FiniteBounds(placement.worldBounds) &&
                  FiniteBounds(placement.trunkBounds),
              "each tree has finite world and bark/trunk bounds");
        if (placement.asset == nullptr) continue;
        const auto expectedSpecies = contract.species == gameplay::simulation::ForestTreeSpecies::Pine
            ? std::string_view("pine") : std::string_view("alder");
        if (std::string_view(placement.asset) == "pine") ++pineCount;
        if (std::string_view(placement.asset) == "alder") ++alderCount;
        const auto support = gameplay::simulation::ResolveWorldRouteSupport(contract.x, contract.z);
        Check(support.grounded && Near(placement.supportY, support.worldY) &&
                  std::string_view(placement.asset) == expectedSpecies &&
                  Near(placement.origin[0], contract.x) && Near(placement.origin[2], contract.z) &&
                  Near(placement.yawRadians, contract.yawRadians) &&
                  Near(placement.worldBounds.minimum[1]+contract.rootBurialMetres, support.worldY),
              "rendered tree uses the shared authored species, position, yaw, and resolved ground support");
        const float height = placement.worldBounds.maximum[1] - placement.worldBounds.minimum[1];
        const float expectedHeight = std::string_view(placement.asset) == "pine" ? 8.690f : 8.478f;
        Check(Near(height, expectedHeight, 0.025f),
              "tree retains its authored 8.69m pine or 8.48m alder scale");
        Check(Near(placement.trunkBounds.minimum[0], contract.trunkMinX, 0.002f) &&
                  Near(placement.trunkBounds.minimum[2], contract.trunkMinZ, 0.002f) &&
                  Near(placement.trunkBounds.maximum[0], contract.trunkMaxX, 0.002f) &&
                  Near(placement.trunkBounds.maximum[2], contract.trunkMaxZ, 0.002f),
              "native imported bark bounds match the shared runtime/simulation collision contract");
        for (std::size_t j = 0u; j < i; ++j)
            Check(!OverlapXZ(placement.trunkBounds, report.placements[j].trunkBounds),
                  "measured bark/trunk AABBs remain separated between adjacent placements");
    }
    Check(pineCount == 32u && alderCount == 32u,
          "the woodland balances the original pine and alder silhouettes");
    const auto& collisionTrunks = gameplay::simulation::WorldRouteForestTrunks();
    Check(collisionTrunks.size() == gameplay::simulation::kForestTreePlacementContract.size(),
          "simulation exposes one shared collision trunk for each rendered tree");
    for (std::size_t i = 0u; i < report.placements.size() && i < collisionTrunks.size(); ++i)
    {
        const auto& placement = report.placements[i];
        const auto& collision = collisionTrunks[i];
        Check(Near(collision.minimum[0], placement.trunkBounds.minimum[0], 0.002f) &&
                  Near(collision.minimum[2], placement.trunkBounds.minimum[2], 0.002f) &&
                  Near(collision.maximum[0], placement.trunkBounds.maximum[0], 0.002f) &&
                  Near(collision.maximum[2], placement.trunkBounds.maximum[2], 0.002f) &&
                  Near(collision.minimum[1], placement.supportY) &&
                  Near(collision.maximum[1], placement.supportY + 2.0f),
              "simulation blocker uses the same measured imported bark bounds and vertical interval");

        const float trunkZ = (placement.trunkBounds.minimum[2] + placement.trunkBounds.maximum[2]) * 0.5f;
        const float supportY = placement.supportY + 0.1f;
        const bool blocked = !gameplay::simulation::WorldRouteBlockoutMovementClear(
            placement.trunkBounds.minimum[0] - 0.5f, trunkZ,
            placement.trunkBounds.maximum[0] + 0.5f, trunkZ,
            supportY, 0.30f, true);
        Check(blocked, "a swept player capsule cannot pass through the native tree trunk");
        const bool canopyPasses = gameplay::simulation::WorldRouteBlockoutMovementClear(
            placement.trunkBounds.minimum[0] - 0.5f, trunkZ,
            placement.trunkBounds.maximum[0] + 0.5f, trunkZ,
            placement.supportY + 2.1f, 0.30f, true);
        Check(canopyPasses, "tree foliage and upper branches above the two-metre trunk remain visual contributors");
    }
    for (std::size_t i = 2u; i + 1u < gameplay::simulation::kWorldRoutePoints.size(); ++i)
    {
        const auto& from = gameplay::simulation::kWorldRoutePoints[i];
        const auto& to = gameplay::simulation::kWorldRoutePoints[i + 1u];
        Check(gameplay::simulation::WorldRouteBlockoutMovementClear(
                  from.x, from.z, to.x, to.z, from.y, 0.30f, true),
              "the authored route capsule sweep remains clear between forest blockers");
    }

    ForestDressingBuildReport duplicate;
    const auto countBeforeDuplicate = owner.vertices.size();
    Check(!AppendPreparedForestDressing(kRoot / "assets", owner, duplicate, diagnostic) &&
              owner.vertices.size() == countBeforeDuplicate,
          "an accidental repeated append is rejected without mutating the existing owner");
}

void TestCleanFailures()
{
    std::string diagnostic;
    StaticMeshAsset owner = LoadCollapse(diagnostic);
    if (owner.vertices.empty()) return;
    const auto oldVertices = owner.vertices;
    const auto oldIndices = owner.indices;
    ForestDressingBuildReport report;
    Check(!AppendPreparedForestDressing(kRoot / "missing-forest-root", owner, report, diagnostic) &&
              std::memcmp(owner.vertices.data(), oldVertices.data(), oldVertices.size() * sizeof(oldVertices[0])) == 0 &&
              owner.indices == oldIndices,
          "missing runtime payload fails cleanly without a partial append");

    StaticMeshAsset crowded = LoadCollapse(diagnostic);
    if (crowded.vertices.empty()) return;
    crowded.materials.resize(29u, crowded.materials.front());
    const auto crowdedVertices = crowded.vertices;
    Check(!AppendPreparedForestDressing(kRoot / "assets", crowded, report, diagnostic) &&
              crowded.vertices.size() == crowdedVertices.size() &&
              std::memcmp(crowded.vertices.data(), crowdedVertices.data(),
                          crowdedVertices.size() * sizeof(crowdedVertices[0])) == 0,
          "four-group admission fails before geometry mutation when the shared 32-material cap would overflow");
}

void TestPreparedInstanceBounds(const PreparedForestDressing& prepared)
{
    std::array<ForestDressingBounds, gameplay::simulation::kForestTreePlacementContract.size()> measured{};
    std::string diagnostic="unreplaced diagnostic";
    const bool accepted=MeasurePreparedForestInstanceBounds(prepared,measured,diagnostic);
    Check(accepted && diagnostic.empty(),"whole-instance bounds publish all original64 with a cleared diagnostic");
    if(!accepted)return;
    bool nonidentity=false;
    for(std::size_t i=0;i<prepared.placements.size();++i) {
        const auto& placement=prepared.placements[i];const auto& master=prepared.masters[placement.masterIndex];
        const float c=std::cos(placement.yawRadians),s=std::sin(placement.yawRadians);
        nonidentity=nonidentity || (std::abs(c)>.1f && std::abs(s)>.1f);
        bool enclosed=FiniteBounds(measured[i]);
        const auto contains=[&](float x,float y,float z,bool strict) {
            // Independently evaluate ordinary and fused/reassociated float
            // matrix paths, rather than accepting a tolerance at the boundary.
            const std::array<std::array<float,3>,3> world{{
                {{c*x+s*z+placement.origin[0],y+placement.origin[1],-s*x+c*z+placement.origin[2]}},
                {{std::fma(c,x,std::fma(s,z,placement.origin[0])),y+placement.origin[1],
                  std::fma(-s,x,std::fma(c,z,placement.origin[2]))}},
                {{std::fma(s,z,std::fma(c,x,placement.origin[0])),y+placement.origin[1],
                  std::fma(c,z,std::fma(-s,x,placement.origin[2]))}}}};
            for(const auto& point:world)for(std::size_t axis=0;axis<3;++axis)
                enclosed=enclosed && std::isfinite(point[axis]) &&
                    (strict?measured[i].minimum[axis]<point[axis]:measured[i].minimum[axis]<=point[axis]) &&
                    (strict?point[axis]<measured[i].maximum[axis]:point[axis]<=measured[i].maximum[axis]);
        };
        for(const auto& vertex:master.vertices)contains(vertex.position[0],vertex.position[1],vertex.position[2],false);
        // All eight AABB corners, including unoccupied extremes, must have an
        // outward reserve under nonidentity rotations and translation rounding.
        for(unsigned corner=0;corner<8;++corner)
            contains((corner&1)?master.bounds.maximum[0]:master.bounds.minimum[0],
                     (corner&2)?master.bounds.maximum[1]:master.bounds.minimum[1],
                     (corner&4)?master.bounds.maximum[2]:master.bounds.minimum[2],true);
        Check(enclosed,"reserved world AABB encloses every actual vertex and float-transformed local boundary corner");
    }
    Check(nonidentity,"instance bounds witnesses include genuine mixed-axis yaw transforms");
    const auto retained=measured;
    const auto unchanged=[&]() {
        for(std::size_t i=0;i<measured.size();++i)
            if(measured[i].minimum!=retained[i].minimum || measured[i].maximum!=retained[i].maximum)return false;
        return true;
    };
    for(unsigned mutation=0;mutation<12;++mutation) {
        auto invalid=prepared;
        if(mutation==0)invalid.masters[0].vertices.clear();
        if(mutation==1)invalid.masters[1].indices.clear();
        if(mutation==2)invalid.masters[1].indices.back()=UINT32_MAX;
        if(mutation==3)invalid.masters[0].vertices[0].position[2]=NAN;
        if(mutation==4)invalid.masters[1].bounds.maximum[0]=INFINITY;
        if(mutation==5)invalid.placements.back().masterIndex=invalid.masters.size();
        if(mutation==6)invalid.placements.back().yawRadians=NAN;
        if(mutation==7)invalid.placements.back().origin[0]=INFINITY;
        if(mutation==8)invalid.masters[1].primitives.back().vertexOffset=UINT32_MAX;
        if(mutation==9)invalid.masters[0].primitives[0].indexCount=0;
        if(mutation==10)invalid.masters[0].bounds.minimum[0]+=.001f;
        if(mutation==11) {
            auto& placement=invalid.placements.back();
            placement.supportY=std::numeric_limits<float>::max();
            placement.origin[1]=placement.supportY-invalid.masters[placement.masterIndex].bounds.minimum[1]-
                gameplay::simulation::kForestTreePlacementContract.back().rootBurialMetres;
        }
        Check(!MeasurePreparedForestInstanceBounds(invalid,measured,diagnostic) && !diagnostic.empty() && unchanged(),
              "empty, malformed, non-finite or overflowing instance data rejects atomically without replacing prior64 bounds");
    }
    Check(MeasurePreparedForestInstanceBounds(prepared,measured,diagnostic) && diagnostic.empty() && unchanged(),
          "immutable prepared instance bounds reproduce exactly after rejected requests");
}

void TestPreparedMasterOwnership()
{
    std::string diagnostic;
    std::shared_ptr<const PreparedForestDressing> prepared;
    Check(PrepareForestDressing(kRoot/"assets",prepared,diagnostic),
          "canonical preparation admits the existing masters and rigid placements");
    if(!prepared)return;
    TestPreparedInstanceBounds(*prepared);
    std::size_t triangles=0,pines=0,alders=0;
    for(const auto& master:prepared->masters)triangles+=master.indices.size()/3u;
    for(const auto& placement:prepared->placements) {
        Check(placement.masterIndex<prepared->masters.size(),"each rigid placement references an owned canonical master");
        if(placement.masterIndex==0)++pines;else if(placement.masterIndex==1)++alders;
    }
    Check(triangles==10102 && pines==32 && alders==32,
          "preparation owns only two local payloads while retaining all 64 placement records");
    const auto retained=prepared;
    Check(!PrepareForestDressing(kRoot/"missing-forest-root",prepared,diagnostic) && prepared==retained,
          "failed preparation preserves the prior immutable owned handle");
    prepared.reset();
    auto explicitOwner=LoadCollapse(diagnostic),wrappedOwner=explicitOwner;
    ForestDressingBuildReport explicitReport,wrappedReport;
    Check(AppendPreparedForestDressing(*retained,explicitOwner,explicitReport,diagnostic) &&
          AppendPreparedForestDressing(kRoot/"assets",wrappedOwner,wrappedReport,diagnostic) &&
          ForestRepresentationDigest(explicitOwner,explicitReport)==ForestRepresentationDigest(wrappedOwner,wrappedReport),
          "retained canonical handle outlives its original reference and reproduces the complete compatibility bake");
    for(unsigned mutation=0;mutation<7;++mutation) {
        auto invalid=*retained;
        if(mutation==0)invalid.placements[0].masterIndex=invalid.masters.size();
        if(mutation==1)invalid.placements[0].origin[1]+=.1f;
        if(mutation==2)invalid.primitiveFamilies[0][0]=255;
        if(mutation==3)invalid.masters[0].indices[0]=UINT32_MAX;
        if(mutation==4)invalid.masters[0].primitives[0].indexCount=0;
        if(mutation==5)invalid.masters[0].primitives[0].indexCount=1;
        if(mutation==6)invalid.masters[0].primitives[0].indexCount=2;
        auto owner=LoadCollapse(diagnostic);ForestDressingBuildReport report;
        const auto indices=owner.indices;
        const auto vertices=owner.vertices;
        Check(!AppendPreparedForestDressing(invalid,owner,report,diagnostic) && owner.indices==indices &&
              owner.vertices.size()==vertices.size() &&
              std::memcmp(owner.vertices.data(),vertices.data(),vertices.size()*sizeof(vertices.front()))==0 &&
              report.addedVertices==0 && report.placedInstances==0,
              "invalid canonical master/transform/mapping fails without mutating the existing owner or publishing a report");
    }
}

void TestF01Supplement(ForestDressingSharedLayout layout,
                       const gameplay::simulation::TriangleSupportSurface& terrain)
{
    // Copy only the shared ownership handle/ranges; never duplicate either master.
    const auto control=layout;
    const auto original64=layout.prepared->placements;
    const std::array vertexPointers{layout.prepared->masters[0].vertices.data(),layout.prepared->masters[1].vertices.data()};
    const std::array indexPointers{layout.prepared->masters[0].indices.data(),layout.prepared->masters[1].indices.data()};
    std::string diagnostic;
    Check(layout.supplementalPlacements.empty(),"existing64 shared control has no implicit background supplement");
    Check(PrepareF01BackgroundForestDressing(layout,terrain,diagnostic),
          diagnostic.empty()?"the exact twelve-root F01 authoring candidate admits against native terrain":diagnostic);
    if(layout.supplementalPlacements.size()!=12) {Check(false,"F01 publishes exactly twelve complete receipts");return;}
    struct Expected {std::size_t master;float x,z,yaw;};
    const std::array<Expected,12> expected{{
        {0,-39,-37,.2f},{1,-30,-36,1.1f},{0,-47,-33,2.f},{0,-54,-26,.8f},
        {1,-58,-17,2.5f},{0,-57,-8,1.7f},{0,-42,-45,1.4f},{0,-29,-44,2.9f},
        {1,-55,-39,.4f},{0,-64,-30,2.4f},{0,-67,-17,1.f},{1,-66,-5,3.1f}}};
    std::size_t samples=0,pines=0,alders=0,exposed=0;float maximumBurial=0,worstGap=-1000;
    for(std::size_t i=0;i<expected.size();++i) {
        const auto& receipt=layout.supplementalPlacements[i];const auto& p=receipt.placement;const auto& e=expected[i];
        Check(p.masterIndex==e.master && p.origin[0]==e.x && p.origin[2]==e.z && p.yawRadians==e.yaw,
              "F01 authoring roots retain exact approved positions/yaws/master references");
        if(p.masterIndex>=2)continue;
        const auto& source=layout.prepared->masters[p.masterIndex];const auto centre=terrain.Query(p.origin[0],p.origin[2]);
        Check(centre.found && centre.worldY==p.supportY && std::isfinite(receipt.rootBurialMetres) &&
              receipt.rootBurialMetres>=0 && receipt.rootBurialMetres<=.65f && receipt.rootTipSamples>=18 &&
              receipt.rootBurialMetres==p.supportY-source.bounds.minimum[1]-p.origin[1],
              "new authoring burial is actually measured, bounded and separate from the original collision receipts");
        Check(FiniteBounds(receipt.worldBounds) && FiniteBounds(receipt.trunkBounds) &&
              receipt.trunkBounds.minimum[1]>=p.supportY-.0001f && receipt.trunkBounds.maximum[1]<=p.supportY+2.f+.0001f &&
              Near(receipt.worldBounds.maximum[1]-receipt.worldBounds.minimum[1],source.bounds.maximum[1]-source.bounds.minimum[1]),
              "measured world/trunk bounds preserve rigid tree height and the existing two-metre clipped bark slab");
        const float c=std::cos(p.yawRadians),s=std::sin(p.yawRadians);std::size_t rootSamples=0;
        for(const auto& vertex:source.vertices) {
            const auto& v=vertex.position;if(v[1]>source.bounds.minimum[1]+.02f)continue;
            const auto ground=terrain.Query(p.origin[0]+c*v[0]+s*v[2],p.origin[2]-s*v[0]+c*v[2]);
            Check(ground.found,"every supplemental imported root tip has native terrain support");
            if(!ground.found)continue;
            const float gap=p.origin[1]+v[1]-ground.worldY;
            worstGap=std::max(worstGap,gap);if(gap>-.019f)++exposed;
            ++rootSamples;++samples;
        }
        Check(rootSamples==receipt.rootTipSamples,"new root-tip count certifies actual imported vertices, not a desired count");
        maximumBurial=std::max(maximumBurial,receipt.rootBurialMetres);
        if(p.masterIndex==0)++pines;else ++alders;
    }
    bool originalsExact=layout.prepared==control.prepared && layout.commonPrimitiveCount==control.commonPrimitiveCount;
    for(std::size_t i=0;i<2;++i) originalsExact=originalsExact &&
        layout.masters[i].primitiveOffset==control.masters[i].primitiveOffset &&
        layout.masters[i].primitiveCount==control.masters[i].primitiveCount &&
        layout.masters[i].localBounds.minimum==control.masters[i].localBounds.minimum &&
        layout.masters[i].localBounds.maximum==control.masters[i].localBounds.maximum &&
        layout.prepared->masters[i].vertices.data()==vertexPointers[i] && layout.prepared->masters[i].indices.data()==indexPointers[i];
    for(std::size_t i=0;i<original64.size();++i) {
        const auto& a=original64[i];const auto& b=layout.prepared->placements[i];
        originalsExact=originalsExact && a.masterIndex==b.masterIndex && a.origin==b.origin &&
            std::bit_cast<std::uint32_t>(a.yawRadians)==std::bit_cast<std::uint32_t>(b.yawRadians) &&
            std::bit_cast<std::uint32_t>(a.supportY)==std::bit_cast<std::uint32_t>(b.supportY);
    }
    Check(originalsExact && samples==936 && exposed==0 && pines==8 && alders==4 &&
          control.supplementalPlacements.empty() && gameplay::simulation::kForestTreePlacementContract.size()==64,
          "the diagnostic76 population reuses two unchanged masters and original64, without publishing replacement collision");
    const auto receipts=layout.supplementalPlacements;
    Check(!PrepareF01BackgroundForestDressing(layout,terrain,diagnostic) && layout.supplementalPlacements.size()==receipts.size(),
          "repeated supplement admission rejects rather than multiplying background references");
    for(std::size_t i=0;i<receipts.size();++i) {
        const auto& a=receipts[i];const auto& b=layout.supplementalPlacements[i];
        Check(a.placement.origin==b.placement.origin && a.placement.yawRadians==b.placement.yawRadians &&
              a.placement.masterIndex==b.placement.masterIndex && a.placement.supportY==b.placement.supportY &&
              a.worldBounds.minimum==b.worldBounds.minimum && a.worldBounds.maximum==b.worldBounds.maximum &&
              a.trunkBounds.minimum==b.trunkBounds.minimum && a.trunkBounds.maximum==b.trunkBounds.maximum &&
              a.rootBurialMetres==b.rootBurialMetres && a.rootTipSamples==b.rootTipSamples,
              "rejected duplicate keeps every prior diagnostic receipt field intact");
    }
    using Surface=gameplay::simulation::TriangleSupportSurface;
    const auto patch=[&](float x,float z,float radius,float slope) {
        const Surface::Point a{x-radius,-slope*radius,z-radius},b{x-radius,-slope*radius,z+radius},
            c{x+radius,slope*radius,z-radius},d{x+radius,slope*radius,z+radius};
        const std::array<Surface::Triangle,2> triangles{{{{a,b,c}},{{c,b,d}}}};
        return Surface::Build(triangles,diagnostic);
    };
    for(unsigned scenario=0;scenario<3;++scenario) {
        const auto surface=scenario==0?patch(-39,-37,4,0):scenario==1?patch(-39,-37,.01f,0):patch(0,0,100,2);
        Check(bool(surface),"supplement negative fixture has a valid immutable surface");if(!surface)continue;
        auto candidate=control;
        Check(!PrepareF01BackgroundForestDressing(candidate,*surface,diagnostic) && candidate.supplementalPlacements.empty() &&
              candidate.prepared==control.prepared && candidate.masters[0].primitiveOffset==control.masters[0].primitiveOffset,
              "partial/missing-footprint/excessive-burial failures publish no supplement or master replacement");
        if(scenario==0)Check(diagnostic.find("centre support at 1")!=std::string::npos,
              "the staged first root cannot leak when a later root has no support");
    }
    const auto flat=patch(0,0,100,0);
    if(flat) {
        auto authoring=control;
        Check(PrepareF01BackgroundForestDressing(authoring,*flat,diagnostic) && authoring.supplementalPlacements.size()==12,
              "new roots use their measured authoring burial instead of an invented prior collision receipt");
        auto retained=control.prepared;
        Check(!PrepareForestDressing(kRoot/"assets",retained,diagnostic,flat.get()) && retained==control.prepared &&
              diagnostic.find("collision receipt must match within 2mm")!=std::string::npos,
              "original64 still rejects changed support even when the root fit alone would satisfy the maximum burial guard");
    }
    auto missing=control;missing.prepared.reset();
    Check(!PrepareF01BackgroundForestDressing(missing,terrain,diagnostic) && missing.supplementalPlacements.empty(),
          "supplement cannot manufacture absent immutable master ownership");
    std::cout<<"F01_SUPPLEMENT_CPU roots="<<layout.supplementalPlacements.size()<<" pine="<<pines<<" alder="<<alders
        <<" rootTipSamples="<<samples<<" exposed="<<exposed<<" maximumBurial="<<maximumBurial<<" maximumGap="<<worstGap
        <<"; diagnostic composition only, collision/adoption unadmitted\n";
    auto grouped=control;
    Check(PrepareF01BackgroundForestDressing(grouped,terrain,diagnostic,F01BackgroundLayout::GroupedR4),
          diagnostic.empty()?"three bounded F01 stands ground against actual terrain":diagnostic);
    const std::array<Expected,12> clustered{{
        {0,-39,-34,.2f},{1,-42,-36,1.1f},{0,-37,-39,2.f},{0,-43,-41,.8f},
        {1,-54,-17,2.5f},{0,-57,-20,1.7f},{0,-58,-14,1.4f},{0,-61,-18,2.9f},
        {1,-53,-32,.4f},{0,-57,-34,2.4f},{0,-58,-30,1.f},{1,-60,-36,3.1f}}};
    Check(grouped.supplementalPlacements.size()==clustered.size() && grouped.prepared==control.prepared,
          "grouping retains twelve references and immutable original64/master ownership");
    float groupedBurial=0;std::size_t groupedTips=0;
    for(std::size_t i=0;i<grouped.supplementalPlacements.size() && i<clustered.size();++i) {
        const auto& r=grouped.supplementalPlacements[i];const auto& e=clustered[i];
        Check(r.placement.masterIndex==e.master && r.placement.origin[0]==e.x && r.placement.origin[2]==e.z &&
              r.placement.yawRadians==e.yaw && r.rootTipSamples>=18 && r.rootBurialMetres>=0 &&
              r.rootBurialMetres<=.65f && FiniteBounds(r.worldBounds) && FiniteBounds(r.trunkBounds),
              "each grouped stand has its exact root and measured bounded footprint");
        groupedBurial=std::max(groupedBurial,r.rootBurialMetres);groupedTips+=r.rootTipSamples;
    }
    std::cout<<"F01_GROUPED_R4 roots="<<grouped.supplementalPlacements.size()<<" rootTipSamples="<<groupedTips
        <<" maximumBurial="<<groupedBurial<<"; collision/adoption unadmitted\n";
    auto invalid=control;
    Check(!PrepareF01BackgroundForestDressing(invalid,terrain,diagnostic,static_cast<F01BackgroundLayout>(99)) &&
          invalid.supplementalPlacements.empty(),"unknown composition cannot silently publish/truncate roots");
}

void TestSharedMasterPacking()
{
    std::string diagnostic;
    auto owner=LoadCollapse(diagnostic);
    std::shared_ptr<const gameplay::simulation::TriangleSupportSurface> terrain;
    TombDressingBuildReport tomb;GraveyardDressingReport graveyard;
    std::shared_ptr<const PreparedForestDressing> prepared;
    const bool base=AppendPreparedTombDressing(kRoot/"assets",owner,tomb,diagnostic) &&
        AppendChapterTerrain(kRoot/"assets",owner,terrain,diagnostic) &&
        AppendPreparedGraveyard(kRoot/"assets",owner,terrain,graveyard,diagnostic) &&
        AppendBellwetherShell(kRoot/"assets",owner,terrain,diagnostic) &&
        PrepareForestDressing(kRoot/"assets",prepared,diagnostic,terrain.get());
    Check(base,diagnostic.empty()?"shared master proof prepares the same real chapter and root-fitted snapshot":diagnostic);
    if(!base)return;
    TestPreparedInstanceBounds(*prepared);
    const auto beforeSeed=owner;
    Check(SeedPreparedForestMaterialFamilies(*prepared,owner,diagnostic),"shared forest seeds only the canonical four material rows");
    Check(owner.materials.size()==beforeSeed.materials.size()+4 && owner.vertices.size()==beforeSeed.vertices.size() &&
          std::memcmp(owner.vertices.data(),beforeSeed.vertices.data(),owner.vertices.size()*sizeof(StaticRtVertex))==0 &&
          owner.indices==beforeSeed.indices && owner.triangleRegions==beforeSeed.triangleRegions &&
          owner.primitives.size()==beforeSeed.primitives.size() && owner.nodeTransforms.size()==beforeSeed.nodeTransforms.size() &&
          owner.bounds.minimum==beforeSeed.bounds.minimum && owner.bounds.maximum==beforeSeed.bounds.maximum,
          "material-only seeding adds no baked tree geometry, primitive, node or world-bounds growth");
    const auto seededDigest=ForestRepresentationDigest(owner,{});
    Check(!SeedPreparedForestMaterialFamilies(*prepared,owner,diagnostic) && ForestRepresentationDigest(owner,{})==seededDigest,
          "duplicate seed fails without changing the existing owner");
    auto crowded=beforeSeed;
    while(crowded.materials.size()<29) {auto material=crowded.materials.front();material.name="seed-cap-padding-"+std::to_string(crowded.materials.size());crowded.materials.push_back(material);}
    const auto crowdedDigest=ForestRepresentationDigest(crowded,{});
    Check(!SeedPreparedForestMaterialFamilies(*prepared,crowded,diagnostic) && ForestRepresentationDigest(crowded,{})==crowdedDigest,
          "material-only seed rejects insufficient pre-alias headroom without partial row or geometry publication");
    ForestUnderstoryReport understory;ForestRockReport rocks;ForestDeadwoodReport deadwood;ForestRoadClueReport road;
    const bool commonReady=AppendPreparedForestUnderstory(kRoot/"assets",owner,*terrain,understory,diagnostic) &&
        AppendPreparedForestRocks(kRoot/"assets",owner,terrain,rocks,diagnostic) &&
        AppendPreparedForestDeadwood(kRoot/"assets",owner,terrain,deadwood,diagnostic) &&
        AppendForestRoadClue(kRoot/"assets",owner,terrain,road,diagnostic) &&
        ConsolidateWorldBakedMaterialFamilies(owner,diagnostic);
    Check(commonReady,diagnostic.empty()?"shared proof retains the unchanged non-tree dressing builders":diagnostic);
    if(!commonReady)return;
    const auto common=owner;
    Check(common.primitives.size()==11,"common world keeps eleven material groups including the woven awnings");
    const auto familyTriangles=[&](std::string_view family) {
        std::size_t count=0;
        for(const auto& p:common.primitives)if(common.materials[p.materialIndex].name==family)count+=p.indexCount/3u;
        return count;
    };
    Check(familyTriangles("ForestBark")==deadwood.triangles && familyTriangles("ForestAlder")==understory.triangles &&
          familyTriangles("ForestPine")==0 && familyTriangles("ForestMoss")==0,
          "common Bark/deadwood and Alder/understory survive without any world-baked tree triangles");
    ForestDressingSharedLayout layout;
    Check(AppendPreparedForestMasters(prepared,owner,layout,diagnostic),
          diagnostic.empty()?"two local masters append once after common consolidation":diagnostic);
    if(!layout.prepared)return;
    Check(layout.commonPrimitiveCount==common.primitives.size() && layout.masters[0].primitiveOffset==layout.commonPrimitiveCount && layout.masters[0].primitiveCount==3 &&
          layout.masters[1].primitiveOffset==layout.commonPrimitiveCount+3 && layout.masters[1].primitiveCount==3 && owner.primitives.size()==layout.commonPrimitiveCount+6,
          "common/pine/alder ranges are disjoint, contiguous and cover the full world owner");
    Check(owner.materials.size()==common.materials.size() && owner.sockets.size()==common.sockets.size() &&
          owner.bounds.minimum==common.bounds.minimum && owner.bounds.maximum==common.bounds.maximum &&
          std::memcmp(owner.vertices.data(),common.vertices.data(),common.vertices.size()*sizeof(StaticRtVertex))==0 &&
          std::equal(common.indices.begin(),common.indices.end(),owner.indices.begin()) &&
          std::equal(common.triangleRegions.begin(),common.triangleRegions.end(),owner.triangleRegions.begin()),
          "local masters preserve common world bounds and exact common geometry/provenance prefix without materials");
    auto prefix=owner;
    prefix.vertices.resize(common.vertices.size());prefix.indices.resize(common.indices.size());
    prefix.triangleRegions.resize(common.triangleRegions.size());prefix.primitives.resize(common.primitives.size());
    prefix.nodeTransforms.resize(common.nodeTransforms.size());
    Check(ForestRepresentationDigest(prefix,{})==ForestRepresentationDigest(common,{}),
          "all common material, node, socket, primitive and bounds records remain unchanged");
    std::size_t vertices=common.vertices.size(),indices=common.indices.size();
    for(std::size_t tree=0;tree<2;++tree) {
        const auto& source=prepared->masters[tree];const auto& range=layout.masters[tree];
        Check(range.localBounds.minimum==source.bounds.minimum && range.localBounds.maximum==source.bounds.maximum &&
              std::memcmp(owner.vertices.data()+vertices,source.vertices.data(),source.vertices.size()*sizeof(StaticRtVertex))==0 &&
              std::equal(source.indices.begin(),source.indices.end(),owner.indices.begin()+indices),
              "each appended normalized local master retains exact positions/normals/tangents/UVs/indices and local bounds");
        for(std::size_t i=0;i<3;++i) {
            const auto& p=owner.primitives[range.primitiveOffset+i];const auto& original=source.primitives[i];
            Check(p.vertexOffset==vertices+original.vertexOffset && p.indexOffset==indices+original.indexOffset &&
                  p.indexCount==original.indexCount &&
                  owner.materials[p.materialIndex].name==prepared->materialFamilies[prepared->primitiveFamilies[tree][i]].name &&
                  owner.nodeTransforms[p.nodeTransformIndex].world==std::array<float,16>{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1},
                  "master primitive offsets/materials remap to existing rows with exactly one later rigid instance transform");
        }
        vertices+=source.vertices.size();indices+=source.indices.size();
    }
    Check(owner.vertices.size()==vertices && owner.indices.size()==indices &&
          owner.indices.size()-common.indices.size()==10102u*3u &&
          owner.triangleRegions.size()==owner.indices.size()/3u &&
          std::all_of(owner.triangleRegions.begin()+common.indices.size()/3u,owner.triangleRegions.end(),
              [](auto region){return region==StaticTriangleRegion::ExteriorDressing;}),
          "shared ownership adds exactly 10102 local triangles once, labelled exterior without granting an omission certificate");
    {
        const auto pbr=static_cast<std::uint32_t>(horde::vulkan::raytracing::RtInstanceFlag::StaticPbr);
        using namespace horde::vulkan::raytracing;
        const std::array<StaticRtAssetRegistration,3> ranges{{
            {0,100,pbr,0,&owner,nullptr,RtGeometryRole::Static,0,static_cast<std::uint32_t>(layout.commonPrimitiveCount)},
            {1,101,pbr,0,&owner,nullptr,RtGeometryRole::Static,static_cast<std::uint32_t>(layout.masters[0].primitiveOffset),3},
            {2,102,pbr,0,&owner,nullptr,RtGeometryRole::Static,static_cast<std::uint32_t>(layout.masters[1].primitiveOffset),3}}};
        RtStaticMeshSlot packed,commonPacked;
        const bool packedReady=packed.InitializeSelectedGeometry(ranges,diagnostic) &&
            commonPacked.Initialize(std::array{StaticRtAssetRegistration{0,100,pbr,0,&common}},diagnostic);
        Check(packedReady,diagnostic.empty()?"disjoint ranges pack the same static owner once":diagnostic);
        if(packedReady) {
            Check(packed.Vertices().size()==owner.vertices.size() && packed.Indices()==owner.indices &&
                  packed.PrimitiveMetadata().size()==owner.primitives.size() && packed.Measurements().vertexBytes==owner.vertices.size()*sizeof(StaticRtVertex) &&
                  packed.Materials().size()==commonPacked.Materials().size() &&
                  std::memcmp(packed.Materials().data(),commonPacked.Materials().data(),packed.Measurements().materialBytes)==0 &&
                  packed.TextureArrayCounts().baseColor==commonPacked.TextureArrayCounts().baseColor &&
                  packed.TextureArrayCounts().normal==commonPacked.TextureArrayCounts().normal &&
                  packed.TextureArrayCounts().orm==commonPacked.TextureArrayCounts().orm,
                  "three registered ranges duplicate no vertex/index/material/atlas payload");
            for(std::size_t i=0;i<ranges.size();++i) {
                const auto& row=packed.InstanceMetadata()[i];
                Check(row.primitiveBase==ranges[i].primitiveOffset && row.primitiveCount==ranges[i].primitiveCount,
                      "each BLAS-local index resolves only its common or local-master range");
            }
        }
    }
    const auto immutable=prepared;prepared.reset();
    Check(layout.prepared==immutable && layout.prepared->placements.size()==64,
          "published layout retains the exact const root/terrain placement owner after caller reference retirement");
    auto fullMaterials=common;
    while(fullMaterials.materials.size()<32) {auto m=fullMaterials.materials.front();m.name="capacity-padding-"+std::to_string(fullMaterials.materials.size());fullMaterials.materials.push_back(m);}
    ForestDressingSharedLayout fullLayout;
    Check(AppendPreparedForestMasters(immutable,fullMaterials,fullLayout,diagnostic) && fullMaterials.materials.size()==32,
          "local masters remain appendable at the full pre-alias 32 material rows without six temporary source materials");
    const auto rejects=[&](std::shared_ptr<const PreparedForestDressing> input,StaticMeshAsset invalid,std::string_view label) {
        const auto digest=ForestRepresentationDigest(invalid,{});auto published=layout;
        const bool accepted=AppendPreparedForestMasters(std::move(input),invalid,published,diagnostic);
        bool sameRanges=published.commonPrimitiveCount==layout.commonPrimitiveCount;
        for(std::size_t i=0;i<2;++i)sameRanges=sameRanges &&
            published.masters[i].primitiveOffset==layout.masters[i].primitiveOffset &&
            published.masters[i].primitiveCount==layout.masters[i].primitiveCount &&
            published.masters[i].localBounds.minimum==layout.masters[i].localBounds.minimum &&
            published.masters[i].localBounds.maximum==layout.masters[i].localBounds.maximum;
        Check(!accepted && ForestRepresentationDigest(invalid,{})==digest &&
              published.prepared==layout.prepared && sameRanges,label);
    };
    rejects(nullptr,common,"null immutable source fails without partial owner/layout publication");
    rejects(immutable,owner,"a second shared append fails without growing or replacing the existing owner/layout");
    rejects(immutable,beforeSeed,"missing canonical rows cannot silently allocate replacement master materials");
    auto bad=common;bad.primitives.push_back(bad.primitives.front());
    rejects(immutable,std::move(bad),"unconsolidated common families are rejected before master append");
    bad=common;bad.triangleRegions.push_back(StaticTriangleRegion::Shared);
    rejects(immutable,std::move(bad),"corrupt common provenance rejects without relabelling earlier geometry");
    bad=common;for(auto& m:bad.materials)if(m.name=="ForestBark")m.normalScale+=.1f;
    rejects(immutable,std::move(bad),"changed canonical material factors cannot inherit the prepared master mapping");
    for(unsigned mutation=0;mutation<8;++mutation) {
        auto invalid=std::make_shared<PreparedForestDressing>(*immutable);
        if(mutation==0)invalid->placements[0].origin[1]+=.1f;
        if(mutation==1)invalid->placements[0].masterIndex=2;
        if(mutation==2)invalid->primitiveFamilies[0][0]=255;
        if(mutation==3)invalid->masters[0].indices[0]=UINT32_MAX;
        if(mutation==4)invalid->masters[0].primitives[0].indexCount=1;
        if(mutation==5)invalid->masters[0].bounds.maximum[0]+=.1f;
        if(mutation==6)invalid->masters[0].vertices[0].tangent[0]=NAN;
        if(mutation==7)invalid->masters[0].nodeTransforms[0].world[0]=NAN;
        rejects(std::move(invalid),common,"invalid local source/placement fails atomically while preserving prior immutable publication");
    }
    TestF01Supplement(layout,*terrain);
    std::cout<<"SHARED_FOREST_CPU commonPrimitives="<<layout.commonPrimitiveCount<<" localMasterPrimitives=6 placements="
        <<layout.prepared->placements.size()<<" localTriangles=10102 materials="<<owner.materials.size()
        <<" vertexBytes="<<owner.vertices.size()*sizeof(StaticRtVertex)<<" indexBytes="<<owner.indices.size()*sizeof(std::uint32_t)
        <<"; CPU ownership only, normal omission certificate not inherited\n";
}

template<class Append>
void CheckCorruptForestProvenance(const StaticMeshAsset& owner, Append append)
{
    for (bool excessive : {false, true}) {
        auto invalid = owner;
        if (excessive) invalid.triangleRegions.resize(owner.indices.size()/3u+1u, StaticTriangleRegion::Shared);
        else invalid.triangleRegions.assign(1u, static_cast<StaticTriangleRegion>(9u));
        const auto regions = invalid.triangleRegions;
        Check(!append(invalid) && invalid.indices == owner.indices && invalid.triangleRegions == regions &&
                  invalid.vertices.size() == owner.vertices.size() &&
                  std::memcmp(invalid.vertices.data(), owner.vertices.data(),
                      owner.vertices.size()*sizeof(owner.vertices.front())) == 0 &&
                  invalid.primitives.size() == owner.primitives.size() &&
                  invalid.materials.size() == owner.materials.size() &&
                  invalid.nodeTransforms.size() == owner.nodeTransforms.size(),
              "forest append rejects corrupt ownership before publishing geometry or labels");
    }
}

void TestUnsafeRootFootprintsFailAtomically()
{
    using Surface=gameplay::simulation::TriangleSupportSurface;
    std::string diagnostic;
    const auto& first=gameplay::simulation::kForestTreePlacementContract.front();
    for(bool missing:{false,true}) {
        const float radius=missing ? .01f : 100.f;
        const float slope=missing ? 0.f : 2.f;
        const float x=first.x,z=first.z;
        const Surface::Point a{x-radius,-slope*radius,z-radius};
        const Surface::Point b{x-radius,-slope*radius,z+radius};
        const Surface::Point c{x+radius,slope*radius,z-radius};
        const Surface::Point d{x+radius,slope*radius,z+radius};
        const std::array<Surface::Triangle,2> triangles{{{{a,b,c}},{{c,b,d}}}};
        const auto terrain=Surface::Build(triangles,diagnostic);
        Check(terrain!=nullptr,"root negative fixture has valid native support triangles");
        if(!terrain)continue;
        auto owner=LoadCollapse(diagnostic);
        const auto oldVertices=owner.vertices;
        const auto oldIndices=owner.indices;
        ForestDressingBuildReport report;
        Check(!AppendPreparedForestDressing(kRoot/"assets",owner,report,diagnostic,terrain.get()),
            "missing footprint or excessive burial must reject the placement");
        Check(diagnostic.find(missing ? "missing terrain support" : "needs reauthoring")!=std::string::npos,
            "root failure must identify the actual support/admission problem");
        Check(owner.vertices.size()==oldVertices.size() && owner.indices==oldIndices &&
              std::memcmp(owner.vertices.data(),oldVertices.data(),oldVertices.size()*sizeof(oldVertices[0]))==0,
              "failed root fitting must preserve the original static owner byte-for-byte");
    }
}

void TestNativeTerrainAndTrailClearance()
{
    std::string diagnostic;
    AssetManifest manifest;
    StaticMeshAsset mesh;
    const auto directory = kRoot / "assets/models/world/runtime/chapter-terrain-v1";
    if (!AssetManifest::Load(directory / "asset.manifest.json", manifest, diagnostic) ||
        !StaticMeshAsset::Load(directory / "chapter-terrain-lod0.runtime.glb", manifest, mesh, diagnostic))
    {
        Check(false, diagnostic);
        return;
    }
    const auto surface = PrepareChapterTerrainSurface(mesh, diagnostic);
    Check(surface != nullptr, "native woodland terrain imports for actual grounding");
    if (!surface) return;
    auto owner = LoadCollapse(diagnostic);
    ForestDressingBuildReport report;
    const bool appended = AppendPreparedForestDressing(kRoot / "assets", owner, report, diagnostic, surface.get());
    Check(appended, diagnostic.empty() ? "woodland appends on actual terrain" : diagnostic);
    if (!appended) return;
    PrintForestDigest("native-terrain",owner,report);
    std::array<StaticMeshAsset,2> rootSources;
    for (std::size_t i=0;i<rootSources.size();++i) {
        const auto sourceDirectory=kRoot/"assets/models/world/runtime/forest-tree-pair-v1";
        const auto name=i==0 ? "horde-irregular-pine-v1-lod1.glb" : "horde-upright-alder-v1-lod1.glb";
        Check(AssetManifest::Load(sourceDirectory/"asset.manifest.json",manifest,diagnostic) &&
            StaticMeshAsset::Load(sourceDirectory/name,manifest,rootSources[i],diagnostic),
            "actual native tree source required for footprint regression");
    }
    float worstRootGap=-1000.f;
    std::size_t exposedRoots=0,rootSamples=0;
    for (const auto& placement : report.placements)
    {
        const auto& source=rootSources[std::string_view(placement.asset)=="pine" ? 0 : 1];
        const float c=std::cos(placement.yawRadians),sine=std::sin(placement.yawRadians);
        for (const auto& vertex:source.vertices) {
            const auto& p=vertex.position;
            if(p[1]>source.bounds.minimum[1]+.02f)continue;
            const float x=placement.origin[0]+c*p[0]+sine*p[2];
            const float z=placement.origin[2]-sine*p[0]+c*p[2];
            const auto under=surface->Query(x,z);
            Check(under.found,"root tip must have real terrain underneath");
            if(!under.found)continue;
            const float gap=placement.origin[1]+p[1]-under.worldY;
            worstRootGap=std::max(worstRootGap,gap);++rootSamples;
            if(gap>-.019f)++exposedRoots;
        }
        const auto ground = surface->Query(placement.origin[0], placement.origin[2]);
        Check(ground.found && placement.worldBounds.minimum[1]<=ground.worldY &&
                  ground.worldY-placement.worldBounds.minimum[1]<=.6501f,
              "root burial is bounded against actual native terrain, never the old ribbon");
        Check(!gameplay::traversal::ChapterExteriorMovementClear(*surface,
                  placement.origin[0], placement.origin[2], placement.origin[0], placement.origin[2],
                  ground.worldY, .24f), "native chapter collision rejects entering a rendered trunk");
    }
    std::cout<<"Native root footprint samples="<<rootSamples<<" exposed="<<exposedRoots
             <<" maximum_gap_m="<<worstRootGap<<'\n';
    Check(rootSamples>=64u*18u && exposedRoots==0,
          "all imported root-tip base vertices must embed at least 2cm into the exact terrain");
    // Sweep the full 2.4 m authored clear trail, including player radius, against
    // measured bark boxes. Side foliage can overhang; solids cannot narrow it.
    const auto& route = gameplay::simulation::kWorldRoutePoints;
    for (std::size_t segment = 2; segment + 1 < route.size(); ++segment)
    {
        const auto a = route[segment], b = route[segment + 1];
        for (const auto& tree : gameplay::simulation::kForestTreePlacementContract)
        {
            float enter = 0, leave = 1;
            const auto axis = [&](float start, float end, float low, float high) {
                const float delta = end - start;
                if (std::abs(delta) < 1e-7f) return start >= low && start <= high;
                float t0 = (low - start) / delta, t1 = (high - start) / delta;
                if (t0 > t1) std::swap(t0, t1);
                enter = std::max(enter, t0); leave = std::min(leave, t1);
                return enter <= leave;
            };
            Check(!(axis(a.x,b.x,tree.trunkMinX-1.44f,tree.trunkMaxX+1.44f) &&
                    axis(a.z,b.z,tree.trunkMinZ-1.44f,tree.trunkMaxZ+1.44f)),
                  "new woodland must preserve the 2.4 m trail plus capsule clearance");
        }
    }
}

void TestF01NorthPrototype()
{
    using Surface=gameplay::simulation::TriangleSupportSurface;
    std::string diagnostic;auto owner=LoadCollapse(diagnostic);
    std::shared_ptr<const Surface> terrain;
    GraveyardDressingReport graves;TombDressingBuildReport tomb;
    const bool ready=AppendPreparedTombDressing(kRoot/"assets",owner,tomb,diagnostic) &&
        AppendChapterTerrain(kRoot/"assets",owner,terrain,diagnostic) &&
        AppendPreparedGraveyard(kRoot/"assets",owner,terrain,graves,diagnostic);
    Check(ready,diagnostic.empty()?"prototype imports actual terrain and prior graveyard collision":diagnostic.c_str());if(!ready)return;
    std::shared_ptr<const PreparedForestDressing> roots;
    Check(PrepareForestDressing(kRoot/"assets",roots,diagnostic,terrain.get()),"unchanged64 prepare against native terrain");if(!roots)return;
    const auto originals=roots->placements;
    const auto oldContact=terrain->NonWalkableTriangleCount(),oldSteps=terrain->StepTriangleCount();
    std::shared_ptr<const F01NorthGrovePrototype> grove;
    Check(PrepareF01NorthGrovePrototype(roots,terrain,grove,diagnostic),diagnostic.empty()?"atomic prototype publication":diagnostic.c_str());
    if(!grove)return;
    Check(&grove->Prepared()==roots.get() && grove->Placements().size()==4 && grove->Terrain()!=terrain &&
        grove->Terrain()->TriangleCount()==terrain->TriangleCount() && grove->Terrain()->StepTriangleCount()==oldSteps &&
        terrain->NonWalkableTriangleCount()==oldContact &&
        grove->Terrain()->NonWalkableTriangleCount()==oldContact+grove->CollisionTriangles(),
        "actual bark collision attaches without mutating original ground, steps or prior contact");
    unsigned collided=0;std::size_t tips=0;
    for(std::size_t i=0;i<4;++i) {
        const auto& p=grove->Placements()[i];
        const auto g=terrain->Query(p.placement.origin[0],p.placement.origin[2]);
        const auto h=grove->Terrain()->Query(p.placement.origin[0],p.placement.origin[2]);
        Check(g.found && h.found && h.worldY==g.worldY && p.placement.supportY==g.worldY &&
            p.trunkBounds.minimum[1]>=g.worldY-.0001f && p.trunkBounds.maximum[1]<=g.worldY+2.0001f,
            "visual root and collision height share the same actual imported terrain");
        Check(!gameplay::simulation::ResolveWorldRouteSupport(p.placement.origin[0],p.placement.origin[2]).grounded,
            "prototype fixture is genuinely outside the old narrow support ribbon");
        for(const auto& old:originals)Check(old.origin[0]!=p.placement.origin[0] || old.origin[2]!=p.placement.origin[2],"no duplicate original root");
        for(std::size_t j=0;j<i;++j)Check(grove->Placements()[j].placement.origin!=p.placement.origin,"four prototype roots are unique");
        const float x=p.placement.origin[0],z=p.placement.origin[2];
        const bool blocked=!grove->Terrain()->NonWalkableVolumeClear(x-2,z,x+2,z,g.worldY+.08f,g.worldY+1.6f,.24f);
        collided+=blocked;Check(blocked,"ordinary swept body meets grounded native prototype bark");tips+=p.rootTipSamples;
    }
    Check(collided==4 && tips>=72 && grove->CollisionTriangles()>0,"all four grounded trunks participate in collision");
    Check(std::memcmp(roots->placements.data(),originals.data(),sizeof(originals))==0,"original64 immutable pose/support identity survives preparation");
    auto repeated=grove;
    Check(!PrepareF01NorthGrovePrototype(roots,terrain,repeated,diagnostic) && repeated==grove,"duplicate activation rejects atomically");
    std::shared_ptr<const F01NorthGrovePrototype> rejected;
    Check(!PrepareF01NorthGrovePrototype(roots,{},rejected,diagnostic) && !rejected,"missing real terrain cannot fall back to ribbon");
    auto mismatched=std::make_shared<PreparedForestDressing>(*roots);
    mismatched->placements[0].supportY+=5.f;mismatched->placements[0].origin[1]+=5.f;
    Check(!PrepareF01NorthGrovePrototype(mismatched,terrain,rejected,diagnostic) && !rejected,
        "internally coherent64 transforms from another terrain cannot enter the prototype");
    auto baseline=owner,candidate=owner;ForestDressingBuildReport before,after;
    Check(AppendPreparedForestDressing(*roots,baseline,before,diagnostic) &&
        AppendPreparedF01NorthGrove(*grove,candidate,after,diagnostic),"independent64 and68 native bakes");
    Check(before.placedInstances==64 && after.placedInstances==68 && after.addedTriangles-before.addedTriangles==20102 &&
        after.addedVertices-before.addedVertices==22438 && after.addedMaterials==before.addedMaterials && after.addedPrimitives==before.addedPrimitives,
        "four sources account for exact geometry within unchanged material/primitive owners");
    for(std::size_t i=0;i<64;++i)Check(after.placements[i].origin==before.placements[i].origin &&
        after.placements[i].yawRadians==before.placements[i].yawRadians && after.placements[i].trunkBounds.minimum==before.placements[i].trunkBounds.minimum &&
        after.placements[i].trunkBounds.maximum==before.placements[i].trunkBounds.maximum,"all original64 root/render/collision receipts remain exact");
    for(std::size_t p=owner.primitives.size();p<baseline.primitives.size();++p) {
        const auto& a=baseline.primitives[p];const auto& b=candidate.primitives[p];
        const auto end=p+1<baseline.primitives.size()?baseline.primitives[p+1].vertexOffset:baseline.vertices.size();
        Check(std::memcmp(baseline.vertices.data()+a.vertexOffset,candidate.vertices.data()+b.vertexOffset,
            (end-a.vertexOffset)*sizeof(StaticRtVertex))==0 &&
            std::equal(baseline.indices.begin()+a.indexOffset,baseline.indices.begin()+a.indexOffset+a.indexCount,
                candidate.indices.begin()+b.indexOffset),"all original64 vertex attributes and local indices stay byte-exact within each family");
    }
    auto repeatOwner=owner;ForestDressingBuildReport repeatReport;
    Check(AppendPreparedF01NorthGrove(*grove,repeatOwner,repeatReport,diagnostic) && repeatOwner.indices==candidate.indices &&
        repeatOwner.vertices.size()==candidate.vertices.size() &&
        std::memcmp(repeatOwner.vertices.data(),candidate.vertices.data(),candidate.vertices.size()*sizeof(StaticRtVertex))==0,
        "same immutable terrain/roots produce deterministic complete geometry");
    const auto beforeRepeat=candidate.indices.size();
    Check(!AppendPreparedF01NorthGrove(*grove,candidate,after,diagnostic) && candidate.indices.size()==beforeRepeat,"already populated owner rejects duplicate prototype bake");
    for(std::size_t segment=2;segment+1<gameplay::simulation::kWorldRoutePoints.size();++segment) {
        const auto a=gameplay::simulation::kWorldRoutePoints[segment],b=gameplay::simulation::kWorldRoutePoints[segment+1];
        for(unsigned n=0;n<=40;++n) {
            const float t=float(n)/40,x=a.x+(b.x-a.x)*t,z=a.z+(b.z-a.z)*t;
            const auto g=terrain->Query(x,z),h=grove->Terrain()->Query(x,z);
            Check(g.found==h.found && g.worldY==h.worldY,"old trail support/navigation remains unchanged");
            if(g.found)Check(terrain->NonWalkableVolumeClear(x,z,x,z,g.worldY+.1f,g.worldY+1.6f,.24f)==
                grove->Terrain()->NonWalkableVolumeClear(x,z,x,z,g.worldY+.1f,g.worldY+1.6f,.24f),"old trail capsule clearance remains unchanged");
        }
    }
    std::cout<<"F01 north68: extraTriangles=20102 extraVertices=22438 collisionTriangles="<<grove->CollisionTriangles()<<" rootTips="<<tips<<"; actual-source CPU proof, not GPU/visual acceptance\n";
}

bool auditContainment=false;
void AuditBoundary(const gameplay::simulation::TriangleSupportSurface& terrain,bool expectContained=true) {
    using namespace gameplay::traversal;
    const auto inside=[](float x,float z) {
        bool hit=false;
        for(const auto& e:surroundings_layout::edges)if((e.a[2]>z)!=(e.b[2]>z) &&
            x<(e.b[0]-e.a[0])*(z-e.a[2])/(e.b[2]-e.a[2])+e.a[0])hit=!hit;
        return hit;
    };
    std::size_t moves=0;
    const auto traverse=[&](float ax,float az,float bx,float bz,float height,float stride,float radius=.22f) {
        auto start=ChapterExteriorStepSupport(terrain,ax,az,radius,height);
        if(!start.grounded)return false;
        const auto steps=std::max(1,int(std::ceil(std::hypot(bx-ax,bz-az)/stride)));
        float x=ax,z=az,y=start.worldY;
        for(int step=1;step<=steps;++step) {
            const float nx=ax+(bx-ax)*float(step)/steps,nz=az+(bz-az)*float(step)/steps;
            ++moves;
            if(OnRescueLanding(x,z)||OnRescueLanding(nx,nz)) {
                const auto support=ChapterExteriorSupport(&terrain,nx,nz);
                if(!support.grounded || !ChapterExteriorMovementClear(terrain,x,z,nx,nz,y,radius))return false;
                y=support.worldY;
            } else {
                const auto next=ResolveChapterStepMovement(terrain,x,z,nx,nz,y,radius,height);
                if(!next.accepted)return false;
                y=next.support.worldY;
            }
            x=nx;z=nz;
        }
        return true;
    };
    // Real 60Hz displacement ceilings: run3.2m/s; dodge.9m/.2s;
    // crouched movement1m/s. Test oblique crossings and endpoint seams.
    std::size_t attempted=0,leaks=0;
    if(expectContained)for(std::size_t edge=0;edge<surroundings_layout::edges.size();++edge) {
        const auto& e=surroundings_layout::edges[edge];
        const float dx=e.b[0]-e.a[0],dz=e.b[2]-e.a[2],len=std::hypot(dx,dz);
        for(int i=0;i<=int(std::ceil(len/.2f));++i) {
            const float t=std::min(1.f,float(i)*.2f/len),x=e.a[0]+dx*t,z=e.a[2]+dz*t;
            for(float oblique:{-.7f,0.f,.7f})for(int mode=0;mode<3;++mode) {
                const float nx=(dz+oblique*dx)/len,nz=(-dx+oblique*dz)/len;
                const float height=mode==2?1.2f:1.8f,stride=mode==0?3.2f/60:mode==1?4.5f/60:1.f/60;
                ++attempted;
                if(traverse(x-nx*1.5f,z-nz*1.5f,x+nx*1.5f,z+nz*1.5f,height,stride,gameplay::kPlayerCollisionRadius)) {
                    if(leaks++<8)std::cerr<<"Boundary movement leak edge="<<edge<<" t="<<t<<" mode="<<mode<<" angle="<<oblique<<'\n';
                }
            }
        }
    }
    Check(leaks==0,"all normal/diagonal/seam approaches reject actual run, dodge and crouch movement");
    // Independent flood of actual collision movement, not inferred from section
    // counts. Eight directions include corner cuts; gradual .05m substeps allow
    // traversable banks to be climbed instead of assuming a long sweep stops them.
    std::set<std::pair<int,int>> seen{{0,0}};
    std::deque<std::pair<int,int>> queue{{0,0}};
    bool escaped=false;std::size_t visited=0;
    constexpr std::array<std::array<float,2>,7> sentinels{{{-33.7f,-12.8f},{-28.7f,-5.8f},{-15.7f,.2f},{-17.7f,15.2f},{-3.7f,20.2f},{13.3f,36.2f},{22.3f,50.2f}}};
    std::array<bool,7> reached{};
    while(!queue.empty() && visited<20000 && !escaped) {
        const auto [ix,iz]=queue.front();queue.pop_front();++visited;
        const float x=-33.7f+ix*.35f,z=-12.8f+iz*.35f;
        for(std::size_t i=0;i<sentinels.size();++i)if(std::hypot(x-sentinels[i][0],z-sentinels[i][1])<.7f)reached[i]=true;
        for(int dx=-1;dx<=1;++dx)for(int dz=-1;dz<=1;++dz) {
            if((!dx&&!dz)||seen.contains({ix+dx,iz+dz}))continue;
            const float nx=x+dx*.35f,nz=z+dz*.35f;
            if(!traverse(x,z,nx,nz,.75f,.05f))continue;
            seen.insert({ix+dx,iz+dz});queue.emplace_back(ix+dx,iz+dz);
            if(!inside(nx,nz)) {std::cerr<<"Flood escaped at "<<nx<<","<<nz<<" from "<<x<<","<<z<<'\n';escaped=true;}
        }
    }
    Check(expectContained?(!escaped && queue.empty() && visited>20):escaped,expectContained?"crouched reachable flood cannot leave closed forest/arrival endpoint, including wraparound":"independent flood must detect an escape on the uncontained original scene");
    if(expectContained)for(std::size_t i=0;i<reached.size();++i)Check(reached[i],("flood reaches connected route sentinel "+std::to_string(i)).c_str());
    std::cout<<"Containment audit: sentinels="<<std::count(reached.begin(),reached.end(),true)<<" approaches="<<attempted<<" leaks="<<leaks<<" floodCells="<<visited<<" movementSteps="<<moves<<'\n';
}

gameplay::campaign::Checkpoint LookoutCheckpoint(
    const gameplay::simulation::TriangleSupportSurface& terrain) {
    namespace sim=gameplay::simulation;namespace cp=gameplay::campaign;
    cp::Checkpoint record;record.contentRevision=2;record.id=cp::CheckpointId::ForestEndpoint;
    record.zone=sim::WorldZoneId::Lookout;record.firstAscentCompleted=true;
    record.guards={cp::GuardPose{-4.f,-15.2f,.3f},cp::GuardPose{-6.f,-16.f,-.7f}};
    const auto anchor=sim::kWorldRoutePoints.back();const auto ground=terrain.Query(anchor.x,anchor.z);
    record.position={anchor.x,ground.worldY,anchor.z};record.yaw=2.57f;
    record.dialogue.grateConsumed=record.dialogue.rescueConsumed=record.dialogue.reunionStarted=true;
    record.dialogue.proofAccepted=record.dialogue.forestNightConsumed=record.dialogue.forestWaystoneConsumed=true;
    record.dialogue.forestClueConsumed=record.dialogue.forestVillageConsumed=true;
    return record;
}

gameplay::campaign::Checkpoint SettledTavernCheckpoint(
    const gameplay::simulation::TriangleSupportSurface& terrain) {
    namespace cp=gameplay::campaign;
    using namespace gameplay::dialogue;
    auto record=LookoutCheckpoint(terrain);
    record.id=cp::CheckpointId::BellwetherTavern;
    record.zone=cp::Destination(record.id);
    record.position=cp::kBellwetherCheckpointPosition;
    record.yaw=-1.40f;record.pitch=-.22f;
    record.schema=cp::kTavernConversationSchema;
    record.contentRevision=cp::kBellwetherContentRevision;
    record.dialogue.hearthLinesResolved=kHearthLines.size();
    record.dialogue.tavernConversationLinesResolved=kTavernConversation.size();
    return record;
}

void TestBellwetherWelcomeClearance(const gameplay::simulation::TriangleSupportSurface& terrain) {
    using namespace gameplay::dialogue;
    using namespace gameplay::traversal;
    const auto door=kBellwetherTavernRoute[kBellwetherSouthDoorStation];
    const auto& keeper=gameplay::bellwether::kKeeperDoor;
    const Tuple source{keeper[0],keeper[1]+kCompanionSpeechHeight,keeper[2]};
    const auto listenerAt=[&](float x,float z) {
        const auto ground=terrain.Query(x,z);
        Check(ground.found && ground.walkable,"welcome clearance probe has grounded listener support");
        return Tuple{x,gameplay::simulation::PlayerEyeWorldY(ground.worldY),z};
    };
    // The oblique line from the keeper crosses the east jamb farther down the
    // ramp. The widened sill and upper ramp give a clear path to the room.
    Check(TavernWelcomeAudible(terrain,source,listenerAt(door.x,door.z)) &&
          TavernWelcomeAudible(terrain,source,listenerAt(door.x,door.z+.5f)) &&
          TavernWelcomeAudible(terrain,source,listenerAt(door.x,door.z+1.f)),
          "the welcome carries through the real south aperture as the player approaches the sill");
    Check(!TavernWelcomeAudible(terrain,source,listenerAt(door.x,door.z+3.f)) &&
          !TavernWelcomeAudible(terrain,source,listenerAt(keeper[0],door.z+.5f)),
          "the south jamb and adjacent wall occlude the welcome away from the open path");
}

void TestBellwetherHearthRest() {
    namespace sim=gameplay::simulation;
    namespace cp=gameplay::campaign;
    using namespace gameplay::dialogue;
    using gameplay::healing::FlaskAction;
    using gameplay::healing::FlaskResources;
    std::string diagnostic;
    auto owner=LoadCollapse(diagnostic);
    std::shared_ptr<const sim::TriangleSupportSurface> terrain;
    TombDressingBuildReport tomb;
    GraveyardDressingReport graves;
    const bool admitted=AppendPreparedTombDressing(kRoot/"assets",owner,tomb,diagnostic) &&
        AppendChapterTerrain(kRoot/"assets",owner,terrain,diagnostic) &&
        AppendPreparedGraveyard(kRoot/"assets",owner,terrain,graves,diagnostic) &&
        AppendBellwetherShell(kRoot/"assets",owner,terrain,diagnostic);
    Check(admitted,diagnostic);
    if(!admitted)return;

    {
        auto contactConfig=sim::ProductionGameSimulationConfig();
        sim::GameSimulation contactGame(contactConfig);
        const auto seated=SettledTavernCheckpoint(*terrain);
        sim::InputSnapshot contactInput;
        contactInput.damageEnabled=false;
        contactInput.yawRadians=seated.yaw;contactInput.pitchRadians=seated.pitch;
        const auto token=contactGame.BeginCampaignRestore(seated);
        const bool seatedRestored=token && contactGame.CommitCampaignRestore(*token,
            {token->worldGeneration,seated.zone},terrain,contactInput);
        Check(seatedRestored,"player-contact regression restores the real seated-Kit tavern checkpoint");
        if(seatedRestored) {
            for(const auto& zone:sim::kWorldZones) {
                const sim::WorldZoneToken ready{token->worldGeneration,zone.id};
                if(zone.id==sim::WorldZoneId::Dungeon)
                    contactGame.PublishWorldZoneReadiness(ready,sim::ZoneReadiness::Ready);
                else
                    contactGame.PublishChapterTerrain(ready,terrain);
            }
            contactGame.StepFixed(contactInput);
            const auto start=contactGame.Snapshot();
            const auto& kit=start.chapterCompanion;
            const float initialGap=std::hypot(start.playerX-kit.x,start.playerZ-kit.z);
            const float contactRadius=gameplay::kPlayerCollisionRadius+
                gameplay::dialogue::kCompanionCollisionRadius;
            contactInput.moveForward=1.f;
            contactInput.yawRadians=std::atan2(kit.x-start.playerX,start.playerZ-kit.z);
            for(unsigned tick=0;tick<180;++tick)contactGame.StepFixed(contactInput);
            const auto& approached=contactGame.Snapshot();
            const float finalGap=std::hypot(approached.playerX-kit.x,approached.playerZ-kit.z);
            Check(kit.grounded && kit.bellwetherArrival==gameplay::dialogue::BellwetherArrivalStage::Seated &&
                  initialGap>contactRadius+.25f && finalGap>=contactRadius-.015f &&
                  finalGap<=contactRadius+.06f && initialGap-finalGap>.7f,
                  "normal fixed-step approach stops at seated Kit instead of passing through him");
            Check(approached.kitTreasureTalkAvailable,
                  "the approach leaves Kit's ordinary close-facing interaction available");
            contactInput.moveForward=0.f;
            contactInput.commands.interact=approached.lastConsumedInteractSequence+1;
            contactGame.StepFixed(contactInput);
            Check(contactGame.Snapshot().chapterDialogue.line==Line::KitTreasureRoof,
                  "ordinary interact starts Kit's existing optional conversation at contact range");
        }
    }

    TestBellwetherWelcomeClearance(*terrain);

    auto config=sim::ProductionGameSimulationConfig();
    config.bellwetherTavernKeeperAdmitted=true;
    config.healingFlask1_7=true;
    sim::GameSimulation game(config);
    auto record=LookoutCheckpoint(*terrain);
    record.id=cp::CheckpointId::BellwetherTavern;
    record.zone=cp::Destination(record.id);
    record.position=cp::kBellwetherCheckpointPosition;
    record.yaw=-1.40f;record.pitch=-.22f;
    record.vitality=2;record.halfHeart=true;
    record.schema=cp::kHearthSpeechSchema;record.contentRevision=cp::kBellwetherContentRevision;
    record.dialogue.hearthLinesResolved=kHearthLines.size();
    sim::InputSnapshot input;
    input.yawRadians=record.yaw;input.pitchRadians=record.pitch;
    const auto restore=[&](const cp::Checkpoint& checkpoint) {
        const auto token=game.BeginCampaignRestore(checkpoint);
        return token && game.CommitCampaignRestore(*token,{token->worldGeneration,checkpoint.zone},terrain,input);
    };
    const auto step=[&](unsigned count=1) {
        for(unsigned tick=0;tick<count;++tick)game.StepFixed(input);
        game.ClearEvents();
    };
    if(!restore(record)) {Check(false,"hearth Rest test loads before the tavern Talk");return;}
    step();
    const auto& state=game.Snapshot();
    constexpr auto hearth=static_cast<std::uint32_t>(cp::CheckpointId::BellwetherTavern);
    Check(!state.flaskRestAnchor && !state.flaskNearbyRestAnchor && state.tavernConversationAvailable,
          "an earned arrival before the first Talk hides Rest on the actual tavern floor");

    record.schema=cp::kTavernConversationSchema;
    record.dialogue.tavernConversationLinesResolved=kTavernConversation.size();
    if(!restore(record)) {Check(false,"hearth Rest test loads the completed tavern Talk");return;}
    step();
    const auto stillHurt=[&] {
        return state.healingFlask.resources.charges==0 && state.playerVitals.vitality==2 && state.playerVitals.halfHeart;
    };
    Check(state.flaskRestAnchor==hearth && state.flaskNearbyRestAnchor==hearth && stillHurt(),
          "reloading completed Talk offers hearth Rest and preserves saved injuries and empty charges");
    const auto generation=state.completedRestGeneration;
    ++input.commands.rest;step(60);
    Check(state.healingFlask.action==FlaskAction::Resting,"the shared Rest command starts the hearth service");
    input.paused=true;step();
    input.paused=false;step();
    Check(state.healingFlask.action==FlaskAction::Idle && state.completedRestGeneration==generation && stillHurt(),
          "pausing interrupts a partial hearth Rest without awarding resources");
    ++input.commands.rest;step(119);
    Check(state.healingFlask.action==FlaskAction::Resting && state.completedRestGeneration==generation && stillHurt(),
          "hearth Rest cannot complete before two seconds");
    step(4);
    const auto rested=game.LatestCampaignBoundary();
    Check(state.completedRestGeneration==generation+1 && state.playerVitals.vitality==3 && !state.playerVitals.halfHeart &&
          state.healingFlask.resources==FlaskResources{false,2} && rested && rested->flaskRecorded &&
          rested->schema==cp::kKitCompassSchema && rested->kitCompassOwned &&
          rested->vitality==3 && !rested->halfHeart && rested->flask==state.healingFlask.resources &&
          rested->position.x==record.position.x && rested->position.z==record.position.z &&
          rested->dialogue.tavernConversationLinesResolved==kTavernConversation.size(),
          "hearth Rest heals and refills once and updates the same earned save");
    input.guardHeld=true;step();
    Check(!state.flaskRestAnchor && state.flaskNearbyRestAnchor==hearth,
          "hearth discovery persists during guard without allowing Rest");
}

void TestBellwetherTavernRoute(std::shared_ptr<const gameplay::simulation::TriangleSupportSurface> terrain,
                              bool stayAtIncident) {
    namespace sim=gameplay::simulation;
    namespace cp=gameplay::campaign;
    using namespace gameplay::dialogue;
    using Stage=BellwetherArrivalStage;
    auto config=sim::ProductionGameSimulationConfig();
    config.bellwetherTavernKeeperAdmitted=stayAtIncident;
    config.bellwetherSpecialist=stayAtIncident ? gameplay::bellwether::Specialist::RecordKeeper :
        gameplay::bellwether::Specialist::None;
    sim::GameSimulation game(config);
    const auto record=LookoutCheckpoint(*terrain);
    const auto token=game.BeginCampaignRestore(record);
    const bool restored=token && game.CommitCampaignRestore(
        *token,{token->worldGeneration,record.zone},terrain,{});
    Check(restored,"the production movement fixture can start from a completed 1.7 lookout save");
    if(!restored)return;
    const auto publishWorld=[&](std::uint64_t generation) {
        for(const auto& zone:sim::kWorldZones) {
            const sim::WorldZoneToken ready{generation,zone.id};
            if(zone.id==sim::WorldZoneId::Dungeon)game.PublishWorldZoneReadiness(ready,sim::ZoneReadiness::Ready);
            else game.PublishChapterTerrain(ready,terrain);
        }
    };
    publishWorld(token->worldGeneration);
    sim::InputSnapshot neutral;
    neutral.yawRadians=record.yaw;
    neutral.pitchRadians=record.pitch;
    game.StepFixed(neutral);
    Check(game.Snapshot().chapterCompanion.bellwetherArrival==Stage::AtLookout,
          "restoring at the lookout leaves Kit waiting for the player to take the road");

    const auto& route=gameplay::traversal::kBellwetherTavernRoute;
    const auto [signX,signY,signZ]=gameplay::bellwether::kChurchWaymarker;
    const auto signGround=terrain->Query(signX,signZ);
    Check(signGround.found && std::abs(signGround.worldY-signY)<.01f &&
          !terrain->NonWalkableVolumeClear(signX,signZ,signX,signZ,signY+.05f,signY+1.50f,.03f),
          "the church waymarker is grounded and the rendered post has native contact");
    const auto approach=route[gameplay::traversal::kBellwetherSouthApproachStation];
    const auto ramp=terrain->Query(approach.x,approach.z);
    const auto clearance=gameplay::items::ComputeRewardLanternForwardClearance(
        approach.x,approach.z,0,-1,false,true,ramp.worldY,terrain.get());
    Check(ramp.found && clearance>2.69f,
          "the uphill tavern approach keeps the normal carried-item reach");
    const auto& door=route[gameplay::traversal::kBellwetherSouthDoorStation];
    TestBellwetherWelcomeClearance(*terrain);
    sim::InputSnapshot input;
    input.moveForward=1.f;
    input.runHeld=true;
    input.damageEnabled=false;
    bool replayedLookoutLine=false;
    bool injuryOnRoad=false;
    unsigned injuryEntries=0;
    bool assessmentStayedPlanted=true,protectivePhaseMatchesTravel=true;
    unsigned assessmentTicks=0,assessmentSampleTicks=0,protectiveTicks=0;
    bool keeperAtDoor=false,keeperWalkedAfterSeat=true;
    float keeperTravel=0.f,minimumSpeakerGap=100.f;
    std::uint64_t welcomeGeneration=0;
    unsigned welcomes=0;
    bool welcomeAtDoor=true,kitWalkedDuringWelcome=false;
    bool keeperAddressedKit = false, keeperDoorTurnBounded = true;
    std::vector<horde::audio::KitAnkleCue> ankleCues;
    bool ankleCuesMatchContact=true, anklePausedBeforeCue=false;
    unsigned hearthCues=0;
    bool hearthSourceCorrect=true, hearthStoppedForTalk=false;
    unsigned compassGrants=0;
    bool compassGrantAtRoad=false,compassGrantAtHearth=false;
    bool compassGrantQuietAndNear=true,compassNoticeSeen=false,compassNoticePauseFrozen=false;
    unsigned riverWetFootsteps=0;
    bool riverSourcesOnSurface=true;
    bool stoneMovesOnlyAfterContact=true;
    unsigned stoneMotionTicks=0;
    std::vector<Line> hearthSpoken;
    std::vector<Line> roadSpoken;
    const std::vector<Line> expectedRoad = stayAtIncident ? std::vector(kRoadLines.begin(),kRoadLines.end())
                                                         : std::vector<Line>{};
    std::uint64_t roadCaptionGeneration=0;
    bool roadCaptionsMatchMotion=true;
    std::uint64_t hearthVoiceGeneration=0;
    bool firstCaptionAtChair=false;
    float maximumKitStep=0;
    Stage previousStage=Stage::AtLookout;
    const auto step=[&] {
        using horde::gameplay::dialogue::BellwetherRoadStoneWorldFromModel;
        const auto before=game.Snapshot().chapterCompanion;
        const bool beforeCompassOwned=game.Snapshot().kitCompassOwned;
        const auto beforeKeeper = game.Snapshot().tavernKeeper;
        game.StepFixed(input);
        const auto& after=game.Snapshot();const auto& kit=after.chapterCompanion;
        if(after.kitCompassHandoffNotice)compassNoticeSeen=true;
        if(after.kitCompassOwned && !beforeCompassOwned) {
            ++compassGrants;
            const float kitDistance=std::hypot(after.playerX-kit.x,after.playerZ-kit.z);
            compassGrantQuietAndNear &= after.chapterDialogue.line==Line::None && kitDistance<=2.70f;
            if(kit.bellwetherArrival==Stage::ProtectiveApproach)compassGrantAtRoad=true;
            if(kit.bellwetherArrival==Stage::Seated)compassGrantAtHearth=true;
            if(!compassNoticePauseFrozen) {
                auto paused=input;paused.paused=true;
                const bool noticeBefore=after.kitCompassHandoffNotice;
                game.StepFixed(paused);
                compassNoticePauseFrozen=noticeBefore &&
                    game.Snapshot().kitCompassHandoffNotice && game.Snapshot().kitCompassOwned;
                game.ClearEvents();
            }
        }
        if(const auto& keeper=after.tavernKeeper) {
            keeperAtDoor|=keeper->stage==TavernKeeperStage::AtDoor;
            if (keeper->stage == TavernKeeperStage::AtDoor && beforeKeeper &&
                beforeKeeper->stage == TavernKeeperStage::AtDoor) {
                constexpr float fullTurn = 6.28318530718f;
                keeperDoorTurnBounded &= keeper->foot == beforeKeeper->foot &&
                    std::abs(std::remainder(keeper->yaw - beforeKeeper->yaw, fullTurn)) <= 1.5f / 60.f + .00001f;
                if (after.chapterDialogue.line == Line::TavernWelcome) {
                    const float kitHeading = std::atan2(kit.x - keeper->foot[0], keeper->foot[2] - kit.z);
                    const float restingError = std::abs(std::remainder(
                        kitHeading - gameplay::bellwether::kKeeperDoorFacingRadians, fullTurn));
                    const float currentError = std::abs(std::remainder(kitHeading - keeper->yaw, fullTurn));
                    keeperAddressedKit |= currentError + .04f < restingError;
                }
            }
            if(keeper->travelled>0.f) {
                keeperWalkedAfterSeat&=kit.bellwetherArrival==Stage::Seated;
                keeperTravel+=keeper->travelled;
            }
            minimumSpeakerGap=std::min(minimumSpeakerGap,std::hypot(keeper->foot[0]-kit.x,keeper->foot[2]-kit.z));
        }
        if(BellwetherRoadStoneWorldFromModel(before)!=BellwetherRoadStoneWorldFromModel(kit)) {
            ++stoneMotionTicks;
            stoneMovesOnlyAfterContact &= kit.bellwetherArrival==Stage::AnkleAssessment &&
                kit.motion.anklePlaybackSeconds>=horde::audio::kKitAnkleBeats.front().seconds &&
                kit.motion.anklePlaybackSeconds<=horde::audio::kKitAnkleBeats.back().seconds+.00001f;
        }
        const float travelled=std::hypot(kit.x-before.x,kit.z-before.z);
        if(after.chapterDialogue.line==Line::TavernWelcome) {
            const auto& speech=after.chapterDialogue;
            if(speech.generation!=welcomeGeneration) {
                welcomeGeneration=speech.generation;
                ++welcomes;
                const auto& keeper=after.tavernKeeper;
                welcomeAtDoor&=keeper && keeper->stage==TavernKeeperStage::AtDoor &&
                    speech.source.x==keeper->foot[0] && speech.source.z==keeper->foot[2] &&
                    kit.bellwetherArrival==Stage::ProtectiveApproach && hearthSpoken.empty();
            }
            kitWalkedDuringWelcome|=kit.walking && travelled>0.f;
        }
        replayedLookoutLine|=after.chapterDialogue.line==Line::ForestVillage;
        if(IsRoadLine(after.chapterDialogue.line) && after.chapterDialogue.generation!=roadCaptionGeneration) {
            const auto& speech=after.chapterDialogue;
            roadCaptionGeneration=speech.generation;
            roadSpoken.push_back(speech.line);
            roadCaptionsMatchMotion&=speech.source.x==kit.x && speech.source.z==kit.z &&
                (speech.line==Line::RoadSlow ? kit.bellwetherArrival==Stage::ProtectiveApproach :
                    kit.bellwetherArrival==Stage::AnkleAssessment &&
                    kit.motion.anklePlaybackSeconds>=horde::audio::kKitAnkleBeats.back().seconds);
        }
        if(IsHearthLine(after.chapterDialogue.line) && after.chapterDialogue.generation!=hearthVoiceGeneration) {
            if(hearthSpoken.empty())firstCaptionAtChair=kit.bellwetherArrival==Stage::ChairTurn ||
                kit.bellwetherArrival==Stage::Lowering;
            hearthSpoken.push_back(after.chapterDialogue.line);
            hearthVoiceGeneration=after.chapterDialogue.generation;
        }
        maximumKitStep=std::max(maximumKitStep,travelled);
        if(kit.bellwetherArrival==Stage::AnkleAssessment && previousStage!=Stage::AnkleAssessment) {
            ++injuryEntries;
            const auto station=route[gameplay::traversal::kBellwetherAnkleStation];
            injuryOnRoad=kit.grounded && std::hypot(kit.x-station.x,kit.z-station.z)<.002f;
        }
        using namespace horde::audio;
        for(const auto& event:game.Events().Events()) {
            if(event.type==sim::GameplayEventType::PlayerWetFootstep) {
                ++riverWetFootsteps;
                const auto waterY=horde::scene::ChapterRegionalWaterSurfaceAt(event.worldX,event.worldZ);
                riverSourcesOnSurface &= waterY && std::abs(*waterY-event.worldY)<.001f;
            }
            if(event.type==sim::GameplayEventType::BellwetherHearth) {
                ++hearthCues;
                const auto source=sim::ChapterLocalAmbience::kHearthPosition;
                hearthSourceCorrect &= event.worldX==source.x && event.worldY==source.y &&
                    event.worldZ==source.z && after.chapterDialogue.line==Line::None &&
                    sim::ChapterLocalAmbience::HearthEligible(after);
            }
            if(event.type==sim::GameplayEventType::ChapterLocalAmbienceStopped &&
                after.chapterDialogue.line==Line::TavernIntroduce) hearthStoppedForTalk=true;
            if(event.type!=sim::GameplayEventType::KitAnkleFoley)continue;
            const auto cue=KitAnkleCueForEvent(event);
            const auto metadata=horde::platform::android::PackGameplayEventMetadata(event);
            const auto gains=KitAnkleGains(event);
            const auto beat=std::find_if(kKitAnkleBeats.begin(),kKitAnkleBeats.end(),
                [cue](const auto& item){return item.cue==cue;});
            ankleCuesMatchContact&=beat!=kKitAnkleBeats.end() && event.tickIndex==after.tickIndex &&
                ((metadata>>24)&255)==static_cast<unsigned>(cue) && !gains.obstructed &&
                std::abs(kit.y+beat->height-event.worldY)<.001f &&
                std::abs(std::hypot(event.worldX-kit.x,event.worldZ-kit.z)-std::hypot(beat->forward,beat->right))<.001f &&
                before.motion.anklePlaybackSeconds<beat->seconds && kit.motion.anklePlaybackSeconds>=beat->seconds;
            ankleCues.push_back(cue);
        }
        game.ClearEvents();
        if(kit.motion.anklePlaybackSeconds>before.motion.anklePlaybackSeconds)++assessmentSampleTicks;
        if(kit.bellwetherArrival==Stage::AnkleAssessment) {
            ++assessmentTicks;
            assessmentStayedPlanted&=kit.grounded && !kit.walking && travelled<.001f;
        }
        if(kit.bellwetherArrival==Stage::ProtectiveApproach && kit.walking) {
            ++protectiveTicks;
            const float expected=std::fmod(before.locomotion.walkPhase + travelled/kProtectiveWalkStrideMetres,1.f);
            protectivePhaseMatchesTravel&=std::abs(std::remainder(kit.locomotion.walkPhase-expected,1.f))<.00005f;
        }
        previousStage=kit.bellwetherArrival;
        if(!anklePausedBeforeCue && kit.bellwetherArrival==Stage::AnkleAssessment) {
            const auto time=kit.motion.anklePlaybackSeconds;
            const auto stoneBeforePause=BellwetherRoadStoneWorldFromModel(kit);
            auto pausedInput=input;
            pausedInput.paused=true;
            pausedInput.yawRadians+=3.14f;
            for(unsigned tick=0;tick<20;++tick)game.StepFixed(pausedInput);
            anklePausedBeforeCue=game.Snapshot().chapterCompanion.motion.anklePlaybackSeconds==time &&
                BellwetherRoadStoneWorldFromModel(game.Snapshot().chapterCompanion)==stoneBeforePause &&
                std::none_of(game.Events().Events().begin(),game.Events().Events().end(),
                    [](const auto& event){return event.type==sim::GameplayEventType::KitAnkleFoley;});
            game.ClearEvents();
        }
    };
    const auto walkTo=[&](gameplay::traversal::BellwetherStation station) {
        const auto [x,z]=station;
        const auto [ankleX,ankleZ]=route[gameplay::traversal::kBellwetherAnkleStation];
        const bool ankleApproach=stayAtIncident && x==ankleX && z==ankleZ;
        for(unsigned tick=0;tick<1200;++tick) {
            const auto& current=game.Snapshot();
            const float dx=x-current.playerX,dz=z-current.playerZ;
            if(std::hypot(dx,dz)<.15f)return true;
            const bool assessmentHold=ankleApproach &&
                ((current.chapterCompanion.bellwetherArrival==Stage::OnRoad &&
                  std::hypot(current.playerX-current.chapterCompanion.x,
                             current.playerZ-current.chapterCompanion.z)<1.8f) ||
                 current.chapterCompanion.bellwetherArrival==Stage::AnkleAssessment ||
                 (current.chapterCompanion.bellwetherArrival==Stage::ProtectiveApproach &&
                  current.chapterCompanion.bellwetherStation==gameplay::traversal::kBellwetherAnkleStation+1));
            if(assessmentHold) {
                input.moveForward=0;input.runHeld=false;
                input.yawRadians=std::atan2(current.chapterCompanion.x-current.playerX,
                    current.playerZ-current.chapterCompanion.z);
            } else input.yawRadians=std::atan2(dx,-dz);
            step();
            const auto& next=game.Snapshot();
            if(ankleApproach && (assessmentHold ||
                next.chapterCompanion.bellwetherArrival==Stage::AnkleAssessment)) {
                input.moveForward=0;input.runHeld=false;
                return true;
            }
            if(next.worldRoute.blocked || !next.playerGrounded)break;
        }
        std::cerr<<"Bellwether approach stopped at "<<game.Snapshot().playerX<<','<<game.Snapshot().playerZ
                 <<" en route to "<<x<<','<<z<<'\n';
        return false;
    };
    for(std::size_t i=0;i<route.size();++i) {
        if(!walkTo(route[i])) {Check(false,"the normal player motor enters the tavern by its mapped south entrance");return;}
        // At the market turn the counter, fingerpost and south porch are all
        // visible destinations. Each needs its own wick in the same frame.
        if(i==gameplay::traversal::kBellwetherMarketTurn) {
            const auto& state=game.Snapshot();
            const auto hasWick=[&](std::uint32_t id) {
                return std::any_of(state.fireEmitters.begin()+1,state.fireEmitters.end(),
                    [id](const auto& wick){return wick.stableId==id && wick.strength*wick.fuel>0.f;});
            };
            Check(state.fireEmitterCount==4 && hasWick(gameplay::effects::kWorkingSquareLampEmitterId) &&
                  hasWick(gameplay::effects::kSquareWaymarkerLampEmitterId) &&
                  hasWick(gameplay::effects::kBellwetherPorchLampEmitterId),
                  "the market turn keeps three street lamps alongside the player's held-light slot");
        }
        if(stayAtIncident && i==gameplay::traversal::kBellwetherAnkleStation) {
            input.moveForward=0;
            for(unsigned tick=0;tick<3600 && roadSpoken.size()<kRoadLines.size();++tick) {
                const auto& current=game.Snapshot();
                input.yawRadians=std::atan2(current.chapterCompanion.x-current.playerX,
                    current.playerZ-current.chapterCompanion.z);
                step();
            }
            input.moveForward=1;
        }
        if(i==gameplay::traversal::kBellwetherSouthDoorStation) {
            const auto& lights=game.Snapshot().fireEmitters;
            const auto wick=std::find_if(lights.begin()+1,lights.end(),[](const auto& lamp) {
                return lamp.stableId==gameplay::effects::kTavernWindowLampEmitterId;
            });
            const auto& anchor=gameplay::bellwether::kTavernWindowLampLight;
            Check(wick!=lights.end() && wick->strength*wick->fuel>0.f &&
                  std::equal(anchor.begin(),anchor.end(),wick->worldFromLight.begin()+12) &&
                  lights.back().stableId==gameplay::effects::kBellwetherPorchLampEmitterId,
                  "approaching the south door lights both the taproom sill and the porch");
        }
        if(stayAtIncident && i==gameplay::traversal::kBellwetherSouthDoorStation) {
            input.moveForward=0;
            for(unsigned tick=0;tick<3600 && welcomes==0;++tick)step();
            input.moveForward=1;
        }
    }
    Check(game.Snapshot().playerZ<118.4f &&
          std::abs(game.Snapshot().playerSupportWorldY-(-8.70955f))<.001f,
          "the shared motor stands on the actual imported tavern floor behind the portal");
    const auto& room=game.Snapshot();
    using gameplay::effects::kBellwetherHearthFlame;
    using gameplay::effects::kBellwetherHearthLight;
    const auto floor=terrain->Query(kBellwetherHearthFlame[0],kBellwetherHearthFlame[2]);
    const auto& hearth=room.fireEmitters[1];
    Check(room.fireEmitterCount==4 &&
          hearth.stableId==gameplay::effects::kBellwetherHearthEmitterId &&
          hearth.strength>0 && hearth.zone==gameplay::ShowcaseZone::Outside &&
          floor.found && std::abs(kBellwetherHearthFlame[1]-floor.worldY-.18f)<.002f &&
          terrain->NonWalkableVolumeClear(kBellwetherHearthFlame[0],kBellwetherHearthFlame[2],
              kBellwetherHearthLight[0],kBellwetherHearthLight[2],kBellwetherHearthFlame[1],
              kBellwetherHearthFlame[1]+hearth.height,hearth.radius),
          "the stationary fire fits inside the rendered hearth, over its imported floor");
    using namespace gameplay::bellwether;
    const auto& candle=room.fireEmitters[2];
    Check(candle.stableId==gameplay::effects::kBellwetherCandleEmitterId &&
          candle.strength>0 && candle.zone==gameplay::ShowcaseZone::Outside &&
          candle.worldFromFlame[12]==kTavernCandleFlame[0] &&
          candle.worldFromFlame[13]==kTavernCandleFlame[1] &&
          candle.worldFromFlame[14]==kTavernCandleFlame[2] &&
          candle.worldFromLight[13]==kTavernCandleLight[1] &&
          terrain->NonWalkableVolumeClear(kTavernCandleFlame[0],kTavernCandleFlame[2],
              kTavernCandleLight[0],kTavernCandleLight[2],kTavernCandleFlame[1]+.004f,
              kTavernCandleFlame[1]+candle.height,candle.radius),
          "the candlestick publishes a flame and direct light above its authored wick");
    const auto exteriorLampAt=[&](std::uint32_t id,const auto& flame,const auto& light) {
        const auto& lamp=game.Snapshot().fireEmitters[3];
        return lamp.stableId==id && lamp.strength>0 && lamp.zone==gameplay::ShowcaseZone::Outside &&
            std::equal(flame.begin(),flame.end(),lamp.worldFromFlame.begin()+12) &&
            std::equal(light.begin(),light.end(),lamp.worldFromLight.begin()+12);
    };
    Check(exteriorLampAt(gameplay::effects::kBellwetherPorchLampEmitterId,kSquarePorchLampFlame,kSquarePorchLampLight),
          "the tavern approach publishes the south porch wick and light");
    // The road surfacing sits 18 mm above the hillside used to fit the post.
    const auto forkLampBed=terrain->Query(kRiverForkLampPostFoot[0],kRiverForkLampPostFoot[2],
        -1000000.f,kRiverForkLampPostFoot[1]+.002f);
    const auto forkLampFloor=terrain->Query(kRiverForkLampPostFoot[0],kRiverForkLampPostFoot[2]);
    const bool planted=forkLampBed.found && forkLampFloor.found &&
        std::abs(kRiverForkLampPostFoot[1]-forkLampBed.worldY)<.002f &&
        forkLampFloor.worldY-forkLampBed.worldY<=.020f;
    if(!planted)
        std::cerr<<"Fork lamp foot="<<kRiverForkLampPostFoot[1]<<" bed="<<forkLampBed.worldY
                 <<" top="<<forkLampFloor.worldY<<'\n';
    const float salvagerFaceDistance=std::hypot(kRiverForkLampLight[0]-gameplay::traversal::kBellwetherSalvagerStand.x,
        kRiverForkLampLight[2]-gameplay::traversal::kBellwetherSalvagerStand.z);
    Check(planted &&
          std::abs(kRiverForkLampFlame[1]-kRiverForkLampPostFoot[1]-1.39f)<.002f &&
          std::abs(kRiverForkLampLight[1]-kRiverForkLampPostFoot[1]-1.52f)<.002f &&
          std::abs(salvagerFaceDistance-2.04f)<.1f,
          "the fork lamp stands on imported ground beside the salvager");
    CompanionRouteFixture kit(true);
    Check(!kit.BeginTavernSit() && kit.PlaceForTavernSitInspection(*terrain),
          "Kit requires the real supported seat handoff before sitting");
    constexpr float fixed=1.f/60.f;
    kit.Step(fixed,kConversation[0],kConversation[2],true,true,true,terrain.get(),true);
    Check(kit.State().motion.sitPlaybackSeconds==0,"pausing leaves the sit at its current pose");
    for(unsigned tick=0;tick<41;++tick)
        kit.Step(fixed,kConversation[0],kConversation[2],true,true,false,terrain.get(),true);
    Check(kit.State().motion.mode==CompanionMotionMode::Sitting &&
          std::abs(kit.State().motion.sitPlaybackSeconds-41*fixed)<.00001f,
          "the shared fixed step advances the real lowering sample");
    for(unsigned tick=0;tick<110;++tick)
        kit.Step(fixed,record.position.x,record.position.z,true,true,false,terrain.get(),true);
    Check(kit.State().motion.mode==CompanionMotionMode::Seated &&
          kit.State().motion.sitPlaybackSeconds==kTavernSitDurationSeconds &&
          kit.State().x==kChairSitRoot[0] && kit.State().z==kChairSitRoot[2] && !kit.BeginTavernSit(),
          "the final seat remains planted and does not replay when the player leaves");
    for(const auto& mark:{kChairTurn,kChairApproach,kConversation}) {
        if(!walkTo({mark[0],mark[2]})) {Check(false,"the normal player motor reaches the staged seat and conversation");return;}
    }
    if(!stayAtIncident && !walkTo({kConversation[0]+.35f,kConversation[2]})) {
        Check(false,"the player can stand near the hearth off the checkpoint mark");return;
    }
    input.moveForward=0;input.runHeld=false;
    for(unsigned tick=0;tick<5400 && game.Snapshot().chapterCompanion.bellwetherArrival!=Stage::Seated;++tick) {
        const auto& current=game.Snapshot();
        input.yawRadians=std::atan2(current.chapterCompanion.x-current.playerX,
            current.playerZ-current.chapterCompanion.z);
        step();
    }
    const auto seated=game.Snapshot().chapterCompanion;
    if(seated.bellwetherArrival!=Stage::Seated)
        std::cerr<<"Kit arrival stopped at "<<seated.x<<','<<seated.y<<','<<seated.z<<" waypoint="<<seated.bellwetherStation
                 <<" phase="<<unsigned(seated.bellwetherArrival)<<" wait="<<unsigned(seated.wait)<<'\n';
    Check(injuryEntries==1 && injuryOnRoad && maximumKitStep<.032f && seated.grounded &&
          seated.bellwetherArrival==Stage::Seated && seated.x==kChairSitRoot[0] && seated.z==kChairSitRoot[2],
          "from the earned lookout Kit crosses the real road once, assesses at the mapped mark, and settles without a teleport or player tether");
    Check(assessmentSampleTicks==96 && (stayAtIncident ? assessmentTicks>96 : assessmentTicks==96) &&
          assessmentStayedPlanted && protectiveTicks>120 && protectivePhaseMatchesTravel,
          "Kit stays planted for the one-shot ankle take, then ties the protective cycle to supported travel");
    Check(roadSpoken==expectedRoad && roadCaptionsMatchMotion,
          stayAtIncident ? "all three roadside captions follow contact, hold and departure on the actual Bellwether road"
                         : "overtaking the injury beat leaves the road quiet and Kit continues independently");
    Check(ankleCuesMatchContact && anklePausedBeforeCue && ankleCues==std::vector{
        horde::audio::KitAnkleCue::BootAndGravel,horde::audio::KitAnkleCue::SteadyBreath},
        "the real ankle take emits the two local audio beats in order and waits through pause");
    const auto stoneTravel = [&] {
        using namespace horde::gameplay::dialogue;
        const auto& initial = BellwetherRoadStoneWorldFromModel({});
        const auto& current = BellwetherRoadStoneWorldFromModel(game.Snapshot().chapterCompanion);
        return std::hypot(current[3] - initial[3], current[11] - initial[11]);
    };
    Check(stoneMovesOnlyAfterContact && stoneMotionTicks==23 && std::abs(stoneTravel()-.284f)<.001f,
          "the real road route moves the stone only between the scrape and breath, then holds the authored settled pose");
    Check(game.LatestCampaignBoundary() && game.LatestCampaignBoundary()->id==cp::CheckpointId::BellwetherTavern &&
          game.LatestCampaignBoundary()->contentRevision==cp::kBellwetherContentRevision,
          "standing near the hearth after Kit sits earns the canonical tavern boundary");
    for(unsigned tick=0;tick<900 && game.Snapshot().chapterDialogue.hearthLinesResolved<kHearthLines.size();++tick)step();
    Check(firstCaptionAtChair && hearthSpoken==std::vector{Line::TavernSit,Line::TavernLimit,Line::TavernWork} &&
          game.LatestCampaignBoundary() && game.LatestCampaignBoundary()->dialogue.hearthLinesResolved==3,
          "the real route delivers all three hearth captions in order and records the completed sequence");
    // The chair animation can finish during the first caption. Give the
    // seated handoff a fixed tick after the final hearth line resolves.
    step();
    Check(compassGrants==1 && compassNoticeSeen && compassGrantQuietAndNear && compassNoticePauseFrozen &&
          (stayAtIncident ? compassGrantAtRoad && !compassGrantAtHearth : !compassGrantAtRoad && compassGrantAtHearth),
          stayAtIncident ? "Kit hands over the compass once in a quiet close roadside gap and freezes its notice while paused"
                         : "overtaking postpones the compass until one quiet close hearth handoff");
    const auto compassSave=game.LatestCampaignBoundary();
    Check(compassSave && compassSave->kitCompassOwned && compassSave->schema==cp::kKitCompassSchema,
          "a received compass is included in the next authored tavern save");
    if(compassSave) {
        auto restoredSession=std::make_unique<sim::GameSimulation>(config);
        auto& restoredGame=*restoredSession;
        const auto loadToken=restoredGame.BeginCampaignRestore(*compassSave);
        Check(loadToken && restoredGame.CommitCampaignRestore(*loadToken,
            {loadToken->worldGeneration,compassSave->zone},terrain,input),
            "a compass-owned tavern checkpoint reloads through the normal campaign transaction");
        // A campaign restore consumes the current publication and holds the
        // first non-neutral tick. Resume at the saved view before turning to
        // Kit, matching the platform load handshake.
        input.paused=false;
        input.moveForward=input.moveStrafe=0.f;input.runHeld=false;input.crouchHeld=false;
        input.yawRadians=compassSave->yaw;input.pitchRadians=compassSave->pitch;
        restoredGame.StepFixed(input);
        input.yawRadians=std::atan2(restoredGame.Snapshot().chapterCompanion.x-restoredGame.Snapshot().playerX,
            restoredGame.Snapshot().playerZ-restoredGame.Snapshot().chapterCompanion.z);
        restoredGame.StepFixed(input);
        Check(restoredGame.Snapshot().kitCompassOwned && !restoredGame.Snapshot().kitCompassHandoffNotice,
              "loading owned compass progress retains ownership without replaying the handoff notice");

        const auto oldSettled=SettledTavernCheckpoint(*terrain);
        input.yawRadians=oldSettled.yaw;input.pitchRadians=oldSettled.pitch;
        const auto oldToken=restoredGame.BeginCampaignRestore(oldSettled);
        Check(oldToken && restoredGame.CommitCampaignRestore(*oldToken,
            {oldToken->worldGeneration,oldSettled.zone},terrain,input),
            "an old settled tavern record remains loadable before compass migration");
        restoredGame.StepFixed(input);
        input.yawRadians=std::atan2(restoredGame.Snapshot().chapterCompanion.x-restoredGame.Snapshot().playerX,
            restoredGame.Snapshot().playerZ-restoredGame.Snapshot().chapterCompanion.z);
        restoredGame.StepFixed(input);
        Check(restoredGame.Snapshot().kitCompassOwned && restoredGame.Snapshot().kitCompassHandoffNotice,
              "an old settled hearth save grants the compass once on close approach");

        auto oldAway=oldSettled;
        oldAway.id=cp::CheckpointId::ForestEndpoint;oldAway.zone=sim::WorldZoneId::Lookout;
        const auto endpoint=sim::kWorldRoutePoints.back();
        const auto endpointGround=terrain->Query(endpoint.x,endpoint.z);
        oldAway.position={endpoint.x,endpointGround.worldY,endpoint.z};oldAway.yaw=2.51f;oldAway.pitch=-.15f;
        const auto awayToken=restoredGame.BeginCampaignRestore(oldAway);
        Check(awayToken && restoredGame.CommitCampaignRestore(*awayToken,
            {awayToken->worldGeneration,oldAway.zone},terrain,input),
            "an old settled save away from Kit remains loadable without inventing a new item location");
        input.yawRadians=oldAway.yaw;input.pitchRadians=oldAway.pitch;
        restoredGame.StepFixed(input);
        Check(!restoredGame.Snapshot().kitCompassOwned && !restoredGame.Snapshot().kitCompassHandoffNotice,
              "old settled progress does not auto-grant the compass while the player is away from Kit");

        if(!stayAtIncident) {
            auto oldRoadside=record;
            oldRoadside.schema=cp::kBellwetherAnkleSchema;
            oldRoadside.bellwetherAnkleAssessed=true;
            input.yawRadians=oldRoadside.yaw;input.pitchRadians=oldRoadside.pitch;
            const auto roadToken=restoredGame.BeginCampaignRestore(oldRoadside);
            const bool roadRestored=roadToken && restoredGame.CommitCampaignRestore(*roadToken,
                {roadToken->worldGeneration,oldRoadside.zone},terrain,input);
            if(roadRestored)restoredGame.StepFixed(input);
            const auto& road=restoredGame.Snapshot();
            Check(roadRestored && road.chapterCompanion.bellwetherArrival==Stage::ProtectiveApproach &&
                  road.worldRoute.current==oldRoadside.zone && !road.kitCompassOwned && !road.kitCompassHandoffNotice,
                  "a pre-compass roadside assessment restores Kit ahead of the player without granting the item at a distance");
        }
    }
    // Kit can finish speaking while the keeper is still crossing the room.
    // Wait for the same interaction the player sees before sending Talk.
    if(stayAtIncident) {
        for(unsigned tick=0;tick<900 && !game.Snapshot().tavernConversationAvailable;++tick)step();
    }
    const auto& keeper=game.Snapshot().tavernKeeper;
    Check(stayAtIncident ? (keeper && keeperAtDoor && keeperWalkedAfterSeat && keeperTravel>9.7f && keeperTravel<10.f &&
          minimumSpeakerGap>.85f && keeper->stage==TavernKeeperStage::AtHearth &&
          keeper->travelled==0.f && std::abs(keeper->walkSeconds*1.08f-keeperTravel)<.001f &&
          std::abs(keeper->foot[1]-kKeeperHearth[1])<.001f && game.Snapshot().tavernConversationAvailable)
          : (!keeper && !game.Snapshot().tavernConversationAvailable),
          "an admitted keeper starts clear of Kit, walks the real aisle and reaches the hearth before Talk appears");
    Check(stayAtIncident ? (welcomes==1 && welcomeAtDoor && kitWalkedDuringWelcome) : welcomes==0,
          "the welcome plays once at the mapped door while Kit keeps walking, and requires the keeper");
    Check(!stayAtIncident || (keeperAddressedKit && keeperDoorTurnBounded),
          "the keeper turns smoothly toward Kit during the welcome with her feet planted at the door");
    if(stayAtIncident) {
        const auto previousHearthCues=hearthCues;
        for(unsigned tick=0;tick<sim::ChapterLocalAmbience::kHearthIntervalTicks &&
            hearthCues==previousHearthCues;++tick)step();
        Check(hearthCues==previousHearthCues+1 && hearthSourceCorrect,
              "the real tavern route hears the lit hearth on the authored floor during a quiet interval");
        input.commands.interact=game.Snapshot().lastConsumedInteractSequence+1;
        step();
        Check(hearthStoppedForTalk,"choosing Talk stops the active hearth cue before the exchange");
        for(const auto line:kTavernConversation) {
            const auto& speech=game.Snapshot().chapterDialogue;
            const float speakerX=line==Line::TavernHordeArmy ? kKeeperHearth[0] : kChairSitRoot[0];
            Check(speech.line==line && speech.source.x==speakerX,
                  "the natural exchange after the live arrival follows its speaker order");
            for(unsigned tick=0;tick<420 && game.Snapshot().chapterDialogue.line==line;++tick)step();
        }
        const auto finished=game.LatestCampaignBoundary();
        Check(finished && finished->dialogue.tavernConversationLinesResolved==kTavernConversation.size() &&
              game.Snapshot().chapterDialogue.line==Line::None,"the exchange finishes and reaches the earned checkpoint");

        constexpr auto square=gameplay::traversal::kBellwetherSouthApproachStation-1;
        input.moveForward=1;input.runHeld=true;
        for(std::size_t index=route.size();index>square;--index)
            if(!walkTo(route[index-1])) {Check(false,"a completed visit can exit to the square");return;}
        Check(game.Snapshot().playerGrounded && game.Snapshot().playerZ>door.z,
              "the return actually starts outdoors beyond the mapped portal");
        for(std::size_t index=square+1;index<route.size();++index)
            if(!walkTo(route[index])) {Check(false,"the player can re-enter the tavern on foot");return;}
        if(!walkTo({kConversation[0],kConversation[2]})) {Check(false,"the return clears the furniture");return;}
        input.moveForward=0;input.runHeld=false;
        step();
        Check(game.Snapshot().chapterCompanion.bellwetherArrival==Stage::Seated &&
              game.Snapshot().tavernKeeper && game.Snapshot().tavernKeeper->stage==TavernKeeperStage::AtHearth &&
              !game.Snapshot().tavernConversationAvailable && game.Snapshot().tavernDirectionsAvailable &&
              game.Snapshot().chapterDialogue.line==Line::None,
              "the first physical return leaves both actors settled and offers directions quietly");
        ++input.commands.interact;
        step();
        Check(game.Snapshot().chapterDialogue.line==Line::TavernDirections,
              "the normal hearth interaction opens the directions before walking north");
        ++input.commands.dialogueSkip;
        step();
    }
    input.moveForward=1;input.runHeld=true;
    if(!walkTo(route.back())) {Check(false,"the seated conversation clears the outward route and doorway");return;}
    using namespace gameplay::traversal;
    for(auto index=route.size()-1;index>0;) {
        --index;
        if(!walkTo(route[index])) {Check(false,"the player can return from the tavern to the same lookout");return;}
        if(stayAtIncident && index==kBellwetherMillJunction) {
            using gameplay::bellwether::MillAction;
            using gameplay::bellwether::MillPreparation;
            using gameplay::bellwether::kMillBearingBin;
            using gameplay::bellwether::kMillComparison;
            const auto& mill=kBellwetherMillApproach;
            const auto before=game.LatestCampaignBoundary();
            const auto walkStations=[&](auto first,auto last) {
                for(;first!=last;++first)if(!walkTo(*first))return false;
                return true;
            };
            const auto turnToward=[&](const auto& mark) {
                input.moveForward=0;input.runHeld=false;
                input.yawRadians=std::atan2(mark[0]-game.Snapshot().playerX,game.Snapshot().playerZ-mark[2]);
                step();
            };
            const auto interact=[&] {++input.commands.interact;step();};
            const auto& landing=kBellwetherRiverLanding;
            const auto& crossing=kBellwetherMillCrossing;
            const auto beforeCrossing=game.Snapshot().waterContact.stepCount;
            const auto walkDry=[&](auto begin,auto end) {
                for(;begin!=end;++begin)
                    if(!walkTo(*begin) || !game.Snapshot().playerGrounded ||
                       game.Snapshot().waterContact.wetGround ||
                       game.Snapshot().waterContact.stepCount!=beforeCrossing)
                        return false;
                return true;
            };
            const bool crossed=walkTo(mill[1]) && walkTo(kBellwetherSalvagerMark) &&
                walkDry(landing.begin(),landing.end()-2) &&
                walkDry(crossing.begin(),crossing.end()) &&
                walkDry(crossing.rbegin(),crossing.rend());
            Check(crossed,"the shared player motor reaches the millrace turnout and returns dry with no water steps");
            if(!crossed)return;
            Check(exteriorLampAt(gameplay::effects::kFootwayLampEmitterId,kFootwayLampFlame,kFootwayLampLight),
                  "returning to the footway junction selects the authored lamp without adding an exterior light slot");
            const bool reachedShallows=walkStations(landing.end()-3,landing.end());
            Check(reachedShallows && game.Snapshot().playerGrounded && game.Snapshot().waterContact.wetGround,
                  "the normal motor can descend from the salvager's shore path into the river shallows");
            if(!reachedShallows)return;
            const auto wetSteps=game.Snapshot().waterContact.stepCount;
            for(unsigned crossing=0;crossing<3 && game.Snapshot().waterContact.stepCount==wetSteps;++crossing) {
                input.runHeld=false;
                if(!walkTo(kBellwetherRiverDryMark) || !walkTo(landing.back())) {
                    Check(false,"shallow practice allows repeated entries from dry ground");
                    return;
                }
            }
            Check(game.Snapshot().waterContact.stepCount>wetSteps && riverWetFootsteps>0 && riverSourcesOnSurface,
                  "shallow walking emits fixed-step cues with the actual river height");
            input.runHeld=true;
            const bool dryReturn=walkTo(kBellwetherRiverDryMark) && !game.Snapshot().waterContact.wetGround &&
                walkStations(landing.rbegin()+2,landing.rend()) && walkTo(kBellwetherSalvagerMark);
            Check(dryReturn && game.Snapshot().playerGrounded,
                  "the same supported causeway lets the player leave the water and return to Bellwether");
            if(!dryReturn)return;
            Check(exteriorLampAt(gameplay::effects::kBellwetherRiverForkLampEmitterId,kRiverForkLampFlame,kRiverForkLampLight),
                  "returning to the salvager selects the authored fork wick and light");
            const bool visited=walkTo(mill[1]) &&
                walkTo(kBellwetherSalvagerMark) && game.Snapshot().playerGrounded &&
                walkTo(mill[1]) && walkStations(mill.begin()+2,mill.end()) && game.Snapshot().playerGrounded;
            Check(visited,"the walk from the square reaches the mapped salvager mark and mill landing");
            if(!visited)return;
            const bool benchReached=walkTo(kBellwetherMillWorkMark) && game.Snapshot().playerGrounded;
            Check(benchReached,"the player can walk to the mill workbench");
            if(!benchReached)return;
            turnToward(kMillComparison);
            Check(game.Snapshot().millAction==MillAction::InspectGearing,"the workbench offers a gearing inspection");
            interact();
            const auto inspected=game.LatestCampaignBoundary();
            Check(game.Snapshot().millAction==MillAction::None && inspected &&
                  inspected->millPreparation==MillPreparation::BearingNeeded,
                  "inspection notes the missing bearing without awarding one at the bench");
            input.moveForward=1;input.runHeld=true;
            const bool reachedBin=walkTo(mill.back()) && walkStations(mill.rbegin()+1,mill.rend()-1) &&
                walkTo(kBellwetherBearingBinApproach);
            Check(reachedBin,"the normal player motor can reach the spare parts bin from the workbench");
            if(!reachedBin)return;
            turnToward(kMillBearingBin);
            const auto facing=input.yawRadians;
            input.yawRadians+=3.14159265f;step();
            interact();
            Check(game.Snapshot().millAction==MillAction::None &&
                  game.Snapshot().millPreparation==MillPreparation::BearingNeeded,
                  "looking away from the bin cannot recover a bearing");
            input.yawRadians=facing;step();
            Check(game.Snapshot().millAction==MillAction::RecoverBearing,"the parts bin offers a spare bearing in reach");
            interact();
            const auto recovered=game.LatestCampaignBoundary();
            Check(recovered && recovered->millPreparation==MillPreparation::BearingRecovered &&
                  game.Snapshot().millAction==MillAction::None && !recovered->airWardLearned &&
                  !recovered->treasurePurse.lanternFittingPurchased,
                  "recovering a spare saves once without depending on or granting the other preparations");
            if(!recovered)return;
            sim::GameSimulation reloaded(config);
            const auto reloadToken=reloaded.BeginCampaignRestore(*recovered);
            Check(reloadToken && reloaded.CommitCampaignRestore(*reloadToken,
                    {reloadToken->worldGeneration,recovered->zone},terrain,{}) &&
                  reloaded.Snapshot().millPreparation==MillPreparation::BearingRecovered &&
                  reloaded.Snapshot().playerX==recovered->position.x,
                  "a recovered bearing reloads at the existing tavern return point");
            input.moveForward=1;input.runHeld=true;
            const bool backAtBench=walkTo(mill[1]) && walkStations(mill.begin()+2,mill.end()) &&
                walkTo(kBellwetherMillWorkMark);
            Check(backAtBench,"the bearing can be brought back to the workbench");
            if(!backAtBench)return;
            turnToward(kMillComparison);
            Check(game.Snapshot().millAction==MillAction::CheckFit,"the recovered bearing enables the fit check");
            interact();
            const auto fittedRevision=game.CampaignBoundaryRevision();
            interact();
            Check(game.Snapshot().millPreparation==MillPreparation::FitChecked &&
                  game.Snapshot().millAction==MillAction::None && game.CampaignBoundaryRevision()==fittedRevision,
                  "the same interaction cannot repeat the completed bearing check");
            input.moveForward=1;input.runHeld=true;
            const bool returned=walkTo(mill.back()) && walkStations(mill.rbegin()+1,mill.rend());
            const auto after=game.LatestCampaignBoundary();
            Check(returned && before && after && before->position.x==after->position.x &&
                  before->position.z==after->position.z && before->dialogue.tavernConversationLinesResolved==
                  after->dialogue.tavernConversationLinesResolved &&
                  after->schema==cp::kKitCompassSchema && after->kitCompassOwned &&
                  after->millPreparation==MillPreparation::FitChecked &&
                  game.Snapshot().chapterCompanion.bellwetherArrival==Stage::Seated,
                  "the fitted bearing keeps Kit seated and preserves the earned tavern return point");
            if(!returned)return;
        }
        if(stayAtIncident && index==kBellwetherChurchJunction) {
            const auto walkStations=[&](auto first,auto last) {
                for(;first!=last;++first)if(!walkTo(*first))return false;
                return true;
            };
            const bool visited=walkStations(std::next(kBellwetherNorthApproach.begin()),kBellwetherNorthApproach.end()) &&
                walkTo(kBellwetherChurchApproach.front()) && walkTo(kBellwetherRecordKeeperApproach);
            Check(visited && game.Snapshot().playerGrounded,
                  "the completed tavern visit can reach the mapped exterior record keeper mark on foot");
            if(!visited)return;
            const BellwetherStation sideMark{kBellwetherRecordKeeperApproach.x,kBellwetherRecordKeeperApproach.z+.66f};
            const bool sideReached=walkTo(sideMark);
            Check(sideReached,"the mapped church deck lets the player reach the keeper from the side");
            if(!sideReached)return;
            input.moveForward=0;input.runHeld=false;input.yawRadians=-1.57079632679f;
            for(unsigned tick=0;tick<35;++tick)step();
            constexpr float restYaw=kRecordKeeperRestYaw;
            Check(game.Snapshot().recordKeeper && game.Snapshot().recordKeeperAction==RecordKeeperAction::None,
                  "the grounded record keeper waits until the player faces the service mark");
            const auto& state=game.Snapshot();
            const float dx=kBellwetherRecordKeeperMark.x-state.playerX,dz=kBellwetherRecordKeeperMark.z-state.playerZ;
            const float expectedFacing=std::atan2(-dx,dz);
            const auto initialAttentionError=std::abs(std::remainder(expectedFacing-restYaw,6.28318530718f));
            const auto sideLook=state.recordKeeper ? std::abs(std::remainder(
                expectedFacing-state.recordKeeper->yaw,6.28318530718f)):100.f;
            Check(state.recordKeeper && state.recordKeeperAction==RecordKeeperAction::None &&
                  sideLook<initialAttentionError,
                  "a visible side approach makes the record keeper glance over without opening the prompt");
            for(unsigned tick=0;tick<180;++tick)step();
            Check(state.recordKeeper && state.recordKeeperAction==RecordKeeperAction::None &&
                  std::abs(std::remainder(state.recordKeeper->yaw-restYaw,6.28318530718f))<.03f,
                  "the record keeper returns to the authored stance after a brief glance while the player remains nearby");
            input.yawRadians=std::atan2(dx,-dz);step();
            const auto recordKeeper=game.Snapshot().recordKeeper;
            Check(recordKeeper && recordKeeper->foot[0]==kBellwetherRecordKeeperMark.x &&
                  game.Snapshot().recordKeeperAction==RecordKeeperAction::ShowRoadMark,
                  "at the church the player can show the forest road mark before finding the register");
            Check(recordKeeper && recordKeeper->yaw<restYaw && recordKeeper->yaw>expectedFacing &&
                  restYaw-recordKeeper->yaw<.03f,"the record keeper turns toward the prospective listener at a bounded rate");
            const float idleBeforePause=recordKeeper ? recordKeeper->idleSeconds : 0.f;
            input.paused=true;step();
            Check(idleBeforePause>0 && recordKeeper && game.Snapshot().recordKeeper &&
                  game.Snapshot().recordKeeper->idleSeconds==idleBeforePause &&
                  game.Snapshot().recordKeeper->yaw==recordKeeper->yaw,
                  "the admitted record keeper holds idle time and facing while paused");
            input.paused=false;
            for(unsigned tick=0;tick<35;++tick)step();
            Check(recordKeeper && state.recordKeeper && state.recordKeeper->idleSeconds>idleBeforePause &&
                  state.recordKeeper->foot==recordKeeper->foot && std::abs(state.recordKeeper->yaw-expectedFacing)<.001f,
                  "the record keeper resumes and faces the player from the same grounded mark");
            ++input.commands.interact;step();
            input.yawRadians=-1.57079632679f;step();
            Check(state.recordKeeper && std::abs(state.recordKeeper->yaw-expectedFacing)<.001f &&
                  state.chapterDialogue.line==Line::RecordKeeperInspect,
                  "the speaking record keeper keeps addressing the listener when the player looks away");
            for(const auto line:kRecordKeeperLead) {
                Check(game.Snapshot().chapterDialogue.line==line &&
                      game.Snapshot().chapterDialogue.source.x==kBellwetherRecordKeeperMark.x,
                      "the record keeper gives the ordered shrine lead from the church");
                ++input.commands.dialogueSkip;step();
            }
            Check(!game.Snapshot().waysideArchive.registerInterpreted,
                  "showing the waystone mark earns no expedition routes");
            input.moveForward=1;input.runHeld=true;
            const bool shrineReached=walkTo(kBellwetherChurchApproach.front()) &&
                walkTo(kBellwetherNorthApproach.back()) &&
                walkStations(kBellwetherWaysideApproach.begin(),kBellwetherWaysideApproach.end());
            Check(shrineReached && game.Snapshot().playerGrounded,
                  "the church junction leads on continuous support to the archive inspection mark");
            if(!shrineReached)return;
            Check(state.recordKeeper && std::abs(state.recordKeeper->yaw-restYaw)<.001f,
                  "the record keeper returns to the church-path stance when the player leaves");
            using namespace gameplay::bellwether;
            input.moveForward=0;input.runHeld=false;input.yawRadians=3.14159265359f;
            step();
            Check(game.Snapshot().waysideArchiveAction==ArchiveAction::None,
                  "the archive waits until the player faces the lower stone");
            input.yawRadians=0.f;step();
            Check(game.Snapshot().waysideArchiveAction==ArchiveAction::Inspect,
                  "the inspection action is offered at the real wayside mark with Kit still seated");
            ++input.commands.interact;step();
            Check(game.Snapshot().waysideArchive.stage==ArchiveStage::Inspected &&
                  game.Snapshot().chapterDialogue.line==Line::LanternFirstHelp &&
                  game.Snapshot().waysideArchiveAction==ArchiveAction::None,
                  "inspection starts the practical lantern line before any identity claim");
            const auto& help=game.Snapshot().chapterDialogue;
            Check(RequiresChapterCaption(help.line) && std::hypot(help.source.x-game.Snapshot().playerX,
                  help.source.z-game.Snapshot().playerZ)<1.f,
                  "the draft caption is essential and its source follows the carried lantern");
            ++input.commands.dialogueSkip;step();
            Check(game.Snapshot().waysideArchiveAction==ArchiveAction::Open &&
                  game.Snapshot().chapterDialogue.line==Line::None,
                  "skip preserves the open interaction and does not jump ahead to the claim");
            ++input.commands.interact;step();
            Check(game.Snapshot().waysideArchive.stage==ArchiveStage::Opening &&
                  game.Snapshot().waysideArchive.pose.worldFromModel!=ArchivePose{}.worldFromModel,
                  "the second interaction begins the physical hinge motion in fixed-step simulation");
            const auto opening=game.Snapshot().waysideArchive.opening;
            auto paused=input;paused.paused=true;game.StepFixed(paused);
            Check(game.Snapshot().waysideArchive.opening==opening,"the hinge holds its pose while paused");
            for(unsigned tick=0;tick<65;++tick)step();
            Check(game.Snapshot().waysideArchive.stage==ArchiveStage::Open &&
                  game.Snapshot().waysideArchiveAction==ArchiveAction::None &&
                  game.Snapshot().waysideArchive.pose.worldFromModel==ArchivePose::AtOpening(1.f).worldFromModel &&
                  game.Snapshot().chapterDialogue.line==Line::LanternFirstIdentity &&
                  game.Snapshot().waysideArchive.lanternRevealStarted,
                  "the lantern makes its identity claim after the stone finishes opening");
            for(const auto expected:{Line::LanternKingName,Line::LanternFirstRequest,Line::None}) {
                ++input.commands.dialogueSkip;step();
                Check(game.Snapshot().chapterDialogue.line==expected,"the reveal keeps its scripted order");
            }
            const auto opened=game.LatestCampaignBoundary();
            Check(opened && opened->schema==cp::kKitCompassSchema && opened->kitCompassOwned &&
                  !opened->waysideRegisterRecovered,
                  "the open shrine is an earned autosave even before the register is taken");
            Check(game.Snapshot().waysideArchiveAction==ArchiveAction::TakeRegister,
                  "the open niche offers the register after the reveal");
            ++input.commands.interact;step();
            Check(game.Snapshot().waysideArchive.registerRecovered &&
                  game.Snapshot().chapterDialogue.line==Line::LanternRegisterReturn &&
                  RequiresChapterCaption(Line::LanternRegisterReturn),
                  "the pickup independently earns the register and gives the return instruction");
            const auto boundary=game.LatestCampaignBoundary();
            Check(boundary && boundary->schema==cp::kKitCompassSchema && boundary->kitCompassOwned &&
                  boundary->waysideArchive==cp::WaysideArchiveProgress::Open && boundary->waysideLanternRevealStarted &&
                  boundary->waysideRegisterRecovered && boundary->dialogue.activeLine==Line::None && opened &&
                  boundary->position.x==opened->position.x && boundary->position.z==opened->position.z &&
                  boundary->vitality==opened->vitality && boundary->flask==opened->flask,
                  "taking the register updates the tavern autosave without changing its saved pose, resources or speech");
            ++input.commands.dialogueSkip;step();
            Check(game.Snapshot().waysideArchiveAction==ArchiveAction::Recap,"the player can recall the request after pickup");
            ++input.commands.interact;step();
            Check(game.Snapshot().chapterDialogue.line==Line::LanternFirstRequest,"recap repeats the practical request");
            input.moveForward=1;input.runHeld=true;
            const bool returnedToChurch=walkStations(std::next(kBellwetherWaysideApproach.rbegin()),kBellwetherWaysideApproach.rend()) &&
                walkTo(kBellwetherNorthApproach.back()) && walkTo(kBellwetherChurchApproach.front()) &&
                walkTo(kBellwetherRecordKeeperApproach);
            Check(returnedToChurch,"the player returns from the shrine to the record keeper by the same path");
            if(!returnedToChurch)return;
            input.moveForward=0;input.runHeld=false;input.yawRadians=1.57079632679f;step();
            Check(game.Snapshot().recordKeeperAction==RecordKeeperAction::ShowRegister &&
                  !game.Snapshot().waysideArchive.registerInterpreted,
                  "collecting the register offers a physical handoff without earning its routes");
            ++input.commands.interact;step();
            const auto read=game.LatestCampaignBoundary();
            Check(read && read->schema==cp::kKitCompassSchema && read->kitCompassOwned &&
                  read->waysideRegisterInterpreted &&
                  read->dialogue.activeLine==Line::None && boundary && read->position.x==boundary->position.x &&
                  read->position.z==boundary->position.z && read->flask==boundary->flask,
                  "showing the register updates the earned tavern save without changing its anchor or saving active speech");
            for(const auto line:kRecordKeeperFirstReading) {
                Check(game.Snapshot().chapterDialogue.line==line &&
                      game.Snapshot().chapterDialogue.source.x==kBellwetherRecordKeeperMark.x,
                      "the church reading identifies both independent routes in order");
                ++input.commands.dialogueSkip;step();
            }
            Check(game.Snapshot().recordKeeperAction==RecordKeeperAction::CollectReward &&
                  game.Snapshot().treasurePurse.coins==0 && read && read->treasurePurse==cp::TreasurePurse{},
                  "interpretation offers a reward without crediting it before the player collects it");
            input.moveForward=1;input.runHeld=true;
            if(!(walkTo(kBellwetherChurchApproach.front()) && walkTo(kBellwetherNorthApproach.back()) &&
                 walkStations(kBellwetherWaysideApproach.begin(),kBellwetherWaysideApproach.end()))) {
                Check(false,"the keeper's binding instruction leads back to the same shrine");return;
            }
            input.moveForward=0;input.runHeld=false;input.yawRadians=0.f;step();
            Check(state.waysideArchiveAction==ArchiveAction::RestoreBinding && !state.waysideArchive.airWardLearned,
                  "the interpreted register offers physical restoration from the shrine front");
            ++input.commands.interact;step();
            const float closing=state.waysideArchive.opening;
            const auto duringClosing=game.LatestCampaignBoundary();
            auto pausedClosing=input;pausedClosing.paused=true;game.StepFixed(pausedClosing);
            Check(state.waysideArchive.stage==ArchiveStage::Closing && state.waysideArchive.opening==closing &&
                  duringClosing && duringClosing->waysideArchive==cp::WaysideArchiveProgress::Open,
                  "pausing stops the hinge and an interrupted save still represents the open stone");
            for(unsigned tick=0;tick<72;++tick)step();
            const auto restored=game.LatestCampaignBoundary();
            Check(state.waysideArchive.stage==ArchiveStage::Restored && state.waysideArchive.opening==0.f &&
                  state.waysideArchive.pose.worldFromModel==ArchivePose::AtOpening(0.f).worldFromModel &&
                  state.waysideArchiveAction==ArchiveAction::Recap && restored &&
                  restored->waysideArchive==cp::WaysideArchiveProgress::Restored && !restored->airWardLearned &&
                  restored->schema==cp::kKitCompassSchema && restored->kitCompassOwned &&
                  restored->waysideRegisterRecovered,
                  "the real stone closes while preserving the collected register and the lantern recap");
            input.moveForward=1;input.runHeld=true;
            if(!(walkStations(std::next(kBellwetherWaysideApproach.rbegin()),kBellwetherWaysideApproach.rend()) &&
                 walkTo(kBellwetherNorthApproach.back()) && walkTo(kBellwetherChurchApproach.front()) &&
                 walkTo(kBellwetherRecordKeeperApproach))) {
                Check(false,"the restored shrine has a walkable return to the ward teacher");return;
            }
            input.moveForward=0;input.runHeld=false;input.yawRadians=1.57079632679f;step();
            Check(state.recordKeeperAction==RecordKeeperAction::LearnAirWard && state.treasurePurse==cp::TreasurePurse{},
                  "the keeper teaches the ward before any reward is collected or spent");
            ++input.commands.interact;step();
            const auto taught=game.LatestCampaignBoundary();
            Check(state.chapterDialogue.line==Line::RecordKeeperWardLesson && state.waysideArchive.airWardLearned &&
                  taught && taught->airWardLearned && taught->treasurePurse==cp::TreasurePurse{} && read &&
                  taught->position.x==read->position.x && taught->position.z==read->position.z && taught->flask==read->flask,
                  "the lesson records preparation at the existing checkpoint without charging the player");
            ++input.commands.dialogueSkip;step();
            Check(state.recordKeeperAction==RecordKeeperAction::CollectReward,"the original coin reward remains available after the lesson");
            ++input.commands.interact;step();
            const auto rewarded=game.LatestCampaignBoundary();
            const cp::TreasurePurse earned{cp::TreasurePurse::kRegisterRewardCoins,true};
            Check(state.chapterDialogue.line==Line::RecordKeeperReward && state.treasurePurse==earned &&
                  rewarded && read && rewarded->schema==cp::kKitCompassSchema && rewarded->kitCompassOwned &&
                  rewarded->treasurePurse==earned &&
                  rewarded->position.x==read->position.x && rewarded->position.z==read->position.z &&
                  rewarded->dialogue.activeLine==Line::None && rewarded->flask==read->flask,
                  "the player collects the coins once and updates the existing return point and resources atomically");
            ++input.commands.dialogueSkip;step();
            Check(state.recordKeeperAction==RecordKeeperAction::RecallRoutes,
                  "the keeper offers directions again once the reward has been collected");
            ++input.commands.interact;step();
            Check(state.chapterDialogue.line==Line::RecordKeeperRegister && state.treasurePurse==earned,
                  "a repeat interaction recalls the routes without paying again");
            for(const auto line:kRecordKeeperReading) {
                Check(state.chapterDialogue.line==line,"the reading remains repeatable after the reward");
                ++input.commands.dialogueSkip;step();
            }
            input.moveForward=1;input.runHeld=true;
            const bool returned=walkTo(kBellwetherChurchApproach.front()) &&
                walkStations(kBellwetherNorthApproach.rbegin(),kBellwetherNorthApproach.rend());
            Check(returned && game.Snapshot().chapterCompanion.bellwetherArrival==Stage::Seated &&
                  game.Snapshot().chapterDialogue.tavernConversationLinesResolved==kTavernConversation.size() &&
                  game.Snapshot().chapterDialogue.tavernLanternLinesStarted==0,
                  "returning from the wayside branch preserves seated Kit and the completed tavern exchange");
            if(!returned)return;
            const auto tavernEntry=std::next(route.begin(),index);
            if(!walkStations(tavernEntry+1,route.end()) || !walkTo(kBellwetherLanternFittingApproach)) {
                Check(false,"the register route reaches the keeper's side of the tavern");return;
            }
            input.moveForward=0;input.runHeld=false;input.yawRadians=1.57f;step();
            Check(!state.tavernLanternFittingAvailable && state.treasurePurse==earned,
                  "the lantern fitting is offered only while facing the keeper");
            input.yawRadians=std::atan2(kKeeperHearth[0]-state.playerX,state.playerZ-kKeeperHearth[2]);step();
            Check(state.tavernLanternFittingAvailable && state.treasurePurse==earned,
                  "the funded fitting is available beside the keeper before committing any coins");
            const auto keeperHeadingToPlayer=std::atan2(state.playerX-state.tavernKeeper->foot[0],
                state.tavernKeeper->foot[2]-state.playerZ);
            const auto keeperYawBeforeApproach=state.tavernKeeper->yaw;
            const auto revisionBeforeAcknowledgement=game.CampaignBoundaryRevision();
            step();
            const auto& acknowledging=game.Snapshot().tavernKeeper;
            const auto initialPlayerError=std::abs(std::remainder(keeperHeadingToPlayer-keeperYawBeforeApproach,6.28318530718f));
            const auto currentPlayerError=acknowledging?std::abs(std::remainder(
                keeperHeadingToPlayer-acknowledging->yaw,6.28318530718f)):0.f;
            const auto firstTurn=acknowledging?std::abs(std::remainder(
                acknowledging->yaw-keeperYawBeforeApproach,6.28318530718f)):100.f;
            constexpr float turnRadiansPerTick=1.5f/60.f;
            const auto halfTurnTicks=static_cast<unsigned>(std::ceil(std::acos(-1.f)/turnRadiansPerTick));
            Check(acknowledging && firstTurn<=turnRadiansPerTick+.0001f && currentPlayerError<initialPlayerError &&
                  game.CampaignBoundaryRevision()==revisionBeforeAcknowledgement,
                  "the keeper starts a bounded fixed-step turn toward a nearby service visitor without changing the save");
            for(unsigned tick=0;tick<halfTurnTicks;++tick)step();
            const auto& facingVisitor=game.Snapshot().tavernKeeper;
            const auto visitorError=facingVisitor?std::abs(std::remainder(
                keeperHeadingToPlayer-facingVisitor->yaw,6.28318530718f)):100.f;
            Check(facingVisitor && visitorError<.02f && state.chapterDialogue.line==Line::None &&
                  game.CampaignBoundaryRevision()==revisionBeforeAcknowledgement,
                  "the keeper settles toward the visitor before a fitting line without starting progression");
            ++input.commands.interact;step();
            const cp::TreasurePurse fitted{earned.coins-cp::TreasurePurse::kLanternFittingPrice,true,true};
            const auto bought=game.LatestCampaignBoundary();
            const auto revisionAfterPurchase=game.CampaignBoundaryRevision();
            Check(state.chapterDialogue.line==Line::TavernLanternFitting && state.treasurePurse==fitted &&
                  bought && rewarded && bought->schema==cp::kKitCompassSchema && bought->kitCompassOwned &&
                  bought->treasurePurse==fitted &&
                  bought->position.x==rewarded->position.x && bought->position.z==rewarded->position.z &&
                  bought->vitality==rewarded->vitality && bought->flask==rewarded->flask,
                  "one fitting purchase saves its debit and ownership at the earned return point");
            for(unsigned tick=0;tick<20;++tick)step();
            const auto& duringFitting=game.Snapshot().tavernKeeper;
            const auto fittingVisitorError=duringFitting?std::abs(std::remainder(
                keeperHeadingToPlayer-duringFitting->yaw,6.28318530718f)):100.f;
            Check(duringFitting && fittingVisitorError<.02f &&
                  state.chapterDialogue.line==Line::TavernLanternFitting,
                  "the keeper continues attending the visitor through the fitting line");
            input.moveForward=1;input.runHeld=true;
            const auto departed=walkTo({88.5f,kBellwetherLanternFittingApproach.z});
            input.moveForward=0;input.runHeld=false;
            for(unsigned tick=0;tick<halfTurnTicks;++tick)step();
            const auto& facingKit=game.Snapshot().tavernKeeper;
            const auto kitError=facingKit?std::abs(std::remainder(
                kKeeperHearthFacingRadians-facingKit->yaw,6.28318530718f)):100.f;
            Check(departed && state.chapterDialogue.line==Line::None && facingKit && kitError<.02f &&
                  game.CampaignBoundaryRevision()==revisionAfterPurchase,
                  "after the visitor leaves the service radius the keeper smoothly returns to Kit's authored facing without another save");
            {
                sim::GameSimulation restored(config);
                std::optional<cp::RestoreToken> restoreToken;
                if(bought)restoreToken=restored.BeginCampaignRestore(*bought);
                const bool reopened=restoreToken && restored.CommitCampaignRestore(*restoreToken,
                    {restoreToken->worldGeneration,bought->zone},terrain,input);
                const auto& restoredKeeper=restored.Snapshot().tavernKeeper;
                Check(reopened && restoredKeeper && restoredKeeper->stage==TavernKeeperStage::AtHearth &&
                      std::abs(std::remainder(restoredKeeper->yaw-kKeeperHearthFacingRadians,6.28318530718f))<.001f &&
                      restored.Snapshot().treasurePurse==fitted,
                      "a normal campaign restoration keeps the fitting purchase and restores the keeper's authored hearth pose");
            }
            ++input.commands.dialogueSkip;step();
            ++input.commands.interact;step();
            Check(!state.tavernLanternFittingAvailable && state.treasurePurse==fitted,
                  "a second interaction cannot rebuy the fitted hinge");
            if(rewarded && bought) {
                const auto measureWalk=[&](const cp::Checkpoint& checkpoint) {
                    sim::GameSimulation reopened(config);
                    sim::InputSnapshot walk;
                    walk.yawRadians=checkpoint.yaw;walk.pitchRadians=checkpoint.pitch;
                    const auto token=reopened.BeginCampaignRestore(checkpoint);
                    const bool restored=token && reopened.CommitCampaignRestore(
                        *token,{token->worldGeneration,checkpoint.zone},terrain,walk);
                    Check(restored,"the real tavern save restores for a matched lantern walking check");
                    std::array<float,2> sums{};
                    if(!restored)return sums;
                    reopened.StepFixed(walk);
                    walk.yawRadians=3.14159265f;
                    for(unsigned tick=0;tick<20;++tick)reopened.StepFixed(walk);
                    for(unsigned tick=0;tick<120;++tick) {
                        walk.moveForward=tick<50?1.f:0.f;
                        reopened.StepFixed(walk);
                        const auto& sample=reopened.Snapshot();
                        sums[0]+=sample.playerTravelledThisTick;
                        sums[1]+=std::hypot(sample.lanternPendulum.forwardAngleRadians,
                                            sample.lanternPendulum.strafeAngleRadians);
                    }
                    return sums;
                };
                const auto standard=measureWalk(*rewarded),damped=measureWalk(*bought);
                std::cout<<"Matched lantern walk travel="<<standard[0]<<','<<damped[0]
                         <<" accumulated swing="<<standard[1]<<','<<damped[1]<<'\n';
                Check(standard[0]>1.f && std::abs(standard[0]-damped[0])<.001f &&
                      damped[1]>0.f && damped[1]<standard[1]*.9f,
                      "a fitted save measurably reduces swing on the same walking path");
            }
            input.moveForward=1;input.runHeld=true;
            if(!walkTo({kConversation[0],kConversation[2]})) {
                Check(false,"the fitting leaves a clear path back to Kit's table");return;
            }
            input.moveForward=0;input.runHeld=false;step();
            using HeldLightPose=gameplay::interactions::HeldLightPose;
            const auto settleLantern=[&](HeldLightPose wanted) {
                for(unsigned tick=0;tick<125 && game.Snapshot().interaction.heldLightPose!=wanted;++tick)step();
                return game.Snapshot().interaction.heldLightPose==wanted;
            };
            if(game.Snapshot().interaction.heldLightPose==HeldLightPose::High)++input.commands.toggleHeldLightPose;
            Check(settleLantern(HeldLightPose::Low) && game.Snapshot().NeedsRaiseLanternPrompt() &&
                  game.Snapshot().chapterDialogue.tavernLanternLinesStarted==0,
                  "the completed shrine route offers a local raise at Kit's chair without granting knowledge");
            ++input.commands.toggleHeldLightPose;
            Check(settleLantern(HeldLightPose::High) && game.Snapshot().chapterDialogue.line==Line::None,
                  "the new raise waits for presentation before speaking");
            Check(game.AcknowledgeChapterPresentation(game.Snapshot().tickIndex,game.Snapshot().chapterDialogue.generation),
                  "the raised lantern can be acknowledged at the physical chair");
            step();
            for(const auto line:kTavernLanternExchange) {
                Check(game.Snapshot().chapterDialogue.line==line,"the direct tavern exchange follows the English bank's order");
                ++input.commands.dialogueSkip;step();
            }
            const auto introduced=game.LatestCampaignBoundary();
            Check(introduced && introduced->schema==cp::kKitCompassSchema && introduced->kitCompassOwned &&
                  introduced->treasurePurse==fitted && introduced->airWardLearned &&
                  introduced->millPreparation==gameplay::bellwether::MillPreparation::FitChecked &&
                  introduced->dialogue.tavernLanternLinesStarted==kTavernLanternExchange.size() &&
                  introduced->waysideRegisterInterpreted && game.Snapshot().chapterDialogue.line==Line::None,
                  "the direct exchange updates the earned save and retains the independently interpreted register");
            input.moveForward=1;input.runHeld=true;
            if(!walkStations(route.rbegin(),std::make_reverse_iterator(tavernEntry))) {
                Check(false,"the direct tavern exchange leaves the outbound route clear");return;
            }
        }
    }
    Check(!replayedLookoutLine && game.Snapshot().chapterDialogue.forestVillageConsumed &&
          game.LatestCampaignBoundary() && game.LatestCampaignBoundary()->id==cp::CheckpointId::BellwetherTavern &&
          game.Snapshot().chapterCompanion.bellwetherArrival==Stage::Seated && injuryEntries==1 && ankleCues.size()==2 &&
          hearthSpoken.size()==3 && roadSpoken==expectedRoad && welcomes==(stayAtIncident?1u:0u) &&
          std::abs(stoneTravel()-.284f)<.001f,
          "return preserves the tavern checkpoint and seated Kit without replaying the injury or its foley");
    if(!stayAtIncident)return;

    const auto townSave=game.LatestCampaignBoundary();
    if(!townSave || !townSave->airWardLearned || !townSave->treasurePurse.lanternFittingPurchased) {
        Check(false,"the return to the tomb starts with earned Bellwether preparations");return;
    }
    const auto keepsTownProgress=[&](const cp::Checkpoint& checkpoint) {
        return checkpoint.contentRevision==townSave->contentRevision && checkpoint.kitCompassOwned &&
            checkpoint.schema==cp::kKitCompassSchema &&
            checkpoint.treasurePurse==townSave->treasurePurse &&
            checkpoint.millPreparation==townSave->millPreparation &&
            checkpoint.airWardLearned && checkpoint.waysideArchive==townSave->waysideArchive &&
            checkpoint.waysideRegisterInterpreted &&
            checkpoint.dialogue.tavernConversationLinesResolved==kTavernConversation.size() &&
            checkpoint.dialogue.tavernLanternLinesStarted==kTavernLanternExchange.size();
    };
    for(std::size_t index=sim::kWorldRoutePoints.size()-1;index>3;) {
        const auto& point=sim::kWorldRoutePoints[--index];
        if(!walkTo({point.x,point.z})) {
            Check(false,"the player can follow the forest path back toward the rescue rope");return;
        }
    }
    if(!walkTo({kExteriorLanding.x,kExteriorLanding.z})) {
        Check(false,"the player can approach the original rescue rope from Bellwether");return;
    }
    input.moveForward=0;
    input.runHeld=false;
    step();
    if(game.Snapshot().rescuePrompt!=RescuePrompt::Descend) {
        Check(false,"the earned rope still offers descent after leaving Bellwether");return;
    }
    ++input.commands.interact;
    step();
    for(unsigned tick=0; tick<1800 && game.Snapshot().rescue.equipmentStowed; ++tick)step();
    const auto lower=game.LatestCampaignBoundary();
    if(!lower || lower->id!=cp::CheckpointId::LowerClaimed || !keepsTownProgress(*lower) ||
       game.Snapshot().rescue.exteriorSide || !game.Snapshot().rescue.sawLanding) {
        Check(false,"the completed descent earns a lower save that retains Bellwether progress");return;
    }

    std::vector<std::byte> saveBytes;
    cp::codec::Error codecError;
    cp::Checkpoint savedLower;
    if(!cp::codec::Encode(*lower,saveBytes,codecError) ||
       !cp::codec::Decode(saveBytes,savedLower,codecError) || !keepsTownProgress(savedLower)) {
        Check(false,"the lower save encodes and decodes the earned Bellwether progress");return;
    }
    const auto reload=game.BeginCampaignRestore(savedLower);
    if(!reload || !game.CommitCampaignRestore(*reload,{reload->worldGeneration,savedLower.zone},terrain,input)) {
        Check(false,"the earned lower save restores after a visit to Bellwether");return;
    }
    publishWorld(reload->worldGeneration);
    input.yawRadians=savedLower.yaw;
    input.pitchRadians=savedLower.pitch;
    step();
    if(game.Snapshot().rescuePrompt!=RescuePrompt::Climb) {
        Check(false,"a lower save with Bellwether progress retains its original climb action");return;
    }
    ++input.commands.interact;
    step();
    for(unsigned tick=0; tick<1800 && game.Snapshot().rescue.equipmentStowed; ++tick)step();
    const auto exterior=game.LatestCampaignBoundary();
    Check(game.Snapshot().rescue.exteriorSide && !game.Snapshot().rescue.equipmentStowed &&
          game.Snapshot().chapterCompanion.bellwetherArrival==Stage::Seated &&
          game.Snapshot().chapterDialogue.line==Line::None && injuryEntries==1 && ankleCues.size()==2 &&
          exterior && exterior->id==cp::CheckpointId::SafeExit && keepsTownProgress(*exterior),
          "reascending from the lower save keeps Kit in Bellwether and retains every earned preparation");
}

void TestEndpointRecovery(std::shared_ptr<const gameplay::simulation::TriangleSupportSurface> terrain) {
    namespace sim=gameplay::simulation;namespace cp=gameplay::campaign;
    const auto record=LookoutCheckpoint(*terrain);
    const auto anchor=sim::kWorldRoutePoints.back();
    Check(cp::Validate(record),"canonical old forest save remains valid with new demo endpoint");
    auto outside=record;outside.position.x=40;outside.position.z=60;
    Check(!cp::Validate(outside),"old arbitrary off-trail position cannot be a valid persistent checkpoint");
    sim::GameSimulation simulation(sim::ProductionGameSimulationConfig());std::uint64_t sequence=100;
    const auto inside=[](float x,float z){bool hit=false;for(const auto& e:surroundings_layout::edges)
        if((e.a[2]>z)!=(e.b[2]>z)&&x<(e.b[0]-e.a[0])*(z-e.a[2])/(e.b[2]-e.a[2])+e.a[0])hit=!hit;return hit;};
    for(unsigned cycle=0;cycle<3;++cycle) {
        const auto token=simulation.BeginCampaignRestore(record);
        Check(token && simulation.CommitCampaignRestore(*token,{token->worldGeneration,record.zone},terrain,{},sequence),
              "repeat load/retry commits canonical lookout on actual final support");
        if(!token)return;
        // Match PublishDevelopmentWorldReadiness: the final native fixture owns
        // the whole scene, not only the restored destination zone.
        for(std::size_t zone=0;zone<sim::kWorldZones.size();++zone) {
            const sim::WorldZoneToken ready{token->worldGeneration,static_cast<sim::WorldZoneId>(zone)};
            if(zone==0)simulation.PublishWorldZoneReadiness(ready,sim::ZoneReadiness::Ready);
            else simulation.PublishChapterTerrain(ready,terrain);
        }
        gameplay::simulation::InputSnapshot neutral;neutral.damageEnabled=false;neutral.yawRadians=record.yaw;
        simulation.StepFixed(neutral,1.f/60.f,++sequence);
        bool contained=true,sawDodge=false,sawCrouch=false;float maxSpeed=0;
        gameplay::simulation::InputSnapshot input;input.damageEnabled=false;input.moveForward=1;input.runHeld=true;input.yawRadians=2.570255f;
        for(unsigned tick=0;tick<600;++tick) {
            if(cycle==1 && tick>=420){input.runHeld=false;input.crouchHeld=true;}
            if(cycle==2 && tick%40==0) {++input.commands.dodge;}
            simulation.StepFixed(input,1.f/60.f,++sequence);
            const auto& snap=simulation.Snapshot();contained=contained&&inside(snap.playerX,snap.playerZ)&&snap.playerGrounded;
            maxSpeed=std::max(maxSpeed,snap.playerMovementSpeedMetresPerSecond);sawDodge|=snap.dodgeActive;sawCrouch|=snap.crouchActive;
        }
        Check(contained,"actual held-run/crouch/repeated-dodge simulation cannot cross temporary closure");
        Check(std::hypot(simulation.Snapshot().playerX-anchor.x,simulation.Snapshot().playerZ-anchor.z)>17.5f,
              "movement reaches the temporary barrier beyond arrival waypoint");
        std::cout<<"Endpoint cycle="<<cycle<<" position="<<simulation.Snapshot().playerX<<","<<simulation.Snapshot().playerZ<<" maxSpeed="<<maxSpeed<<'\n';
        if(cycle==1)Check(sawCrouch,"crouch input reaches authoritative lowered posture");
        if(cycle==2)Check(sawDodge,"dodge input reaches authoritative dodge motion");
        if(cycle==0)Check(maxSpeed>3.19f,"endpoint approach exercises actual maximum run speed");
        input={};input.damageEnabled=false;input.moveForward=1;input.runHeld=true;
        for(unsigned tick=0;tick<700;++tick) {
            const auto& snap=simulation.Snapshot();const float dx=anchor.x-snap.playerX,dz=anchor.z-snap.playerZ;
            if(std::hypot(dx,dz)<.4f)break;
            input.yawRadians=std::atan2(dx,-dz);simulation.StepFixed(input,1.f/60.f,++sequence);
        }
        Check(std::hypot(simulation.Snapshot().playerX-anchor.x,simulation.Snapshot().playerZ-anchor.z)<.5f,
              "temporary endpoint permits return/backtracking to persistent lookout anchor");
        Check(simulation.LatestCampaignBoundary() && cp::Validate(*simulation.LatestCampaignBoundary()),
              "movement does not replace the canonical safe checkpoint with a blocked/off-trail position");
    }
}

void TestBellwetherResidentRosters(
    const std::shared_ptr<const gameplay::simulation::TriangleSupportSurface>& terrain) {
    namespace sim=gameplay::simulation;
    using gameplay::bellwether::Specialist;
    using namespace gameplay::traversal;
    const auto* view=gameplay::FindDevelopmentCheckpoint("bellwether-mill-artificer");
    if(!view) {Check(false,"the mill artificer checkpoint is registered");return;}
    for(const auto specialist:{Specialist::RecordKeeper,Specialist::Artificer}) {
        auto config=sim::ProductionGameSimulationConfig();
        config.bellwetherTavernKeeperAdmitted=true;
        config.bellwetherSpecialist=specialist;
        sim::GameSimulation game(config);
        game.SetDevelopmentRescueJourney(true,true);
        const auto generation=game.Snapshot().worldRoute.generation;
        if(!game.PublishChapterTerrain({generation,sim::WorldZoneId::TombExterior},terrain)) {
            Check(false,"the mill checkpoint can publish authored terrain");
            return;
        }
        const bool staged=gameplay::StageDevelopmentCheckpointSimulation(game,*view);
        const auto& state=game.Snapshot();
        if(specialist==Specialist::RecordKeeper) {
            Check(!staged && !state.artificer,"the church roster cannot stage the mill artificer");
            const auto* returnView=gameplay::FindDevelopmentCheckpoint("bellwether-return-to-kit");
            Check(returnView && gameplay::StageDevelopmentCheckpointSimulation(game,*returnView) &&
                  state.tavernKeeper && state.recordKeeper && !state.artificer &&
                  state.waysideArchive.registerInterpreted,
                  "the church roster completes the first register reading including the air ward offer and returns to Kit");
            continue;
        }
        Check(staged && state.artificer && state.tavernKeeper && !state.recordKeeper && state.playerGrounded,
              "the authored route reaches the artificer with Kit and the tavern keeper in the mill roster");
        if(!staged || !state.artificer)return;
        const auto& foot=state.artificer->foot;
        const auto support=ChapterExteriorStepSupport(*terrain,foot[0],foot[2],.28f,1.78f);
        const float sightY=std::min(state.playerSupportWorldY+1.5f,foot[1]+1.5f);
        Check(support.grounded && foot[0]==kBellwetherMillArtificerMark.x && foot[2]==kBellwetherMillArtificerMark.z &&
              std::abs(foot[1]-support.worldY)<.001f &&
              terrain->NonWalkableVolumeClear(state.playerX,state.playerZ,foot[0],foot[2],sightY-.025f,sightY+.025f,.025f),
              "the artificer stands on real support at a clear working-side approach");
    }

    auto combinedConfig=sim::ProductionGameSimulationConfig();
    combinedConfig.bellwetherCombinedResidents=true;
    combinedConfig.bellwetherTavernKeeperAdmitted=true;
    combinedConfig.bellwetherSpecialist=Specialist::Artificer; // preserves authored staging policy
    sim::GameSimulation combined(combinedConfig);
    Check(combined.PublishBellwetherResidents(kTownResidentMask) &&
          !combined.Snapshot().tavernKeeper && !combined.Snapshot().recordKeeper,
          "combined residency starts at the town pair before the chapter terrain is published");
    const auto* millView=gameplay::FindDevelopmentCheckpoint("bellwether-mill-artificer");
    if(!millView) {Check(false,"the authored mill checkpoint is registered");return;}
    combined.SetDevelopmentRescueJourney(true,true);
    const auto generation=combined.Snapshot().worldRoute.generation;
    if(!combined.PublishChapterTerrain({generation,sim::WorldZoneId::TombExterior},terrain)) {
        Check(false,"combined residency can load the authored Bellwether terrain");
        return;
    }
    const auto stagedRoster=static_cast<ResidentMask>(kTavernKeeperResident|kArtificerResident);
    Check(combined.PublishBellwetherResidents(stagedRoster),"two admitted residents can be published together");
    Check(!combined.PublishBellwetherResidents(static_cast<ResidentMask>(stagedRoster|kRecordKeeperResident)) &&
          !combined.PublishBellwetherResidents(0x20u),
          "third and unknown resident bits are rejected");
    Check(combined.PublishBellwetherResidents(stagedRoster),"resident publication is idempotent");
    const bool staged=millView && gameplay::StageDevelopmentCheckpointSimulation(combined,*millView);
    Check(staged && combined.Snapshot().artificer && combined.Snapshot().tavernKeeper,
          "combined admission keeps authored mill checkpoint staging intact");
    if(!staged)return;

    sim::GameSimulation combinedHandoff(combinedConfig);
    combinedHandoff.SetDevelopmentRescueJourney(true,true);
    const auto handoffGeneration=combinedHandoff.Snapshot().worldRoute.generation;
    const auto* handoffView=gameplay::FindDevelopmentCheckpoint("bellwether-record-keeper-handoff");
    const bool handoffTerrain=combinedHandoff.PublishChapterTerrain(
        {handoffGeneration,sim::WorldZoneId::TombExterior},terrain);
    const bool handoffRoster=combinedHandoff.PublishBellwetherResidents(kTownResidentMask);
    const bool handoffStaged=handoffTerrain && handoffRoster && handoffView &&
        gameplay::StageDevelopmentCheckpointSimulation(combinedHandoff,*handoffView);
    const auto& handoffState=combinedHandoff.Snapshot();
    Check(handoffStaged && handoffState.playerGrounded && handoffState.recordKeeper &&
          handoffState.tavernKeeper && !handoffState.artificer &&
          handoffState.chapterDialogue.line==gameplay::dialogue::Line::RecordKeeperRegister &&
          handoffState.waysideArchive.registerInterpreted,
          "combined Artificer profile can stage the church handoff when the published town roster includes the record keeper");

    const auto tickBefore=combined.Snapshot().tickIndex;
    Check(combined.PublishBellwetherResidents(kEastResidentMask) &&
          combined.Snapshot().tickIndex==tickBefore && combined.Snapshot().artificer && combined.Snapshot().salvager &&
          !combined.Snapshot().tavernKeeper && !combined.Snapshot().recordKeeper,
          "east admission immediately publishes both resident poses without stepping or saving");
    const auto artificerFoot=combined.Snapshot().artificer->foot;
    const auto salvagerFoot=combined.Snapshot().salvager->foot;
    const auto westRoster=static_cast<ResidentMask>(kTavernKeeperResident|kRelicDealerResident);
    Check(combined.PublishBellwetherResidents(westRoster) &&
          combined.Snapshot().tickIndex==tickBefore && combined.Snapshot().relicDealer &&
          combined.Snapshot().tavernKeeper && !combined.Snapshot().recordKeeper &&
          !combined.Snapshot().artificer && !combined.Snapshot().salvager,
          "the west pair uses the same two admissions and retains the tavern keeper");
    Check(combined.PublishBellwetherResidents(kTownResidentMask) && !combined.Snapshot().relicDealer &&
          !combined.Snapshot().relicDealerTradeAvailable && !combined.Snapshot().artificer &&
          !combined.Snapshot().salvager && combined.Snapshot().tavernKeeper,
          "town admission evicts the west actor and its interaction from the immutable snapshot");
    Check(combined.PublishBellwetherResidents(kEastResidentMask) && combined.Snapshot().artificer &&
          combined.Snapshot().salvager && combined.Snapshot().artificer->foot==artificerFoot &&
          combined.Snapshot().salvager->foot==salvagerFoot,
          "re-admission restores the persisted east actor poses");

    const auto* repeatVisit=gameplay::FindDevelopmentCheckpoint("bellwether-repeat-visit");
    Check(combined.PublishBellwetherResidents(kTownResidentMask) && repeatVisit &&
          gameplay::StageDevelopmentCheckpointSimulation(combined,*repeatVisit),
          "the combined performance route stages the same completed room as the doorway route");
    gameplay::validation::BellwetherDoorwayProbe probe;
    if(!probe.Start(combined.Snapshot(),gameplay::validation::BellwetherMeasurementRoute::EastRoundTrip)) {
        Check(false,"the combined performance route admits the staffed town pair");return;
    }
    const auto startTick=combined.Snapshot().tickIndex;
    unsigned eastVisits=0;
    bool atEast=false;
    const auto deadlineTicks=static_cast<std::uint64_t>(probe.kResidentRoundTripDeadlineSeconds*60);
    while(combined.Snapshot().tickIndex-startTick<deadlineTicks && !probe.Complete() && !probe.Failed()) {
        const auto& state=combined.Snapshot();
        const auto input=probe.Next(state);
        if(probe.PhaseName()=="east-fork") {
            if(!atEast) {
                atEast=true;
                ++eastVisits;
                Check(std::hypot(state.playerX-kBellwetherSalvagerMark.x,
                                 state.playerZ-kBellwetherSalvagerMark.z)<.045f && state.playerGrounded,
                      "the normal player motor reaches the grounded salvager's fork mark");
                auto missingResident=probe;
                Check(missingResident.Next(state).paused && missingResident.Failed(),
                      "the fork hold rejects a stale town roster");
                if(!combined.PublishBellwetherResidents(kEastResidentMask)) break;
            }
        } else if(atEast && probe.PhaseName()=="doorway-inbound") {
            atEast=false;
            if(!combined.PublishBellwetherResidents(kTownResidentMask)) break;
        }
        if(!input.paused) combined.StepFixed(input,1.f/60.f,state.inputPublicationSequence+1);
        combined.ClearEvents();
    }
    Check(probe.Complete() && probe.Returns()==2 && eastVisits==2 &&
          combined.Snapshot().tickIndex-startTick>=3600 &&
          combined.Snapshot().tavernKeeper && combined.Snapshot().recordKeeper,
          "the combined input schedule walks to the east fork and back into the staffed tavern twice within the measurement deadline");
}

void TestBellwetherRelicDealerVisit(
    const std::shared_ptr<const gameplay::simulation::TriangleSupportSurface>& terrain) {
    namespace sim=gameplay::simulation;
    using namespace gameplay::traversal;
    using gameplay::bellwether::Specialist;
    using gameplay::dialogue::Line;
    auto config=sim::ProductionGameSimulationConfig();
    config.bellwetherSpecialist=Specialist::RelicDealer;
    config.bellwetherTavernKeeperAdmitted=true;
    sim::GameSimulation game(config);
    game.SetDevelopmentRescueJourney(true,true);
    const auto* visit=gameplay::FindDevelopmentCheckpoint("bellwether-relic-dealer");
    const auto generation=game.Snapshot().worldRoute.generation;
    const bool ready=visit && game.PublishChapterTerrain({generation,sim::WorldZoneId::TombExterior},terrain) &&
        gameplay::StageDevelopmentCheckpointSimulation(game,*visit);
    const auto& state=game.Snapshot();
    if(!ready) {
        std::cerr<<"Relic dealer route stopped at "<<state.playerX<<','<<state.playerZ<<'\n';
        Check(false,"the ordinary player motor can walk from the tavern to the dealer's mark");return;
    }
    const auto& stallLamp=state.fireEmitters[3];
    bool stallLampAnchored=true;
    for(std::size_t axis=0;axis<3;++axis)
        stallLampAnchored &= stallLamp.worldFromFlame[12+axis]==gameplay::bellwether::kRelicStallLampFlame[axis] &&
            stallLamp.worldFromLight[12+axis]==gameplay::bellwether::kRelicStallLampLight[axis];
    Check(state.fireEmitterCount==4 &&
          stallLamp.stableId==gameplay::effects::kBellwetherRelicStallLampEmitterId &&
          stallLamp.strength>0 && stallLamp.zone==gameplay::ShowcaseZone::Outside && stallLampAnchored,
          "the admitted dealer approach selects the serviced relic-stall lamp in fixed light slot three");
    const auto support=ChapterExteriorStepSupport(*terrain,kBellwetherRelicDealerStand.x,
        kBellwetherRelicDealerStand.z,.28f,1.78f);
    Check(support.grounded && state.relicDealer && state.tavernKeeper && state.chapterCompanion.grounded &&
          !state.recordKeeper && !state.artificer && !state.salvager && state.relicDealerTradeAvailable &&
          std::abs(state.relicDealer->foot[1]-support.worldY)<.001f,
          "the dealer fits the authored support and the existing three-actor roster");
    if(!state.relicDealer)return;

    sim::InputSnapshot input;
    input.damageEnabled=false;input.tutorialEnabled=false;
    input.yawRadians=visit->yaw;
    input.pitchRadians=visit->pitch;
    input.commands.interact=state.lastConsumedInteractSequence;
    const auto advance=[&] {game.StepFixed(input,1.f/60.f,state.inputPublicationSequence+1);};
    const auto dealerFoot=state.relicDealer->foot;
    // Leave the authored centerline so the work stance and customer-facing
    // stance are distinct while the player stays at the counter.
    input.moveStrafe=-1.f;
    for(unsigned tick=0;tick<20;++tick)advance();
    input.moveStrafe=0.f;
    for(unsigned tick=0;tick<240;++tick)advance();
    const float expectedDealerYaw=std::atan2(state.playerX-dealerFoot[0],dealerFoot[2]-state.playerZ);
    Check(state.relicDealer && state.relicDealerTradeAvailable && state.relicDealer->foot==dealerFoot &&
          std::abs(expectedDealerYaw-gameplay::bellwether::kRelicDealerRestYaw)>.12f &&
          std::abs(std::remainder(state.relicDealer->yaw-expectedDealerYaw,6.28318530718f))<.03f,
          "the dealer keeps facing a customer waiting at the counter after the first glance expires");
    input.yawRadians=visit->yaw+3.14159265359f;
    ++input.commands.interact;
    advance();
    Check(!state.relicDealerTradeAvailable && state.chapterDialogue.line==Line::None,
          "a player facing away cannot start the dealer's trade caption");
    for(unsigned tick=0;tick<150;++tick)advance();
    Check(state.relicDealer && std::abs(state.relicDealer->yaw-gameplay::bellwether::kRelicDealerRestYaw)<.03f,
          "the dealer returns to the work stance when the customer looks away after the first glance");
    input.yawRadians=visit->yaw;
    const auto revision=game.CampaignBoundaryRevision();
    const auto purse=state.treasurePurse;
    ++input.commands.interact;
    advance();
    Check(state.chapterDialogue.line==Line::RelicDealerOrdinarySale &&
          gameplay::dialogue::RequiresChapterCaption(state.chapterDialogue.line) &&
          state.chapterDialogue.source.x==state.relicDealer->foot[0] &&
          state.chapterDialogue.source.z==state.relicDealer->foot[2] &&
          state.treasurePurse==purse && game.CampaignBoundaryRevision()==revision,
          "the normal action starts the source-backed caption and leaves the purse and save intact");
}

void TestBellwetherSalvagerPractice(
    const std::shared_ptr<const gameplay::simulation::TriangleSupportSurface>& terrain) {
    namespace sim=gameplay::simulation;
    namespace cp=gameplay::campaign;
    using namespace gameplay::bellwether;
    using namespace gameplay::traversal;
    using gameplay::dialogue::Line;
    auto config=sim::ProductionGameSimulationConfig();
    config.bellwetherSpecialist=Specialist::Salvager;
    config.bellwetherTavernKeeperAdmitted=true;
    sim::GameSimulation game(config);
    game.SetDevelopmentRescueJourney(true,true);
    const auto* checkpoint=gameplay::FindDevelopmentCheckpoint("bellwether-salvager-shore");
    const auto generation=game.Snapshot().worldRoute.generation;
    const bool ready=checkpoint && game.PublishChapterTerrain({generation,sim::WorldZoneId::TombExterior},terrain) &&
        gameplay::StageDevelopmentCheckpointSimulation(game,*checkpoint);
    Check(ready,"the player can walk from the earned tavern to the salvager's grounded fork");
    if(!ready)return;
    const auto& snap=game.Snapshot();
    const auto starting=*game.LatestCampaignBoundary();
    Check(snap.salvager && snap.tavernKeeper && !snap.recordKeeper && !snap.artificer &&
          snap.salvagerAction==SalvagerAction::StartPractice && !starting.salvagerShorePracticeCompleted,
          "the admitted river resident owns the first practice prompt within the three-character roster");
    if(!snap.salvager)return;
    sim::InputSnapshot input;
    input.damageEnabled=false;
    input.tutorialEnabled=false;
    input.yawRadians=snap.playerYawRadians;
    input.pitchRadians=snap.playerPitchRadians;
    input.commands.interact=snap.lastConsumedInteractSequence;
    std::uint16_t peakBreath=0;
    const auto advance=[&] {
        game.StepFixed(input,1.f/60.f,snap.inputPublicationSequence+1);
        peakBreath=std::max(peakBreath,snap.shorePracticeBreathTicksRemaining);
    };
    const auto walkTo=[&](BellwetherStation mark) {
        for(unsigned tick=0;tick<1600;++tick) {
            const float dx=mark.x-snap.playerX,dz=mark.z-snap.playerZ;
            const float distance=std::hypot(dx,dz);
            if(distance<.012f) {
                input.moveForward=0.f;
                input.runHeld=false;
                advance();
                return true;
            }
            input.yawRadians=std::atan2(dx,-dz);
            input.moveForward=std::min(1.f,distance/.055f);
            input.runHeld=false;
            advance();
        }
        std::cerr<<"Salvager walk blocked at "<<snap.playerX<<','<<snap.playerZ
                 <<" en route to "<<mark.x<<','<<mark.z<<'\n';
        return false;
    };
    input.yawRadians+=3.14159265f;
    ++input.commands.interact;advance();
    Check(snap.shorePracticeStage==ShorePracticeStage::Idle && snap.salvagerAction==SalvagerAction::None,
          "looking away does not start practice");
    input.yawRadians=checkpoint->yaw;advance();
    ++input.commands.interact;advance();
    Check(snap.shorePracticeStage==ShorePracticeStage::FindDryMark && snap.chapterDialogue.line==Line::SalvagerShoreTask &&
          snap.chapterDialogue.source.x==snap.salvager->foot[0] && snap.chapterDialogue.source.z==snap.salvager->foot[2],
          "the normal action starts the named caption at the salvager's terrain-bound position");
    input.paused=true;
    advance();
    Check(snap.shorePracticeStage==ShorePracticeStage::FindDryMark && snap.salvagerAction==SalvagerAction::None &&
          snap.chapterDialogue.paused,"pause suspends the caption and the availability of practice actions");
    input.paused=false;
    const auto& shore=kBellwetherRiverLanding;
    for(auto station=shore.begin();station!=shore.end()-2;++station)
        if(!walkTo(*station)) {Check(false,"shore practice follows the authored causeway");return;}
    if(!walkTo(kBellwetherRiverDryMark)) {Check(false,"the dry mark is reachable");return;}
    Check(snap.shorePracticeStage==ShorePracticeStage::EnterShallows && !snap.waterContact.wetGround &&
          snap.shorePracticeBreathTicksRemaining==0 &&
          !game.LatestCampaignBoundary()->salvagerShorePracticeCompleted,
          "the dry mark prepares the drill without starting the breath timer or awarding completion");
    if(!walkTo(shore[shore.size()-2]) || !walkTo(shore.back())) {
        Check(false,"the practice waterline is reachable through the ordinary movement motor");return;
    }
    Check(snap.shorePracticeStage==ShorePracticeStage::Retreat && snap.waterContact.wetGround &&
          peakBreath==kShorePracticeBreathTicks &&
          snap.shorePracticeBreathTicksRemaining>0 &&
          snap.shorePracticeBreathTicksRemaining<=kShorePracticeBreathTicks &&
          !game.LatestCampaignBoundary()->salvagerShorePracticeCompleted,
          "wet contact starts finite breath and reaching the rail asks for a timed return");
    const auto breathAtRail=snap.shorePracticeBreathTicksRemaining;
    const auto revisionAtRail=game.CampaignBoundaryRevision();
    const auto vitalityAtRail=snap.playerVitals;
    input.paused=true;
    for(unsigned tick=0;tick<kShorePracticeBreathTicks;++tick)advance();
    Check(snap.shorePracticeBreathTicksRemaining==breathAtRail && snap.shorePracticeStage==ShorePracticeStage::Retreat,
          "pause freezes the remaining breath even across the whole active budget");
    input.paused=false;
    for(unsigned tick=0;tick<breathAtRail;++tick)advance();
    Check(snap.shorePracticeStage==ShorePracticeStage::RecoverBreath && snap.shorePracticeBreathTicksRemaining==0 &&
          snap.waterContact.wetGround && snap.playerVitals.vitality==vitalityAtRail.vitality &&
          snap.playerVitals.halfHeart==vitalityAtRail.halfHeart &&
          game.CampaignBoundaryRevision()==revisionAtRail && !game.LatestCampaignBoundary()->salvagerShorePracticeCompleted,
          "expiration requests a safe dry recovery without damage or saving an incomplete drill");
    if(!walkTo(kBellwetherRiverDryMark)) {Check(false,"dry recovery remains reachable after expiration");return;}
    Check(snap.shorePracticeStage==ShorePracticeStage::EnterShallows && snap.shorePracticeBreathTicksRemaining==0,
          "recovering on the dry mark makes the same exercise available for retry");
    peakBreath=0;
    if(!walkTo(shore[shore.size()-2]) || !walkTo(shore.back())) {
        Check(false,"a fresh breath attempt reaches the rail");return;
    }
    Check(snap.shorePracticeStage==ShorePracticeStage::Retreat && peakBreath==kShorePracticeBreathTicks &&
          snap.shorePracticeBreathTicksRemaining>0 && snap.shorePracticeBreathTicksRemaining<=peakBreath,
          "retry starts a fresh full budget on first wet contact and carries it to the rail");
    if(!walkTo(kBellwetherRiverDryMark)) {Check(false,"the wet mark can be left safely");return;}
    Check(snap.shorePracticeStage==ShorePracticeStage::ReportBack && !snap.waterContact.wetGround &&
          snap.shorePracticeBreathTicksRemaining==0,
          "timely dry footing clears the timer and advances the report without requiring a rig or ward");
    for(auto station=shore.rbegin()+2;station!=shore.rend();++station)
        if(!walkTo(*station)) {Check(false,"the reporting route can be retraced");return;}
    if(!walkTo(kBellwetherSalvagerMark)) {Check(false,"the salvager can be revisited");return;}
    input.yawRadians=checkpoint->yaw;advance();
    const auto revision=game.CampaignBoundaryRevision();
    Check(snap.salvagerAction==SalvagerAction::ReportPractice &&
          !game.LatestCampaignBoundary()->salvagerShorePracticeCompleted,
          "the player recovers completion through a deliberate report at the fork");
    ++input.commands.interact;advance();
    const auto& completed=game.LatestCampaignBoundary();
    Check(completed && completed->salvagerShorePracticeCompleted &&
          completed->schema==std::max(starting.schema,cp::kSalvagerShorePracticeSchema) &&
          completed->kitCompassOwned==starting.kitCompassOwned &&
          game.CampaignBoundaryRevision()==revision+1 && completed->id==starting.id &&
          completed->position.x==starting.position.x && completed->position.z==starting.position.z &&
          completed->treasurePurse==starting.treasurePurse && completed->millPreparation==starting.millPreparation &&
          completed->airWardLearned==starting.airWardLearned && snap.chapterDialogue.line==Line::SalvagerShoreReturn,
          "the lesson saves once at the earned tavern boundary without changing other preparations");
    if(!completed)return;
    const auto restore=game.BeginCampaignRestore(*completed);
    Check(restore && game.CommitCampaignRestore(*restore,{restore->worldGeneration,completed->zone},terrain,input) &&
          snap.salvagerShorePracticeCompleted && snap.shorePracticeStage==ShorePracticeStage::Idle &&
          snap.shorePracticeBreathTicksRemaining==0 &&
          snap.chapterDialogue.line==Line::None,"the saved outcome restores without a live exercise or caption");

    const auto* rigTrial=gameplay::FindDevelopmentCheckpoint("bellwether-rig-leak-trial");
    if(!rigTrial || !gameplay::StageDevelopmentCheckpointSimulation(game,*rigTrial)) {
        Check(false,"the accepted rig-trial fixture also admits the salvager");return;
    }
    for(auto station=shore.rbegin()+2;station!=shore.rend();++station)
        if(!walkTo(*station)) {Check(false,"a rig carrier can retrace the river path to the salvager");return;}
    if(!walkTo(kBellwetherSalvagerMark)) {Check(false,"a rig carrier reaches the fork");return;}
    input.yawRadians=checkpoint->yaw;
    input.commands.interact=snap.lastConsumedInteractSequence;
    advance();
    Check(snap.salvagerAction==SalvagerAction::StartPractice,"carrying the rig does not remove the breath lesson");
    ++input.commands.interact;advance();
    for(auto station=shore.begin();station!=shore.end()-2;++station)
        if(!walkTo(*station)) {Check(false,"the rig carrier can return to the practice landing");return;}
    if(!walkTo(kBellwetherRiverDryMark) || !walkTo(shore[shore.size()-2]) || !walkTo(shore.back())) {
        Check(false,"a rig carrier can choose to practise at the rail");return;
    }
    Check(snap.shorePracticeBreathTicksRemaining>0 && snap.millAction==MillAction::None,
          "the active breath cue has the landing while both preparations are available");
    for(unsigned tick=0;tick<kShorePracticeBreathTicks;++tick)advance();
    Check(snap.shorePracticeStage==ShorePracticeStage::RecoverBreath && snap.millAction==MillAction::StartLeakTest,
          "an expired breath drill leaves the rig option available at the same rail");
    ++input.commands.interact;advance();
    for(unsigned tick=0;tick<125;++tick)advance();
    if(!walkTo(kBellwetherRiverDryMark)) {Check(false,"the rig carrier can return to dry stone");return;}
    Check(snap.millAction==MillAction::ConfirmSeal && !snap.salvagerShorePracticeCompleted,
          "the leak test can be finished after changing approaches");
    ++input.commands.interact;advance();
    Check(snap.millPreparation==MillPreparation::RigTested && snap.shorePracticeBreathTicksRemaining==0 &&
          !snap.salvagerShorePracticeCompleted,"the rig seal and breath lesson retain independent completion");
}

void TestBellwetherMillRepairAndLeakTrial(
    const std::shared_ptr<const gameplay::simulation::TriangleSupportSurface>& terrain) {
    namespace sim=gameplay::simulation;
    namespace cp=gameplay::campaign;
    using namespace gameplay::traversal;
    using gameplay::bellwether::MillAction;
    using gameplay::bellwether::MillLeakTestPhase;
    using gameplay::bellwether::MillPreparation;
    auto config=sim::ProductionGameSimulationConfig();
    config.bellwetherSpecialist=gameplay::bellwether::Specialist::Artificer;
    config.bellwetherTavernKeeperAdmitted=true;
    sim::GameSimulation game(config);
    game.SetDevelopmentRescueJourney(true,true);
    const auto* view=gameplay::FindDevelopmentCheckpoint("bellwether-mill-drive-tested");
    const auto generation=game.Snapshot().worldRoute.generation;
    const bool ready=view && game.PublishChapterTerrain({generation,sim::WorldZoneId::TombExterior},terrain) &&
        gameplay::StageDevelopmentCheckpointSimulation(game,*view);
    const auto& state=game.Snapshot();
    Check(ready && state.millAction==MillAction::TakeRig &&
          state.millPreparation==MillPreparation::GearingVerified && !state.millDriveTesting &&
          std::abs(state.millDriveAngleRadians-gameplay::bellwether::kMillDriveTestRadians)<.001f,
          "the real workbench route fits and turns the drive before the artificer offers the rig");
    if(!ready)std::cerr<<"Mill repair stopped at "<<state.playerX<<','<<state.playerZ
        <<" stage "<<unsigned(state.millPreparation)<<" action "<<unsigned(state.millAction)<<'\n';
    if(!ready)return;

    // The continuous wheel is presentation state derived from fixed-step time,
    // not campaign progress. Check an unrepaired yard, an operating save reload,
    // pause, and a pre-wheel save schema against the same production authority.
    {
        const auto* yardView=gameplay::FindDevelopmentCheckpoint("bellwether-mill-yard");
        sim::GameSimulation unrepaired(config);
        unrepaired.SetDevelopmentRescueJourney(true,true);
        const auto yardGeneration=unrepaired.Snapshot().worldRoute.generation;
        const bool yardReady=yardView && unrepaired.PublishChapterTerrain(
            {yardGeneration,sim::WorldZoneId::TombExterior},terrain) &&
            gameplay::StageDevelopmentCheckpointSimulation(unrepaired,*yardView);
        Check(yardReady && unrepaired.Snapshot().millPreparation==MillPreparation::Unexamined &&
              unrepaired.Snapshot().millWaterwheelAngleRadians==0.f,
              "the unrepaired mill yard publishes a stopped waterwheel");
        sim::InputSnapshot running;
        running.damageEnabled=false;running.tutorialEnabled=false;
        if(yardReady) {
            for(unsigned tick=0;tick<120;++tick)unrepaired.StepFixed(running);
            Check(unrepaired.Snapshot().millWaterwheelAngleRadians==0.f,
                  "fixed-step time cannot start the wheel before gearing is verified");
        }

        const auto operating=game.LatestCampaignBoundary();
        sim::GameSimulation restored(config);
        const auto restore=[&](const gameplay::campaign::Checkpoint& checkpoint,
                               sim::GameSimulation& target) {
            const auto token=target.BeginCampaignRestore(checkpoint);
            return token && target.CommitCampaignRestore(*token,
                {token->worldGeneration,checkpoint.zone},terrain,{});
        };
        Check(operating && operating->millPreparation==MillPreparation::GearingVerified &&
              restore(*operating,restored) &&
              restored.Snapshot().millWaterwheelAngleRadians==0.f,
              "an operating mill reload starts from a deterministic zero presentation phase");
        if(operating && restored.Snapshot().millPreparation==MillPreparation::GearingVerified) {
            running.yawRadians=operating->yaw;running.pitchRadians=operating->pitch;
            for(unsigned tick=0;tick<60;++tick)restored.StepFixed(running);
            const float afterOneSecond=restored.Snapshot().millWaterwheelAngleRadians;
            Check(std::abs(afterOneSecond-.5f)<.0001f,
                  "the wheel advances at 0.5 radians per active simulation second");
            auto paused=running;paused.paused=true;
            Check(restored.AdvanceFrame(paused,.5)==0 &&
                  restored.Snapshot().millWaterwheelAngleRadians==afterOneSecond,
                  "a paused frame freezes the wheel angle");

            sim::GameSimulation repeated(config);
            const bool repeatedRestore=restore(*operating,repeated);
            for(unsigned tick=0;repeatedRestore && tick<60;++tick)repeated.StepFixed(running);
            Check(repeatedRestore && repeated.Snapshot().millWaterwheelAngleRadians==afterOneSecond,
                  "reloading and replaying the same fixed ticks reproduces the wheel phase");
            for(unsigned tick=0;tick<800;++tick)restored.StepFixed(running);
            Check(restored.Snapshot().millWaterwheelAngleRadians>=0.f &&
                  restored.Snapshot().millWaterwheelAngleRadians<6.2831855f,
                  "the long-running wheel phase stays within one revolution");

            const auto legacy=SettledTavernCheckpoint(*terrain);
            sim::GameSimulation olderSave(config);
            const bool legacyRestored=restore(legacy,olderSave);
            for(unsigned tick=0;legacyRestored && tick<120;++tick)olderSave.StepFixed(running);
            Check(legacyRestored && olderSave.Snapshot().millPreparation==MillPreparation::Unexamined &&
                  olderSave.Snapshot().millWaterwheelAngleRadians==0.f,
                  "an older save without mill preparation keeps the wheel stopped");
        }
    }

    sim::InputSnapshot input;
    input.damageEnabled=false;input.tutorialEnabled=false;
    input.commands.interact=state.lastConsumedInteractSequence;
    input.yawRadians=state.playerYawRadians;input.pitchRadians=state.playerPitchRadians;
    const auto step=[&] {
        game.StepFixed(input,1.f/60.f,state.inputPublicationSequence+1);
        game.ClearEvents();
    };
    const auto walkTo=[&](BellwetherStation point) {
        for(unsigned tick=0;tick<1800;++tick) {
            const float dx=point.x-state.playerX,dz=point.z-state.playerZ;
            const float distance=std::hypot(dx,dz);
            if(distance<.008f) {
                input.moveForward=0;input.runHeld=false;
                step();
                return true;
            }
            input.yawRadians=std::atan2(dx,-dz);
            input.moveForward=std::min(1.f,distance/.055f);
            input.runHeld=distance>.3f;
            step();
        }
        return false;
    };
    const auto interact=[&] {++input.commands.interact;step();};
    const auto repairRevision=game.CampaignBoundaryRevision();
    if(!state.artificer){Check(false,"the rig handoff presents the artificer");return;}
    const auto artificerFoot=state.artificer->foot;
    for(unsigned tick=0;tick<240;++tick)step();
    const float expectedArtificerYaw=std::atan2(state.playerX-artificerFoot[0],artificerFoot[2]-state.playerZ);
    Check(state.artificer && state.artificer->foot==artificerFoot && state.millAction==MillAction::TakeRig &&
          std::abs(expectedArtificerYaw-gameplay::bellwether::kArtificerRestYaw)>.12f &&
          std::abs(std::remainder(state.artificer->yaw-expectedArtificerYaw,6.28318530718f))<.03f &&
          game.CampaignBoundaryRevision()==repairRevision,
          "the artificer keeps facing a player waiting to take the rig after the first glance expires");
    interact();
    Check(state.residentGreeting==gameplay::dialogue::Line::ArtificerGreeting && state.HasChapterInteractPrompt(),
          "an artificer who has handed over the rig still offers Talk");
    interact();
    Check(state.millPreparation==MillPreparation::RigTrialReady && state.millAction==MillAction::None &&
          state.chapterDialogue.line==gameplay::dialogue::Line::ArtificerGreeting &&
          state.chapterDialogue.source.x==artificerFoot[0] && state.chapterDialogue.source.z==artificerFoot[2] &&
          game.CampaignBoundaryRevision()==repairRevision+1,
          "only taking the rig from the artificer earns the seal trial and the hand-off saves once");
    const auto& mill=kBellwetherMillApproach;
    if(!walkTo(mill.back())) {Check(false,"can leave the mill bench with the rig");return;}
    for(auto station=mill.rbegin()+1;station!=mill.rend()-1;++station)
        if(!walkTo(*station)) {Check(false,"can retrace the mill approach with the rig");return;}
    if(!walkTo(kBellwetherSalvagerMark)) {Check(false,"can reach the river path with the rig");return;}
    const auto& landing=kBellwetherRiverLanding;
    for(auto station=landing.begin();station!=landing.end()-2;++station)
        if(!walkTo(*station)) {Check(false,"can follow the dry causeway with the rig");return;}
    if(!walkTo(kBellwetherRiverLandingView)) {Check(false,"can reach the dry test starting point");return;}
    constexpr auto shallows=kBellwetherRiverLanding.back();
    const auto trialBoundaryRevision=game.CampaignBoundaryRevision();
    interact();
    Check(state.millLeakTestPhase==MillLeakTestPhase::Idle &&
          game.CampaignBoundaryRevision()==trialBoundaryRevision,
          "a dry start cannot begin or save the leak test");
    if(!walkTo(shallows)) {Check(false,"can walk to the wet trial mark");return;}
    Check(state.millAction==MillAction::StartLeakTest && state.waterContact.wetGround,
          "the test appears only in grounded, shallow river contact");
    interact();
    input.paused=true;
    for(unsigned tick=0;tick<125;++tick)step();
    Check(state.millLeakTestPhase==MillLeakTestPhase::Testing && state.millAction==MillAction::None,
          "pause cannot count toward the wet hold");
    input.paused=false;
    if(!walkTo(kBellwetherRiverDryMark)) {Check(false,"can step back to dry stone early");return;}
    interact();
    Check(!state.waterContact.wetGround && state.millLeakTestPhase==MillLeakTestPhase::Idle &&
          state.millPreparation==MillPreparation::RigTrialReady &&
          game.CampaignBoundaryRevision()==trialBoundaryRevision,
          "leaving the water early aborts the test without earning the seal");
    if(!walkTo(shallows)) {Check(false,"can re-enter the shallows for a retry");return;}
    interact();
    for(unsigned tick=0;tick<115;++tick)step();
    Check(state.millLeakTestPhase==MillLeakTestPhase::Testing,
          "an uninterrupted hold still requires the last part of the two seconds");
    for(unsigned tick=0;tick<9;++tick)step();
    interact();
    const auto unconfirmed=game.LatestCampaignBoundary();
    Check(state.millLeakTestPhase==MillLeakTestPhase::ReturnToDry && state.millAction==MillAction::None &&
          unconfirmed && unconfirmed->millPreparation==MillPreparation::RigTrialReady &&
          game.CampaignBoundaryRevision()==trialBoundaryRevision,
          "a complete wet hold cannot be confirmed or saved while still in the shallows");
    if(!unconfirmed)return;
    sim::GameSimulation reloaded(config);
    const auto reload=[&](const cp::Checkpoint& record) {
        const auto token=reloaded.BeginCampaignRestore(record);
        return token && reloaded.CommitCampaignRestore(*token,{token->worldGeneration,record.zone},terrain,{});
    };
    Check(reload(*unconfirmed) && reloaded.Snapshot().millLeakTestPhase==MillLeakTestPhase::Idle &&
          reloaded.Snapshot().millPreparation==MillPreparation::RigTrialReady,
          "reloading discards an unconfirmed wet trial");
    if(!walkTo(kBellwetherRiverDryMark)) {Check(false,"can return dry after a full hold");return;}
    Check(state.millAction==MillAction::ConfirmSeal && !state.waterContact.wetGround,
          "dry stone offers confirmation after a successful wet hold");
    interact();
    const auto tested=game.LatestCampaignBoundary();
    const auto confirmationRevision=game.CampaignBoundaryRevision();
    interact();
    Check(tested && tested->millPreparation==MillPreparation::RigTested && cp::Validate(*tested) &&
          tested->position.x==unconfirmed->position.x && tested->position.z==unconfirmed->position.z &&
          confirmationRevision==trialBoundaryRevision+1 && game.CampaignBoundaryRevision()==confirmationRevision &&
          state.millAction==MillAction::None && state.millLeakTestPhase==MillLeakTestPhase::Idle,
          "dry confirmation earns one durable seal at the existing tavern boundary");
    const bool testedReloaded=tested && reload(*tested) &&
        reloaded.Snapshot().millPreparation==MillPreparation::RigTested;
    const float testedReloadPhase=reloaded.Snapshot().millWaterwheelAngleRadians;
    sim::InputSnapshot resumed;
    resumed.damageEnabled=false;resumed.tutorialEnabled=false;
    if(testedReloaded) {
        resumed.yawRadians=tested->yaw;resumed.pitchRadians=tested->pitch;
        reloaded.StepFixed(resumed);
    }
    float resumedPhaseDelta=reloaded.Snapshot().millWaterwheelAngleRadians-testedReloadPhase;
    if(resumedPhaseDelta<0.f)resumedPhaseDelta+=6.2831855f;
    Check(testedReloaded && std::abs(resumedPhaseDelta-(.5f/60.f))<.0001f,
          "a confirmed seal reloads with the waterwheel still running");
}

void TestBellwetherRepeatVisitCheckpoint(
    const std::shared_ptr<const gameplay::simulation::TriangleSupportSurface>& terrain) {
    namespace sim=gameplay::simulation;
    auto config=sim::ProductionGameSimulationConfig();
    config.bellwetherTavernKeeperAdmitted=true;
    sim::GameSimulation capture(config);
    capture.SetDevelopmentRescueJourney(true,true);
    const auto* view=gameplay::FindDevelopmentCheckpoint("bellwether-repeat-visit");
    const auto generation=capture.Snapshot().worldRoute.generation;
    gameplay::DevelopmentCheckpointStageEvidence evidence;
    const bool staged=view && capture.PublishChapterTerrain({generation,sim::WorldZoneId::TombExterior},terrain) &&
        gameplay::StageDevelopmentCheckpointSimulation(capture,*view,&evidence);
    const auto& state=capture.Snapshot();
    if(!staged) {
        std::cerr<<"Repeat visit stopped at "<<state.playerX<<','<<state.playerZ
                 <<" with Kit phase "<<unsigned(state.chapterCompanion.bellwetherArrival);
        if(const auto& visit=evidence.bellwetherVisit)
            std::cerr<<", roadside captions "<<visit->roadsideCaptions<<", welcome "<<visit->welcomeCaption
                     <<", exchange captions "<<visit->exchangeCaptions<<", quiet returns "<<visit->quietReturns;
        std::cerr<<'\n';
    }
    Check(staged && evidence.bellwetherVisit && evidence.bellwetherVisit->roadsideCaptions==3 &&
          evidence.bellwetherVisit->welcomeCaption && evidence.bellwetherVisit->exchangeCaptions==3 &&
          evidence.bellwetherVisit->quietReturns==2 && std::hypot(state.playerX-view->cameraX,state.playerZ-view->cameraZ)<.01f,
          "the exact render replay starts at the old lookout and reaches the authored room again after two quiet returns");
    if(!staged)return;
    auto obstructed=state;
    obstructed.tavernDoor.opening=0.f;
    gameplay::validation::BellwetherDoorwayProbe blockedProbe;
    Check(!blockedProbe.Start(obstructed),"the performance route rejects a closed tavern door at admission");
    Check(blockedProbe.Start(state),"the performance route accepts the staffed open entrance");
    obstructed=state;
    obstructed.tavernDoor.destination=0.f;
    const auto interrupted=blockedProbe.Next(obstructed);
    Check(interrupted.paused && blockedProbe.Failed(),"a closing door invalidates an in-progress performance route");
    gameplay::validation::BellwetherDoorwayProbe probe;
    if(!probe.Start(state)) {Check(false,"the measured route admits the completed tavern visit");return;}
    unsigned steps=0;
    bool squareReached=false;
    while(steps++<9000 && !probe.Complete() && !probe.Failed()) {
        const auto input=probe.Next(state);
        squareReached|=probe.PhaseName()=="square" &&
            state.playerZ>gameplay::traversal::kBellwetherTavernRoute[gameplay::traversal::kBellwetherSouthDoorStation].z;
        if(!input.paused)capture.StepFixed(input,1.f/60.f,state.inputPublicationSequence+1);
        capture.ClearEvents();
    }
    Check(probe.Complete() && !probe.Failed() && squareReached && probe.Returns()==2 && steps>3600,
          "the wall-clock runner's exact input schedule walks through the authored portal both ways for two visits");

    using gameplay::bellwether::DoorAction;
    const auto* closedView=gameplay::FindDevelopmentCheckpoint("bellwether-south-door-closed");
    const bool closed=closedView && gameplay::StageDevelopmentCheckpointSimulation(capture,*closedView);
    Check(closed && state.tavernDoor.opening==0.f && state.tavernDoorAction==DoorAction::Open,
          "the ordinary interaction closes the real tavern door after the staffed arrival");
    if(!closed)return;
    const auto carryReach=[&] {
        const auto pose=gameplay::bellwether::TavernDoor::PoseAt(state.tavernDoor.opening);
        const auto sill=gameplay::traversal::kBellwetherTavernRoute[gameplay::traversal::kBellwetherSouthDoorStation];
        const float z=sill.z+.29f;
        const float floor=terrain->Query(sill.x,z).worldY;
        return gameplay::items::ComputeRewardLanternForwardClearance(sill.x,z,
            0.f,-1.f,false,true,floor,terrain.get(),&pose);
    };
    const float closedReach=carryReach();
    Check(closedReach<.65f,"the shared carry clearance retracts the lantern before the closed leaf");
    sim::InputSnapshot input;
    input.damageEnabled=false;
    const auto step=[&](unsigned ticks) {
        for(unsigned tick=0;tick<ticks;++tick) {
            capture.StepFixed(input,1.f/60.f,state.inputPublicationSequence+1);
            capture.ClearEvents();
        }
    };
    input.yawRadians=0.f;input.moveForward=1.f;
    step(100);
    const float stoppedAt=state.playerZ-gameplay::bellwether::kSouthDoorHinge[2];
    Check(stoppedAt>.24f && stoppedAt<.38f && state.tavernDoor.opening==0.f,
          "the normal player motor cannot pass the closed door");
    input.moveForward=0.f;input.yawRadians=.95f;
    step(1);
    Check(state.tavernDoorAction==DoorAction::Open,"the player can reach the latch from the ramp");
    input.commands.interact=state.lastConsumedInteractSequence+1;
    step(100);
    Check(state.tavernDoor.opening==1.f,"the door opens from the ramp through the shared interaction input");
    Check(carryReach()>closedReach+1.f,"opening the leaf restores held-item clearance down the doorway lane");
    input.yawRadians=0.f;input.moveForward=1.f;
    for(unsigned tick=0;tick<140 && state.playerZ>117.76f;++tick)step(1);
    Check(state.playerZ<117.8f,"the ordinary player motor crosses the same threshold once open");
    input.moveForward=0.f;input.yawRadians=-.94f;
    step(1);
    Check(state.tavernDoorAction==DoorAction::Close,"the open leaf can be operated from inside the room");
    input.commands.interact=state.lastConsumedInteractSequence+1;
    step(100);
    const float stopped=state.tavernDoor.opening;
    const float stoppedX=state.playerX,stoppedZ=state.playerZ;
    step(30);
    Check(stopped>0.f && stopped<1.f && state.tavernDoor.opening==stopped &&
          state.playerX==stoppedX && state.playerZ==stoppedZ,
          "the inward swing stops at the player and never pushes them");
    // Exit around the tip of the halted leaf. Walking north along the door's
    // centreline would require passing through the solid door.
    constexpr float clearX=gameplay::bellwether::kSouthDoorHinge[0]+gameplay::bellwether::TavernDoor::kSwingRadius+
        gameplay::kPlayerCollisionRadius+.10f;
    input.yawRadians=0.f;input.moveStrafe=1.f;
    for(unsigned tick=0;tick<140 && state.playerX<clearX;++tick)step(1);
    input.moveStrafe=0.f;
    step(100);
    if(state.tavernDoor.opening!=0.f)
        std::cerr<<"Tavern closing stopped at opening "<<state.tavernDoor.opening
                 <<" with player at "<<state.playerX<<','<<state.playerSupportWorldY<<','<<state.playerZ<<'\n';
    Check(state.playerX>=clearX && state.tavernDoor.opening==0.f,
          "the player can sidestep the stalled leaf and let it finish closing");
    input.yawRadians=3.14159265f;
    step(1);
    Check(state.tavernDoorAction==DoorAction::Open,"the player can reach the closed latch from the hearth side");
    input.commands.interact=state.lastConsumedInteractSequence+1;
    step(100);
    Check(state.tavernDoor.opening==1.f,"the same interaction reopens the door from inside");

    using gameplay::traversal::BellwetherStation;
    const auto sill=gameplay::traversal::kBellwetherTavernRoute[gameplay::traversal::kBellwetherSouthDoorStation];
    const auto walkTo=[&](BellwetherStation point) {
        for(unsigned tick=0;tick<300;++tick) {
            const float dx=point.x-state.playerX,dz=point.z-state.playerZ;
            const float distance=std::hypot(dx,dz);
            if(distance<.012f) {
                input.moveForward=0.f;
                return true;
            }
            input.yawRadians=std::atan2(dx,-dz);
            input.moveForward=std::min(1.f,distance/.055f);
            step(1);
        }
        return false;
    };
    const BellwetherStation eastApproach{sill.x+.88f,sill.z+1.85f};
    const bool linedUp=walkTo({sill.x,state.playerZ}) && walkTo({sill.x,eastApproach.z}) && walkTo(eastApproach);
    Check(linedUp,"a player returning from the square can approach the east side of the open doorway");
    if(!linedUp)return;

    input.yawRadians=0.f;
    input.moveForward=1.f;
    step(120);
    const bool crossed=state.playerGrounded && state.playerZ<sill.z-1.5f &&
        std::abs(state.playerX-eastApproach.x)<.015f && state.tavernDoor.opening==1.f;
    if(!crossed)
        std::cerr<<"East approach ended at "<<state.playerX<<','<<state.playerZ
                 <<" grounded="<<state.playerGrounded<<" door="<<state.tavernDoor.opening<<'\n';
    Check(crossed,"the direct east-side approach clears the open doorway without a sidestep");
    if(!crossed)return;

    // The handrail starts farther down the ramp. Use the landing to approach
    // the east jamb independently of the rail's contact.
    const float landingZ=sill.z+.55f;
    const bool exited=walkTo({eastApproach.x,landingZ});
    Check(exited,"the same east-side lane clears the exit");
    if(!exited)return;
    const BellwetherStation jambApproach{sill.x+1.10f,landingZ};
    const bool atJamb=walkTo(jambApproach);
    Check(atJamb,"the landing admits a separate approach to the east jamb");
    if(!atJamb)return;

    input.yawRadians=0.f;
    input.moveForward=1.f;
    step(100);
    // The oak upright on the east jamb stands 135 mm proud of the masonry.
    // This lane grazes its bevel. The motor should stop one capsule radius
    // from the timber, within a single walking step.
    const float jambGap=state.playerZ-(sill.z+.135f);
    const bool stoppedAtJamb=state.playerGrounded && state.tavernDoor.opening==1.f &&
        std::abs(state.playerX-jambApproach.x)<.015f &&
        std::abs(jambGap-gameplay::kPlayerCollisionRadius)<.055f;
    if(!stoppedAtJamb)
        std::cerr<<"East jamb gap="<<jambGap<<" at "<<state.playerX<<','<<state.playerZ<<'\n';
    Check(stoppedAtJamb,"the player's shoulder meets the timber east jamb while the leaf stays parked");

    const bool recentered=walkTo(jambApproach) && walkTo({sill.x,landingZ});
    Check(recentered && walkTo({sill.x,sill.z-1.5f}) && state.playerGrounded && state.tavernDoor.opening==1.f,
          "backing up and stepping toward the center lets the player return through the same open door");
}

void TestBellwetherBenchmarkTrack(const std::shared_ptr<const gameplay::simulation::TriangleSupportSurface>& terrain)
{
    namespace sim=gameplay::simulation;
    auto config=sim::ProductionGameSimulationConfig();
    config.bellwetherTavernKeeperAdmitted=true;
    sim::GameSimulation capture(config);
    capture.SetDevelopmentRescueJourney(true,true);
    const auto* view=gameplay::FindDevelopmentCheckpoint("bellwether-repeat-visit");
    const auto generation=capture.Snapshot().worldRoute.generation;
    const bool staged=view && capture.PublishChapterTerrain({generation,sim::WorldZoneId::TombExterior},terrain) &&
        gameplay::StageDevelopmentCheckpointSimulation(capture,*view);
    const auto& state=capture.Snapshot();
    using gameplay::validation::BellwetherMeasurementRoute;
    gameplay::validation::BellwetherDoorwayProbe benchmark;
    if(!staged || !benchmark.Start(state,BellwetherMeasurementRoute::BenchmarkTrack)) {
        Check(false,"the Bellwether benchmark starts from the staffed repeat-visit seed");return;
    }
    std::vector<std::string_view> benchmarkPhases;
    std::array<unsigned,4> movingTicks{};
    constexpr std::array<std::string_view,4> measured{"gate","market","threshold","staffed-interior"};
    for(unsigned tick=0;tick<14400 && !benchmark.Complete() && !benchmark.Failed();++tick) {
        const auto frame=benchmark.Next(state);
        const auto phase=benchmark.PhaseName();
        if(benchmarkPhases.empty() || phase!=benchmarkPhases.back()) benchmarkPhases.push_back(phase);
        for(std::size_t section=0; section<measured.size(); ++section)
            if(phase==measured[section] && frame.moveForward>0.f && !frame.hasAuthoritativePlayerPose)
                ++movingTicks[section];
        if(!frame.paused) capture.StepFixed(frame,1.f/60.f,state.inputPublicationSequence+1);
        capture.ClearEvents();
    }
    if(!benchmark.Complete()) std::cerr<<"Bellwether benchmark stopped at "<<state.playerX<<','<<state.playerZ
        <<" station "<<benchmark.Station()<<" phase "<<benchmark.PhaseName()<<'\n';
    Check(benchmark.Complete() && benchmarkPhases==std::vector<std::string_view>{
              "warmup-outbound","gate","market","threshold","staffed-interior","complete"} &&
          std::ranges::all_of(movingTicks,[](unsigned count){return count>60;}),
          "Bellwether track covers all four measured sections with ordinary movement and complete progression");
}

void TestFullSurroundings(bool benchmarkOnly=false)
{
    std::string diagnostic;
    auto owner=LoadCollapse(diagnostic);
    std::shared_ptr<const gameplay::simulation::TriangleSupportSurface> terrain;
    std::shared_ptr<const PreparedForestDressing> original;
    TombDressingBuildReport tomb; GraveyardDressingReport graves; ForestDressingBuildReport forest;
    ForestUnderstoryReport understory; ForestRockReport rocks; ForestDeadwoodReport wood; ForestRoadClueReport clue;
    const bool ready=AppendPreparedTombDressing(kRoot/"assets",owner,tomb,diagnostic) &&
        AppendChapterTerrain(kRoot/"assets",owner,terrain,diagnostic) &&
        AppendPreparedGraveyard(kRoot/"assets",owner,terrain,graves,diagnostic) &&
        AppendBellwetherShell(kRoot/"assets",owner,terrain,diagnostic) &&
        PrepareForestDressing(kRoot/"assets",original,diagnostic,terrain.get()) &&
        AppendPreparedForestDressing(*original,owner,forest,diagnostic) &&
        AppendPreparedForestUnderstory(kRoot/"assets",owner,*terrain,understory,diagnostic) &&
        AppendPreparedForestRocks(kRoot/"assets",owner,terrain,rocks,diagnostic) &&
        AppendPreparedForestDeadwood(kRoot/"assets",owner,terrain,wood,diagnostic) &&
        AppendForestRoadClue(kRoot/"assets",owner,terrain,clue,diagnostic) &&
        ConsolidateWorldBakedMaterialFamilies(owner,diagnostic);
    Check(ready,diagnostic);if(!ready)return;
    if(benchmarkOnly) {
        std::shared_ptr<const PreparedForestSurroundings> authored;
        const bool open=AppendPreparedForestSurroundings(kRoot/"assets",*original,owner,terrain,authored,diagnostic,
            ForestRoadEnd::Bellwether);
        Check(open,diagnostic);
        if(open)TestBellwetherBenchmarkTrack(terrain);
        return;
    }
    const auto baseline=owner;const auto baselineTerrain=terrain;
    const auto originalPlacements=original->placements;
    std::shared_ptr<const PreparedForestSurroundings> result;
    const bool accepted=AppendPreparedForestSurroundings(kRoot/"assets",*original,owner,terrain,result,diagnostic);
    Check(accepted,diagnostic);if(!accepted)return;
    const auto& r=result->report;
    if(auditContainment) {AuditBoundary(*baselineTerrain,false);AuditBoundary(*terrain);TestEndpointRecovery(terrain);}
    Check(r.extraTrees==416 && r.addedTreeTriangles==190784 && r.boundarySectionsContained && r.boundaryContained && r.arrivalPortalRuns==0 &&
          r.fenceRuns+r.naturalBankRuns+r.rockRuns==surroundings_layout::edges.size() && r.openWoodlandRuns==0 && r.terminalFencePosts>0 && r.fenceTriangles==r.fenceRuns*48+r.terminalFencePosts*12 && r.boundaryCollisionTriangles==r.fenceRuns*20+r.terminalFencePosts*8+r.rockTriangles,
          "full study owns exact additional trees and closed rendered boundary and temporary endpoint after mapped arrival approach");
    Check(r.treeContactTriangles==horde::tests::kForestSurroundingsTreeContactTriangles &&
          r.understoryClumps==120 && r.understoryTriangles==70560 &&
          r.bellwetherBackdropTrees==0 && r.bellwetherUnderstoryClumps==0,
          "the closed forest study keeps its real lower tree contact and original roster");
    Check(owner.materials.size()==baseline.materials.size() && owner.primitives.size()==baseline.primitives.size() &&
          owner.indices.size()==baseline.indices.size()+r.addedIndices && owner.HasValidTriangleProvenance(),
          "full study reuses all existing material/primitive/asset roles without capacity growth");
    Check(terrain!=baselineTerrain && terrain->TriangleCount()==baselineTerrain->TriangleCount() &&
          terrain->NonWalkableTriangleCount()==baselineTerrain->NonWalkableTriangleCount()+r.boundaryCollisionTriangles+r.treeContactTriangles &&
          result->terrain==terrain && original->placements.size()==originalPlacements.size(),
          "immutable boundary publication retains original ground and existing nonwalkable geometry");
    // Compare the playable corridor to the original support, rather than
    // declaring every pre-existing obstruction a new fence regression.
    constexpr std::array<std::array<float,2>,7> route{{{-33.7f,-12.8f},{-28.7f,-5.8f},{-15.7f,.2f},
        {-17.7f,15.2f},{-3.7f,20.2f},{13.3f,36.2f},{22.3f,50.2f}}};
    bool clearance=true;std::size_t clearanceProbes=0;
    for(std::size_t segment=1;segment<route.size();++segment) {
        const auto a=route[segment-1],b=route[segment];const float dx=b[0]-a[0],dz=b[1]-a[1],len=std::hypot(dx,dz);
        const int steps=int(std::ceil(len/.15f));
        for(int i=0;i<=steps;++i)for(float lateral:{-1.2f,0.f,1.2f}) {
            const float x=a[0]+dx*float(i)/steps-dz/len*lateral,z=a[1]+dz*float(i)/steps+dx/len*lateral;
            const auto ground=baselineTerrain->Query(x,z);if(!ground.found)continue;
            for(float height:{.75f,1.8f}) {
                const bool oldClear=baselineTerrain->NonWalkableVolumeClear(x,z,x,z,ground.worldY+.05f,ground.worldY+height,.22f);
                const bool newClear=terrain->NonWalkableVolumeClear(x,z,x,z,ground.worldY+.05f,ground.worldY+height,.22f);
                if(oldClear && !newClear && clearance)std::cerr<<"New route obstruction at "<<x<<","<<z<<" height="<<height<<'\n';
                clearance=clearance && (!oldClear || newClear);++clearanceProbes;
            }
        }
    }
    Check(clearance,"actual new boundary solids retain standing/crouched route width wherever the original scene was clear");
    std::size_t treeApproachProbes=0;
    for(const auto& tree:horde::scene::surroundings_layout::trees) {
        const auto ground=baselineTerrain->Query(tree.x,tree.z);
        for(unsigned angle=0;angle<16;++angle)for(float height:{.75f,1.8f}) {
            const float theta=float(angle)*6.28318530718f/16;
            const bool clear=terrain->NonWalkableVolumeClear(tree.x+std::cos(theta)*1.5f,tree.z+std::sin(theta)*1.5f,
                tree.x,tree.z,ground.worldY+.05f,ground.worldY+height,.22f);
            Check(!clear,"every added root/trunk blocks standing and crouched radial approach, including open-arrival-accessible trees");
            ++treeApproachProbes;
        }
    }
    Check(treeApproachProbes==13312,"all416 added tree contacts receive32 approach probes");
    using namespace horde::vulkan::raytracing;
    const auto flags=static_cast<std::uint32_t>(RtInstanceFlag::StaticPbr);
    RtStaticMeshSlot packed;
    Check(packed.Initialize(std::array{StaticRtAssetRegistration{0,100,flags,0,&owner}},diagnostic),diagnostic);
    const auto source=std::make_shared<const RtStaticMeshSlot>(packed);
    // Exercise source-specific removal/restore plumbing with a fresh exact set.
    // This is deliberately NOT an admitted ray-contributor/visibility proof.
    std::vector<std::uint32_t> omissions;
    for(const auto& primitive:source->PrimitiveMetadata())for(std::size_t i=primitive.indexOffset;i<primitive.indexOffset+primitive.indexCount;i+=3) {
        bool far=source->TriangleRegions()[i/3]==StaticTriangleRegion::ExteriorDressing;
        for(unsigned c=0;c<3;++c)far=far && source->Vertices()[primitive.vertexOffset+source->Indices()[i+c]].position[2]>60.f;
        if(far)omissions.push_back(static_cast<std::uint32_t>(i/3));
    }
    auto proof=RtStaticTriangleOmissions::Create(source,0,omissions,diagnostic);
    Check(proof && !omissions.empty(),"fresh480 exact-source subset passes CPU structural admission only");
    auto copy=[&](bool reduced) {
        RtStaticMeshCopy op;
        bool good=op.Begin(source,diagnostic,reduced?0u:UINT32_MAX,kAllStaticTriangleRegions,reduced?proof:nullptr,true);
        for(unsigned turn=0;good&&!op.Ready()&&turn<512;++turn)good=op.Advance(1024*1024,diagnostic);
        Check(good && op.Ready(),"bounded candidate source copy reaches complete publication");return op.Take();
    };
    auto reduced=copy(true);auto restored=copy(false);
    Check(reduced && reduced->Indices().size()+omissions.size()*3==source->Indices().size() &&
          restored && restored->Indices()==source->Indices() && restored->SharesVertexPayloadWith(*source),
          "fresh480 source removal and full restoration preserve exact index/immutable vertex ownership");
    RtStaticMeshSlot foreign;Check(foreign.Initialize(std::array{StaticRtAssetRegistration{0,100,flags,0,&baseline}},diagnostic),diagnostic);
    RtStaticMeshCopy rejectForeign;
    Check(!rejectForeign.Begin(std::make_shared<const RtStaticMeshSlot>(foreign),diagnostic,0,kAllStaticTriangleRegions,proof,true),
          "candidate480 subset cannot be reused for original64 geometry");
    auto recreatedOwner=baseline;auto recreatedTerrain=baselineTerrain;std::shared_ptr<const PreparedForestSurroundings> recreated;
    Check(AppendPreparedForestSurroundings(kRoot/"assets",*original,recreatedOwner,recreatedTerrain,recreated,diagnostic) &&
          ForestRepresentationDigest(recreatedOwner,{})==ForestRepresentationDigest(owner,{}),
          "independent native recreation rebuilds identical full candidate geometry/material/provenance");
    const auto digest=ForestRepresentationDigest(owner,{});const auto retained=terrain;const auto prior=result;
    Check(!AppendPreparedForestSurroundings(kRoot/"assets",*original,owner,terrain,result,diagnostic) &&
          ForestRepresentationDigest(owner,{})==digest && terrain==retained && result==prior,
          "repeated append cannot combine two populations or duplicate boundary colliders");

    Check(!AppendPreparedForestSurroundings(kRoot/"missing-assets",*original,owner,terrain,result,diagnostic) &&
          ForestRepresentationDigest(owner,{})==digest && terrain==retained && result==prior,
          "failed candidate preparation preserves all already published geometry/support/receipts");
    if(!auditContainment) {
        recreatedOwner=baseline;
        recreatedTerrain=baselineTerrain;
        recreated.reset();
        const bool open=AppendPreparedForestSurroundings(kRoot/"assets",*original,recreatedOwner,
            recreatedTerrain,recreated,diagnostic,ForestRoadEnd::Bellwether);
        Check(open,diagnostic);
        if(open) {
            const auto& road=recreated->report;
            Check(road.bellwetherRoadRuns==2 && road.boundarySectionsContained && !road.boundaryContained &&
                  road.extraTrees==r.extraTrees && road.rockRuns==r.rockRuns &&
                  road.fenceRuns+2==r.fenceRuns && road.fenceTriangles+84==r.fenceTriangles,
                  "the live forest opens only the two road spans and retains the closed sections and full tree roster");
            Check(road.bellwetherBackdropTrees==bellwether_woodland::kBellwetherCopses.size() &&
                  road.bellwetherBackdropTriangles==bellwether_woodland::kTreeTriangles &&
                  road.treeContactTriangles==r.treeContactTriangles+bellwether_woodland::kTreeContactTriangles,
                  "the live chapter admits every surveyed tree with its lower trunk and existing material families");
            Check(road.bellwetherUnderstoryClumps==bellwether_woodland::kSouthUnderstory.size() &&
                  road.bellwetherUnderstoryTriangles==bellwether_woodland::kUnderstoryTriangles &&
                  recreatedTerrain->NonWalkableTriangleCount()==baselineTerrain->NonWalkableTriangleCount()+
                      road.treeContactTriangles+road.boundaryCollisionTriangles,
                  "Bellwether's low planting shares the existing families and adds no obstacle faces");
            for(const auto& tree:bellwether_woodland::kBellwetherCopses) {
                const auto mark=gameplay::traversal::BellwetherMapStation(tree.east,tree.north);
                const auto ground=recreatedTerrain->Query(mark.x,mark.z);
                for(float height:{.75f,1.8f})for(float dx:{-1.2f,1.2f})for(float dz:{-1.2f,1.2f}) {
                    const float bottom=ground.worldY+.05f,top=ground.worldY+height;
                    Check(ground.found &&
                          baselineTerrain->NonWalkableVolumeClear(mark.x+dx,mark.z+dz,mark.x,mark.z,bottom,top,.22f) &&
                          !recreatedTerrain->NonWalkableVolumeClear(mark.x+dx,mark.z+dz,mark.x,mark.z,bottom,top,.22f),
                          "the fitted Bellwether trunk blocks new standing and crouched contact from each side");
                }
            }
            TestBellwetherTavernRoute(recreatedTerrain,true);
            TestBellwetherTavernRoute(recreatedTerrain,false);
            TestBellwetherRepeatVisitCheckpoint(recreatedTerrain);
            TestBellwetherMillRepairAndLeakTrial(recreatedTerrain);
            TestBellwetherSalvagerPractice(recreatedTerrain);
            TestBellwetherRelicDealerVisit(recreatedTerrain);
            TestBellwetherResidentRosters(recreatedTerrain);
        }
    }
    std::cout<<"Surroundings native: trees="<<64+r.extraTrees<<" fences="<<r.fenceRuns<<" natural="<<r.naturalBankRuns
             <<" retainedSupportBytes="<<terrain->RetainedBytes()<<" baseline64SupportBytes="<<baselineTerrain->RetainedBytes()<<" rocks="<<r.rockRuns<<" rockTriangles="<<r.rockTriangles<<" totalSupport="<<terrain->TriangleCount()+terrain->NonWalkableTriangleCount()+terrain->StepTriangleCount()<<" treeContact="<<r.treeContactTriangles<<" openWoodland="<<r.openWoodlandRuns<<" understoryTriangles="<<r.understoryTriangles<<" fenceTriangles="<<r.fenceTriangles<<" boundaryCollision="<<r.boundaryCollisionTriangles<<" crossingProbes="<<r.boundaryProbes
             <<" routeClearanceProbes="<<clearanceProbes<<" cpuSubsetTriangles="<<omissions.size()<<" addedRawBytes="<<r.addedVertices*sizeof(StaticRtVertex)+r.addedIndices*4<<" sourceWitness="<<digest<<'\n';
}

void TestNativeChapterPrimitiveOwnership(bool f01North=false)
{
    using namespace horde::vulkan::raytracing;
    std::string diagnostic;
    AssetManifest manifest;
    StaticMeshAsset owner;
    const auto directory = kRoot / "assets/models/world/runtime/chapter-entry-return-v1";
    const bool imported = AssetManifest::Load(directory / "asset.manifest.json", manifest, diagnostic) &&
        StaticMeshAsset::Load(directory / "collapsed-entry-lod0.runtime.glb", manifest, owner, diagnostic);
    Check(imported, "current chapter entry imports for real primitive ownership proof");
    if (!imported) return;
    auto malformedOwner=owner;
    malformedOwner.triangleRegions.resize(owner.indices.size()/3u+1u,StaticTriangleRegion::Shared);
    TombDressingBuildReport malformedTomb;
    Check(!AppendPreparedTombDressing(kRoot/"assets",malformedOwner,malformedTomb,diagnostic) &&
          malformedOwner.triangleRegions.size()==owner.indices.size()/3u+1u,
          "tomb append rejects excessive provenance without truncating existing source data");
    TombDressingBuildReport tomb;
    ForestDressingBuildReport forest;
    GraveyardDressingReport graveyard;
    ForestUnderstoryReport understory;
    ForestDeadwoodReport deadwood;
    ForestRockReport rocks;
    ForestRoadClueReport roadClue;
    std::shared_ptr<const gameplay::simulation::TriangleSupportSurface> terrain;
    const bool prepared = AppendPreparedTombDressing(kRoot / "assets", owner, tomb, diagnostic) &&
        AppendChapterTerrain(kRoot / "assets", owner, terrain, diagnostic) &&
        [&]{auto malformed=owner;malformed.triangleRegions.resize(owner.indices.size()/3u+1u,StaticTriangleRegion::Shared);
            auto retainedTerrain=terrain;GraveyardDressingReport rejected;
            Check(!AppendPreparedGraveyard(kRoot/"assets",malformed,retainedTerrain,rejected,diagnostic) && retainedTerrain==terrain &&
                  malformed.triangleRegions.size()==owner.indices.size()/3u+1u,
                  "graveyard append rejects excessive provenance and retains prior geometry/contact");
            return AppendPreparedGraveyard(kRoot/"assets",owner,terrain,graveyard,diagnostic);}() &&
        AppendBellwetherShell(kRoot / "assets", owner, terrain, diagnostic) &&
        [&]{CheckCorruptForestProvenance(owner,[&](auto& invalid) {
                ForestDressingBuildReport rejected;
                return AppendPreparedForestDressing(kRoot/"assets",invalid,rejected,diagnostic,terrain.get());
            });
            if(!f01North)return AppendPreparedForestDressing(kRoot/"assets",owner,forest,diagnostic,terrain.get());
              std::shared_ptr<const PreparedForestDressing> roots;
              std::shared_ptr<const F01NorthGrovePrototype> grove;
              if(!PrepareForestDressing(kRoot/"assets",roots,diagnostic,terrain.get()) ||
                 !PrepareF01NorthGrovePrototype(roots,terrain,grove,diagnostic) ||
                 !AppendPreparedF01NorthGrove(*grove,owner,forest,diagnostic))return false;
              terrain=grove->Terrain();
              Check(forest.placedInstances==68 && forest.addedTriangles==343366,
                    "fresh full native ownership proof selects exactly prototype68 geometry");
              PrintForestDigest("f01-north68",owner,forest);
              return true;}() &&
        [&]{CheckCorruptForestProvenance(owner,[&](auto& invalid) {
                ForestUnderstoryReport rejected;
                return AppendPreparedForestUnderstory(kRoot/"assets",invalid,*terrain,rejected,diagnostic);
            });
            return AppendPreparedForestUnderstory(kRoot/"assets",owner,*terrain,understory,diagnostic);}() &&
        [&]{CheckCorruptForestProvenance(owner,[&](auto& invalid) {
                auto retained=terrain;ForestRockReport rejected;
                const bool accepted=AppendPreparedForestRocks(kRoot/"assets",invalid,retained,rejected,diagnostic);
                Check(retained==terrain,"rejected rock ownership must retain authoritative collision support");
                return accepted;
            });
            return AppendPreparedForestRocks(kRoot/"assets",owner,terrain,rocks,diagnostic);}() &&
        [&]{CheckCorruptForestProvenance(owner,[&](auto& invalid) {
                auto retained=terrain;ForestDeadwoodReport rejected;
                const bool accepted=AppendPreparedForestDeadwood(kRoot/"assets",invalid,retained,rejected,diagnostic);
                Check(retained==terrain,"rejected deadwood ownership must retain authoritative collision support");
                return accepted;
            });
            return AppendPreparedForestDeadwood(kRoot/"assets",owner,terrain,deadwood,diagnostic);}() &&
        [&]{CheckCorruptForestProvenance(owner,[&](auto& invalid) {
                auto retained=terrain;ForestRoadClueReport rejected;
                const bool accepted=AppendForestRoadClue(kRoot/"assets",invalid,retained,rejected,diagnostic);
                Check(retained==terrain,"rejected road-clue ownership retains authoritative contact");
                return accepted;
            });
            const auto prior=terrain;
            const auto materialCount=owner.materials.size();
            if(!AppendForestRoadClue(kRoot/"assets",owner,terrain,roadClue,diagnostic))return false;
            Check(roadClue.triangles==144 && roadClue.placements.size()==9 &&
                  owner.materials.size()==materialCount && terrain->TriangleCount()==prior->TriangleCount() &&
                  terrain->StepTriangleCount()==prior->StepTriangleCount() &&
                  terrain->NonWalkableTriangleCount()==prior->NonWalkableTriangleCount()+144,
                  "bounded road cue shares masonry and adds only its same 144 nonwalkable render/contact triangles");
            Check(roadClue.minimumTrailClearance>=1.44f && roadClue.maximumBottomGap<=-.029f,
                  "actual road geometry preserves trail/capsule margin and embeds its bottom perimeter");
            for(const auto& placed:roadClue.placements) {
                Check(!placed.bottomContacts.empty(),"every road piece retains actual bottom-footprint witnesses");
                for(const auto& point:placed.bottomContacts) {
                    const auto under=prior->Query(point[0],point[2]);
                    if(under.found && point[1]<under.worldY-.30f)
                        std::cerr<<"Buried road footprint: source="<<placed.source<<" origin="<<placed.origin[0]<<','
                            <<placed.origin[1]<<','<<placed.origin[2]<<" bottom="<<point[0]<<','<<point[1]<<','<<point[2]
                            <<" groundY="<<under.worldY<<" gap="<<(point[1]-under.worldY)<<'\n';
                    Check(under.found && point[1]<=under.worldY-.029f && point[1]>=under.worldY-.30f,
                          "road base vertices are grounded and burial remains bounded on actual immutable terrain");
                }
                const auto ground=terrain->Query(placed.origin[0],placed.origin[2]);
                Check(ground.found && !terrain->NonWalkableVolumeClear(placed.origin[0],placed.origin[2],
                    placed.origin[0],placed.origin[2],ground.worldY+.01f,ground.worldY+1.6f,.24f),
                    "rendered road solids participate in the existing physical capsule contact");
            }
            for(std::size_t segment=5;segment<=6;++segment) {
                const auto a=gameplay::simulation::kWorldRoutePoints[segment];
                const auto b=gameplay::simulation::kWorldRoutePoints[segment+1];
                const float dx=b.x-a.x,dz=b.z-a.z,len=std::hypot(dx,dz);
                for(unsigned station=0;station<=40;++station)for(float side:{-1.2f,0.f,1.2f}) {
                    const float x=a.x+dx*station/40.f-dz/len*side,z=a.z+dz*station/40.f+dx/len*side;
                    const auto before=prior->Query(x,z),after=terrain->Query(x,z);
                    Check(before.found==after.found && before.worldY==after.worldY &&
                          before.triangle==after.triangle && before.normal==after.normal && before.surface==after.surface,
                          "F03 trail and capsule-side samples retain exact pre-cue ground/support identity");
                    if(before.found)Check(prior->NonWalkableVolumeClear(x,z,x,z,before.worldY+.02f,before.worldY+1.6f,.24f)==
                        terrain->NonWalkableVolumeClear(x,z,x,z,before.worldY+.02f,before.worldY+1.6f,.24f),
                        "road cue cannot add a blocker to the existing trail and capsule margin");
                }
            }
            auto duplicate=owner;auto retained=terrain;ForestRoadClueReport rejected;
            Check(!AppendForestRoadClue(kRoot/"assets",duplicate,retained,rejected,diagnostic) &&
                  retained==terrain && duplicate.vertices.size()==owner.vertices.size() && rejected.placements.empty(),
                  "duplicate road admission rejects atomically without new contact or geometry");
            std::cout<<"F03 road clue: triangles="<<roadClue.triangles<<" verticesBytes="<<roadClue.vertexBytes
                <<" indexBytes="<<roadClue.indexBytes<<" minimumTrailClearance="<<roadClue.minimumTrailClearance
                <<" minimumBottomGap="<<roadClue.minimumBottomGap<<" maximumBottomGap="<<roadClue.maximumBottomGap
                <<" stepTriangles="<<terrain->StepTriangleCount()<<'\n';
            const auto flaskDirectory=kRoot/"assets/models/props/runtime/healing-flask-v1";
            AssetManifest flaskManifest;StaticMeshAsset flask;
            const bool flaskLoaded=AssetManifest::Load(flaskDirectory/"asset.manifest.json",flaskManifest,diagnostic) &&
                StaticMeshAsset::Load(flaskDirectory/"healing-flask-v1.runtime.glb",flaskManifest,flask,diagnostic);
            Check(flaskLoaded,"actual upgrade reuses the existing native flask import");
            if(flaskLoaded) {
                ForestFlaskUpgradePlacement placed;
                const auto beforeVertices=owner.vertices.size(),beforeContact=terrain->NonWalkableTriangleCount();
                const bool fitted=PrepareForestFlaskUpgrade(roadClue,flask,*terrain,placed,diagnostic);
                Check(fitted,diagnostic.empty()?"actual F03 flask fits unchanged dry terrain":diagnostic.c_str());
                if(fitted) {
                    Check(placed.minimumTrailClearance>=1.44f && placed.minimumBottomGap>=-.00001f &&
                          placed.maximumBottomGap<=.03f && owner.vertices.size()==beforeVertices &&
                          terrain->NonWalkableTriangleCount()==beforeContact,
                          "source pickup grounding preserves native scale, trail, terrain and existing contacts");
                    ForestFlaskUpgradePlacement repeat;
                    Check(PrepareForestFlaskUpgrade(roadClue,flask,*terrain,repeat,diagnostic) &&
                          repeat.worldFromItem==placed.worldFromItem && repeat.supportPoint==placed.supportPoint,
                          "source pickup placement is deterministic and does not duplicate runtime geometry");
                    const auto reject=[&](auto road,auto mesh,const char* message) {
                        auto retained=placed;
                        Check(!PrepareForestFlaskUpgrade(road,mesh,*terrain,retained,diagnostic) &&
                              retained.worldFromItem==placed.worldFromItem && retained.supportPoint==placed.supportPoint,message);
                    };
                    auto missing=roadClue;missing.placements.pop_back();reject(missing,flask,"missing waystone rejects atomically");
                    auto doubled=roadClue;doubled.placements.push_back(doubled.placements.back());
                    reject(doubled,flask,"ambiguous waystones cannot select a silent new location");
                    auto malformed=flask;malformed.vertices[0].position[0]=std::numeric_limits<float>::quiet_NaN();
                    reject(roadClue,malformed,"invalid native flask rejects without replacing prior placement");
                    auto unsupported=roadClue;unsupported.placements.back().origin[0]=10000;
                    reject(unsupported,flask,"unsupported world location cannot admit a floating pickup");
                    std::cout<<"F03 flask source: x="<<placed.worldFromItem[12]<<" y="<<placed.worldFromItem[13]
                        <<" z="<<placed.worldFromItem[14]<<" bottomGap="<<placed.minimumBottomGap<<','<<placed.maximumBottomGap
                        <<" trailClearance="<<placed.minimumTrailClearance<<" no gameplay or RT admission\n";
                    TestFlaskPickup(terrain,placed);
                }
            }
            return true;}() &&
        ConsolidateWorldBakedMaterialFamilies(owner, diagnostic);
    Check(prepared, diagnostic.empty() ? "real tomb/terrain/forest preparation succeeds" : diagnostic);
    if (!prepared) return;
    if(auditRestBasins) {
        const auto prior=terrain;auto baseline=owner;
        const auto materials=owner.materials.size(),indices=owner.indices.size();
        std::array<FlaskRestBasinPlacement,2> basins;
        const bool appended=AppendFlaskRestBasins(owner,terrain,basins,diagnostic);
        Check(appended,diagnostic);if(!appended)return;
        Check(ConsolidateWorldBakedMaterialFamilies(owner,diagnostic) &&
            owner.materials.size()==materials && owner.primitives.size()==baseline.primitives.size() &&
            owner.indices.size()==indices+648 && owner.HasValidTriangleProvenance(),
            "actual complete chapter merges basins into its same masonry rows and retains all contributors");
        const horde::vulkan::raytracing::StaticRtAssetRegistration registration{0u,1u,
            static_cast<std::uint32_t>(horde::vulkan::raytracing::RtInstanceFlag::StaticPbr),0u,&owner};
        horde::vulkan::raytracing::RtStaticMeshSlot packed;
        Check(packed.Initialize(std::span(&registration,1),diagnostic),diagnostic);
        const auto lower=gameplay::traversal::kLowerLanding;
        for(float offset:{-.5f,0.f,.5f}) {
            const bool before=prior->NonWalkableVolumeClear(lower.x+offset,lower.z,
                lower.x+offset,lower.z,lower.y+.001f,lower.y+1.8f,gameplay::kPlayerCollisionRadius);
            const bool after=terrain->NonWalkableVolumeClear(lower.x+offset,lower.z,
                lower.x+offset,lower.z,lower.y+.001f,lower.y+1.8f,gameplay::kPlayerCollisionRadius);
            Check(before==after,"removing the boss-room basin leaves lower combat contact unchanged");
        }
        for(std::size_t i=0;i<basins.size();++i) {
            const auto p=basins[i].anchor;
            for(float from:{-1.25f,-.5f,0.f,.5f,1.25f}) {
                const bool before=prior->NonWalkableVolumeClear(p.x,p.z+from,p.x,p.z,
                    p.y+.001f,p.y+1.8f,gameplay::kPlayerCollisionRadius);
                const bool after=terrain->NonWalkableVolumeClear(p.x,p.z+from,p.x,p.z,
                    p.y+.001f,p.y+1.8f,gameplay::kPlayerCollisionRadius);
                Check(before==after,"basins preserve swept canonical rope/arrival approach contact");
            }
        }
        auto config=gameplay::simulation::ProductionGameSimulationConfig();
        config.flaskUtilityCandidate=config.healingFlask1_7=true;
        gameplay::simulation::GameSimulation capture(config);
        const auto* lookout=gameplay::FindDevelopmentCheckpoint("chapter-forest-lookout");
        const bool reached=lookout && gameplay::StageDevelopmentCheckpointForScene(capture,*lookout,[&] {
            using namespace gameplay::simulation;
            for(std::size_t zone=1;zone<kWorldZones.size();++zone)
                capture.PublishChapterTerrain({capture.Snapshot().worldRoute.generation,
                    static_cast<WorldZoneId>(zone)},terrain);
        });
        Check(reached && std::hypot(capture.Snapshot().playerX-basins[1].anchor.x,
                                    capture.Snapshot().playerZ-basins[1].anchor.z)<.01f,
              "the scripted climb clears the actual lookout basin and reaches the saved anchor");
        std::cout<<"Rest basin full chapter packing: triangles=216 materials="<<materials
            <<" primitives="<<owner.primitives.size()<<" no GPU/image claim\n";
        return;
    }
    Check(understory.placements.size()==18 && understory.triangles==17712,
          "real exported terrain supports all bounded understory clumps before native owner packing");
    Check(deadwood.placements.size()==10 && deadwood.triangles==11904 && deadwood.nonWalkableTriangles==11884 && deadwood.stepTriangles==20,
          "real exported terrain supports all four prepared deadwood assets with exact contact");
    {
        namespace sim=gameplay::simulation;
        namespace tr=gameplay::traversal;
        const auto a=sim::kWorldRoutePoints[3],b=sim::kWorldRoutePoints[4];
        const float length=std::hypot(b.x-a.x,b.z-a.z),fx=(b.x-a.x)/length,fz=(b.z-a.z)/length;
        const auto root=deadwood.trailRoot.origin;
        const float fromX=root[0]-fx*.6f,fromZ=root[2]-fz*.6f;
        const auto from=tr::ChapterExteriorStepSupport(*terrain,fromX,fromZ,gameplay::kPlayerCollisionRadius);
        const auto onto=tr::ResolveChapterStepMovement(*terrain,fromX,fromZ,root[0],root[2],
            from.worldY,gameplay::kPlayerCollisionRadius);
        Check(terrain->StepTriangleCount()==20u && from.grounded &&
              !tr::ChapterExteriorMovementClear(*terrain,fromX,fromZ,root[0],root[2],
                  from.worldY,gameplay::kPlayerCollisionRadius) && onto.accepted &&
              onto.support.surface==sim::SupportSurface::Wood && onto.support.worldY>root[1],
              "same actual prepared root blocks legacy collision but admits bounded STEP support");

        // Bare terrain companion fixtures miss the appended trail root. Walk
        // Kit against the actual production dressing/collision owner, keeping
        // the observed player nearby so the escort distance gate stays valid.
        gameplay::dialogue::CompanionRouteFixture kit;
        bool crossedRoot=false,bounded=true,raisedOnWood=false;
        for(unsigned tick=0;tick<6000 && kit.State().waypoint<sim::kWorldRoutePoints.size();++tick) {
            const auto previous=kit.State();
            kit.Step(1.f/60.f,previous.x,previous.z,true,true,false,terrain.get(),true);
            const auto& current=kit.State();
            const auto bare=terrain->Query(current.x,current.z);
            const auto support=tr::ChapterExteriorStepSupport(*terrain,current.x,current.z,.24f);
            bounded&=current.grounded && std::hypot(current.x-previous.x,current.z-previous.z)<=.0301f &&
                std::abs(current.y-previous.y)<=sim::kWorldRouteMaximumStep+.0001f;
            raisedOnWood|=bare.found && support.surface==sim::SupportSurface::Wood && current.y>bare.worldY+.01f;
            crossedRoot|=(current.x-root[0])*fx+(current.z-root[2])*fz>.6f;
        }
        Check(bounded && crossedRoot && raisedOnWood,"Kit crosses the actual prepared root with grounded bounded shared STEP movement");
        Check(kit.State().waypoint==sim::kWorldRoutePoints.size() && kit.State().grounded,
              "Kit reaches the actual dressed lookout without bypassing collision or escort distance");

        struct RouteObservation {
            const sim::GameSimulation* game;
            const sim::TriangleSupportSurface* terrain;
            std::array<float,3> root;
            float fx,fz,lastX=0,lastZ=0,maximumTravel=0;
            bool previousExterior=false,ascent=false,pullUp=false,before=false,after=false,wood=false;
            static void Begin(void*) noexcept {}
            static void Complete(void* user) noexcept {
                auto& o=*static_cast<RouteObservation*>(user);
                const auto& s=o.game->Snapshot();
                o.ascent|=s.rescue.phase==tr::Phase::Ascent;
                o.pullUp|=s.rescue.phase==tr::Phase::PullUp;
                const bool exterior=s.rescue.exteriorSide&&!s.rescue.equipmentStowed;
                if(exterior) {
                    if(o.previousExterior)o.maximumTravel=std::max(o.maximumTravel,
                        std::hypot(s.playerX-o.lastX,s.playerZ-o.lastZ));
                    const float along=(s.playerX-o.root[0])*o.fx+(s.playerZ-o.root[2])*o.fz;
                    o.before|=along<-.5f;o.after|=along>.5f;
                    const auto ground=o.terrain->Query(s.playerX,s.playerZ);
                    o.wood|=std::abs(along)<.4f && s.playerGrounded && ground.found &&
                        s.playerSupportSurface==sim::SupportSurface::Wood &&
                        s.playerSupportWorldY>ground.worldY+.001f;
                }
                o.lastX=s.playerX;o.lastZ=s.playerZ;o.previousExterior=exterior;
            }
        };
        for(const auto name:{"chapter-forest-first-bend","chapter-forest-second-bend","chapter-forest-lookout",
                            "chapter-forest-clue-forward","chapter-forest-clue-reverse"}) {
            const auto* checkpoint=gameplay::FindDevelopmentCheckpoint(name);
            Check(checkpoint && checkpoint->keeperDeathFixedTicks==240u,
                  "canonical exterior route capture explicitly seeds accepted Keeper death/current rules");
            if(!checkpoint)continue;
            sim::GameSimulation capture(sim::ProductionGameSimulationConfig());
            RouteObservation observed{&capture,terrain.get(),root,fx,fz};
            const gameplay::DevelopmentCheckpointStepFixedObservation observer{
                &observed,RouteObservation::Begin,RouteObservation::Complete};
            gameplay::DevelopmentCheckpointStageEvidence evidence;
            const bool staged=gameplay::StageDevelopmentCheckpointForScene(capture,*checkpoint,[&] {
                for(std::size_t zone=1;zone<sim::kWorldZones.size();++zone)
                    Check(capture.PublishChapterTerrain({capture.Snapshot().worldRoute.generation,
                        static_cast<sim::WorldZoneId>(zone)},terrain),"canonical route capture publishes actual prepared terrain");
            },false,&evidence,&observer);
            Check(staged,std::string(name)+" stages through real ascent and prepared root traversal");
            if(!staged) {
                std::cerr<<name<<": "<<gameplay::DevelopmentCheckpointStageFailureName(evidence.failure)
                         <<" at ("<<capture.Snapshot().playerX<<','<<capture.Snapshot().playerZ<<")\n";
                continue;
            }
            const auto& s=capture.Snapshot();
            const auto support=tr::ChapterExteriorStepSupport(*terrain,s.playerX,s.playerZ,gameplay::kPlayerCollisionRadius);
            Check(evidence.failure==gameplay::DevelopmentCheckpointStageFailure::None &&
                  evidence.worldGeneration!=0 && evidence.worldGeneration==evidence.terrainGeneration &&
                  s.modernCombatRules && s.lich.phase==gameplay::LichPhase::Dead && s.lich.health==0 &&
                  s.lich.deathAnimationComplete && s.lich.deathDissolveProgress==1.f && s.lich.roomMistDensityScale==0.f,
                  "canonical exterior capture retains current rules and fully retired diagnostic Keeper");
            Check(observed.ascent && observed.pullUp && observed.before && observed.after && observed.wood &&
                  observed.maximumTravel<=.056f && s.rescue.firstAscentCompleted && s.rescue.exteriorSide &&
                  !s.rescue.equipmentStowed && s.rescue.claimCount==1u && s.rescue.deploymentCount==1u,
                  "route capture crosses root on Wood through bounded fixed-step movement after one physical ascent");
            const bool cameraAndSupport=std::hypot(s.playerX-checkpoint->cameraX,s.playerZ-checkpoint->cameraZ)<.01f &&
                  Near(s.playerYawRadians,checkpoint->yaw) && Near(s.playerPitchRadians,checkpoint->pitch) &&
                  s.playerGrounded && support.grounded && s.playerSupportId==support.id &&
                  Near(s.playerSupportWorldY,support.worldY,.0001f) && s.playerSupportSurface==support.surface &&
                  Near(s.playerHeightDelta,sim::PlayerHeightDelta(support.worldY),.0001f);
            if(!cameraAndSupport)std::cerr<<name<<": pose ("<<s.playerX<<','<<s.playerZ<<','
                <<s.playerYawRadians<<','<<s.playerPitchRadians<<") expected ("<<checkpoint->cameraX<<','
                <<checkpoint->cameraZ<<','<<checkpoint->yaw<<','<<checkpoint->pitch<<") grounded="
                <<s.playerGrounded<<'/'<<support.grounded<<" supportId="
                <<static_cast<int>(s.playerSupportId)<<'/'<<static_cast<int>(support.id)
                <<" supportY="<<s.playerSupportWorldY<<'/'<<support.worldY<<" surface="
                <<static_cast<int>(s.playerSupportSurface)<<'/'<<static_cast<int>(support.surface)
                <<" heightDelta="<<s.playerHeightDelta<<'/'<<sim::PlayerHeightDelta(support.worldY)<<'\n';
            Check(cameraAndSupport,
                  "canonical route camera and player height retain the exact current native terrain support");
        }
    }
    constexpr std::array<std::string_view,13> families{{
        "Boulder01Rock", "MedievalWall02", "TombBoneWax", "TombEarthenware", "TombCharredWick",
        "ChapterTrailDampSand", "ChapterForestGround", "HordeVillageRoofTiles", "HordePrivyLinen", "ForestBark", "ForestPine", "ForestMoss", "ForestAlder"}};
    Check(owner.primitives.size() == families.size(),
          "current coalesced chapter retains thirteen primitive rows including linen awnings");
    if (owner.primitives.size() != families.size()) return;
    Check(owner.triangleRegions.size() == owner.indices.size()/3u,
          "native material consolidation must retain explicit per-triangle region provenance");
    const auto taggedTomb=std::count(owner.triangleRegions.begin(),owner.triangleRegions.end(),
        StaticTriangleRegion::TombDressing);
    const auto taggedExterior=std::count(owner.triangleRegions.begin(),owner.triangleRegions.end(),
        StaticTriangleRegion::ExteriorDressing);
    Check(taggedTomb>0 && taggedExterior>0,
          "mixed candle/urn material families must distinguish tomb and actual graveyard geometry");
    Check(taggedExterior==static_cast<std::ptrdiff_t>(graveyard.triangles + forest.addedTriangles +
              understory.triangles + rocks.triangles + deadwood.triangles + roadClue.triangles),
          "all graveyard, tree, understory, rock, deadwood and road triangles retain exterior ownership");
    for(const auto& primitive:owner.primitives)for(std::size_t n=0;n<primitive.indexCount;n+=3u) {
        if(owner.triangleRegions[(primitive.indexOffset+n)/3u]!=StaticTriangleRegion::ExteriorDressing)continue;
        const auto inside=[&](const auto& minimum,const auto& maximum) {
            for(unsigned corner=0;corner<3;++corner) {
                const auto& point=owner.vertices[primitive.vertexOffset+owner.indices[primitive.indexOffset+n+corner]].position;
                for(unsigned axis=0;axis<3;++axis)
                    if(point[axis]<minimum[axis]-.0001f || point[axis]>maximum[axis]+.0001f)return false;
            }
            return true;
        };
        const bool authored=std::any_of(graveyard.placements.begin(),graveyard.placements.end(),
                [&](const auto& p){return inside(p.minimum,p.maximum);}) ||
            std::any_of(forest.placements.begin(),forest.placements.end(),
                [&](const auto& p){return inside(p.worldBounds.minimum,p.worldBounds.maximum);}) ||
            std::any_of(understory.placements.begin(),understory.placements.end(),
                [&](const auto& p){return inside(p.minimum,p.maximum);}) ||
            std::any_of(rocks.placements.begin(),rocks.placements.end(),
                [&](const auto& p){return inside(p.minimum,p.maximum);}) ||
            std::any_of(deadwood.placements.begin(),deadwood.placements.end(),
                [&](const auto& p){return inside(p.minimum,p.maximum);}) ||
            inside(deadwood.trailRoot.minimum,deadwood.trailRoot.maximum) ||
            std::any_of(roadClue.placements.begin(),roadClue.placements.end(),
                [&](const auto& p){return inside(p.minimum,p.maximum);});
        Check(authored,"exterior provenance must still identify actual authored placements after reordering");
    }
    StaticMeshAsset selected, restored;
    const bool selectionReady=SelectStaticTriangleRegions(owner,2u,selected,diagnostic);
    Check(selectionReady,"triangle-region candidate must retain shared and exterior geometry");
    if(selectionReady) {
        Check(selected.indices.size()+3u*taggedTomb==owner.indices.size() &&
              selected.vertices.size()<owner.vertices.size() && selected.primitives.size()==owner.primitives.size(),
              "real tomb-only triangle omission shrinks buffers while keeping all twelve material families");
        Check(std::count(selected.triangleRegions.begin(),selected.triangleRegions.end(),StaticTriangleRegion::ExteriorDressing)==taggedExterior,
              "graveyard offering and candle triangles cannot disappear with indoor material peers");
        std::size_t target=0;
        for(std::size_t p=0;p<owner.primitives.size();++p) {
            const auto& a=owner.primitives[p];const auto& b=selected.primitives[p];
            Check(a.materialIndex==b.materialIndex,"retained material identity is exact");
            for(std::size_t n=0;n<a.indexCount;n+=3u) {
                const auto tri=(a.indexOffset+n)/3u;
                if(owner.triangleRegions[tri]==StaticTriangleRegion::TombDressing)continue;
                for(unsigned corner=0;corner<3;++corner) {
                    const auto& original=owner.vertices[a.vertexOffset+owner.indices[a.indexOffset+n+corner]];
                    const auto& kept=selected.vertices[b.vertexOffset+selected.indices[target++]];
                    Check(std::memcmp(&original,&kept,sizeof(original))==0,"retained triangle position, normal, UV and tangent bytes are exact");
                }
            }
        }
        Check(target==selected.indices.size(),"every retained native triangle participates exactly once");
        RtStaticMeshSlot selectedSlot;
        Check(selectedSlot.Initialize(std::array{StaticRtAssetRegistration{21,100,
            static_cast<std::uint32_t>(RtInstanceFlag::StaticPbr),0,&selected}},diagnostic),
            "triangle-selected native candidate packs within the unchanged one-owner ABI");
        std::cout<<"Triangle-region candidate: retainedExterior="<<taggedExterior<<" omittedTomb="<<taggedTomb
                 <<" vertexBytes="<<selectedSlot.Measurements().vertexBytes<<" indexBytes="<<selectedSlot.Measurements().indexBytes
                 <<"; CPU candidate only, spatial eviction permission not established\n";
    }
    Check(SelectStaticTriangleRegions(owner,kAllStaticTriangleRegions,restored,diagnostic) &&
          restored.indices==owner.indices && restored.vertices.size()==owner.vertices.size() &&
          std::memcmp(restored.vertices.data(),owner.vertices.data(),owner.vertices.size()*sizeof(StaticRtVertex))==0 &&
          restored.primitives.size()==owner.primitives.size() &&
          std::memcmp(restored.primitives.data(),owner.primitives.data(),owner.primitives.size()*sizeof(StaticPrimitiveRecord))==0 &&
          restored.bounds.minimum==owner.bounds.minimum && restored.bounds.maximum==owner.bounds.maximum &&
          restored.nodeTransforms.size()==owner.nodeTransforms.size() && restored.materials.size()==owner.materials.size() &&
          restored.sockets.size()==owner.sockets.size(),
          "complete reverse selection preserves full geometry byte-for-byte");
    for (std::size_t i = 0; i < families.size(); ++i)
        Check(owner.materials.at(owner.primitives[i].materialIndex).name == families[i],
              "actual material families identify preserved shared, tomb and forest boundaries");
    const auto pbr = static_cast<std::uint32_t>(RtInstanceFlag::StaticPbr);
    RtStaticMeshSlot complete, partitioned;
    const bool completeReady = complete.Initialize(
        std::array{StaticRtAssetRegistration{21,100,pbr,0,&owner}}, diagnostic);
    Check(completeReady,
          "real combined chapter static route initializes");
    if (!completeReady) return;
    {
        // Mirror normal admission's selection against the ACTUAL native packed
        // forest owner. No rounded report envelope or asset-name bounds certify
        // the omitted triangle list. This remains host geometry, not GPU proof.
        std::size_t omittedCount=0;bool exterior=true,bitExact=true;
        std::vector<std::uint32_t> exactOmissions;
        DetailBox omitted{{INFINITY,INFINITY,INFINITY},{-INFINITY,-INFINITY,-INFINITY}};
        const auto& registryOwner=complete.InstanceMetadata()[21];
        for(std::size_t p=0;p<registryOwner.primitiveCount;++p) {
            const auto& original=owner.primitives[p];
            const auto& name=owner.materials[original.materialIndex].name;
            if(name!="ForestBark" && name!="ForestPine" && name!="ForestMoss" && name!="ForestAlder")continue;
            const auto& primitive=complete.PrimitiveMetadata()[registryOwner.primitiveBase+p];
            for(std::size_t n=0;n<primitive.indexCount;n+=3) {
                bool selected=true;
                for(std::size_t k=0;k<3;++k)
                    selected=selected&&complete.Vertices()[primitive.vertexOffset+complete.Indices()[primitive.indexOffset+n+k]].position[2]>24.f;
                if(!selected)continue;
                ++omittedCount;exactOmissions.push_back(static_cast<std::uint32_t>((primitive.indexOffset+n)/3u));
                exterior=exterior&&complete.TriangleRegions()[(primitive.indexOffset+n)/3]==StaticTriangleRegion::ExteriorDressing;
                for(std::size_t k=0;k<3;++k) {
                    const auto& v=complete.Vertices()[primitive.vertexOffset+complete.Indices()[primitive.indexOffset+n+k]].position;
                    const auto& source=owner.vertices[original.vertexOffset+owner.indices[original.indexOffset+n+k]].position;
                    for(std::size_t axis=0;axis<3;++axis) {
                        bitExact=bitExact&&std::bit_cast<std::uint32_t>(v[axis])==std::bit_cast<std::uint32_t>(source[axis]);
                        omitted.min[axis]=std::min(omitted.min[axis],double(v[axis]));
                        omitted.max[axis]=std::max(omitted.max[axis],double(v[axis]));
                    }
                }
            }
        }
        Check(omittedCount==84219 && exterior && bitExact,
              "actual ordinary omission roster retains all 84219 exterior-only registry triangles and float-bit source identities");
        Check(DetailRegionalWaterQueriesSeparated(omitted,ChapterRegionalWaterTriangles()),
              "actual packed omission bounds preserve old opaque/source-prism proof plus regional water bounded-query closure");
        if(f01North) {
            // Fresh source/IDs are constructed from this candidate, never the
            // original64 or private crown certificate. GPU retirement stays OFF.
            auto source=std::make_shared<const RtStaticMeshSlot>(complete);
            auto proof=RtStaticTriangleOmissions::Create(source,21u,exactOmissions,diagnostic);
            Check(proof && proof->Triangles().size()==84219,"fresh68 omission IDs pass the actual immutable-owner validator");
            RtStaticMeshCopy retained;
            const bool began=proof && retained.Begin(source,diagnostic,21u,kAllStaticTriangleRegions,proof,true);
            Check(began,"fresh candidate selection owns its exact source and IDs");
            unsigned turns=0;
            while(began && !retained.Ready() && turns++<128)if(!retained.Advance(1024u*1024u,diagnostic))break;
            auto selected=retained.Take();
            Check(selected && selected->Indices().size()+exactOmissions.size()*3==complete.Indices().size() &&
                selected->Vertices().size()==complete.Vertices().size() &&
                std::memcmp(selected->Vertices().data(),complete.Vertices().data(),complete.Measurements().vertexBytes)==0,
                "fresh68 retained-source selection preserves complete vertex bytes and exact index count");
            if(selected)for(std::size_t p=0;p<complete.PrimitiveMetadata().size();++p) {
                const auto& a=complete.PrimitiveMetadata()[p];const auto& b=selected->PrimitiveMetadata()[p];
                std::size_t target=b.indexOffset;
                for(std::size_t n=a.indexOffset;n<a.indexOffset+a.indexCount;n+=3u) {
                    if(std::binary_search(exactOmissions.begin(),exactOmissions.end(),static_cast<std::uint32_t>(n/3u)))continue;
                    for(unsigned k=0;k<3;++k)Check(complete.Indices()[n+k]==selected->Indices()[target++],
                        "each retained68 contributor index is byte-exact and ordered");
                }
                Check(target==b.indexOffset+b.indexCount,"fresh proof accounts for every retained triangle once");
            }
            std::uint64_t digest=14695981039346656037ull;
            for(auto id:exactOmissions)for(unsigned shift=0;shift<32;shift+=8){digest^=(id>>shift)&255u;digest*=1099511628211ull;}
            std::cout<<"F01_FRESH_CPU_RETENTION ids="<<exactOmissions.size()<<" idsFnv1a64="<<digest<<" bounds="
                <<omitted.min[0]<<','<<omitted.min[1]<<','<<omitted.min[2]<<';'
                <<omitted.max[0]<<','<<omitted.max[1]<<','<<omitted.max[2]<<"; no GPU cutover admission\n";
        }
    }
    {
        auto unclassified = owner;
        unclassified.triangleRegions.clear();
        RtStaticMeshSlot baseline;
        const bool ready = baseline.Initialize(
            std::array{StaticRtAssetRegistration{21,100,pbr,0,&unclassified}}, diagnostic);
        const auto sameBytes=[](const auto& a,const auto& b) {
            return a.size()==b.size() && (a.empty() ||
                std::memcmp(a.data(),b.data(),a.size()*sizeof(a.front()))==0);
        };
        Check(ready && sameBytes(complete.Vertices(),baseline.Vertices()) &&
                  sameBytes(complete.Indices(),baseline.Indices()) &&
                  sameBytes(complete.Materials(),baseline.Materials()) &&
                  sameBytes(complete.PrimitiveMetadata(),baseline.PrimitiveMetadata()) &&
                  sameBytes(complete.PrimitiveVertexCounts(),baseline.PrimitiveVertexCounts()) &&
                  sameBytes(complete.GeometryTransforms(),baseline.GeometryTransforms()) &&
                  sameBytes(complete.InstanceMetadata(),baseline.InstanceMetadata()) &&
                  std::memcmp(&complete.TextureArrayCounts(),&baseline.TextureArrayCounts(),
                      sizeof(complete.TextureArrayCounts()))==0,
              "CPU region provenance must leave every native GPU payload and texture identity byte-identical");
    }
    {
        auto immutable=std::make_shared<const RtStaticMeshSlot>(complete);
        RtStaticMeshCopy copy;
        Check(copy.Begin(immutable,diagnostic,21u,2u),"actual chapter subset begins from the admitted immutable packed owner");
        unsigned turns=0;double maximumMs=0.;
        while(!copy.Ready() && turns++<1024u) {
            const auto start=std::chrono::steady_clock::now();
            if(!copy.Advance(256u*1024u,diagnostic)){Check(false,"actual chapter cached selection advances");break;}
            maximumMs=std::max(maximumMs,std::chrono::duration<double,std::milli>(
                std::chrono::steady_clock::now()-start).count());
            Check(copy.LastCopiedBytes()<=256u*1024u && copy.LastScannedBytes()<=256u*1024u,
                "real chapter copying and selection scans stay within each unchanged byte allowance");
        }
        auto candidate=copy.Take();
        Check(candidate && candidate->Indices().size()+3u*taggedTomb==complete.Indices().size() &&
            candidate->Vertices().size()==complete.Vertices().size() &&
            std::memcmp(candidate->Vertices().data(),complete.Vertices().data(),complete.Measurements().vertexBytes)==0 &&
            candidate->PrimitiveMetadata().size()==complete.PrimitiveMetadata().size() &&
            std::count(candidate->TriangleRegions().begin(),candidate->TriangleRegions().end(),
                StaticTriangleRegion::ExteriorDressing)==taggedExterior,
            "bounded native candidate preserves all vertex bytes, material rows and graveyard triangles");
        if(candidate)for(std::size_t p=0;p<complete.PrimitiveMetadata().size();++p) {
            const auto& a=complete.PrimitiveMetadata()[p];const auto& b=candidate->PrimitiveMetadata()[p];
            std::size_t target=b.indexOffset;
            for(std::size_t n=a.indexOffset;n<a.indexOffset+a.indexCount;n+=3u) {
                if(complete.TriangleRegions()[n/3u]==StaticTriangleRegion::TombDressing)continue;
                for(unsigned i=0;i<3u;++i)Check(complete.Indices()[n+i]==candidate->Indices()[target++],
                    "actual retained local indices and triangle order remain byte-exact");
            }
            Check(target==b.indexOffset+b.indexCount && a.vertexOffset==b.vertexOffset && a.materialIndex==b.materialIndex,
                "native cached selection only changes selected index spans, never material or vertex identity");
        }
        std::cout<<"Cached native selection: turns="<<turns<<" maximumCpuAdvanceMs="<<maximumMs
                 <<" scannedBytes="<<copy.ScannedBytes()<<"; CPU candidate only, normal eviction remains prohibited\n";
    }
    const std::array<StaticRtAssetRegistration,3> ranges{{
        {14,101,pbr,0,&owner,nullptr,RtGeometryRole::Static,0,2},
        {15,102,pbr,0,&owner,nullptr,RtGeometryRole::Static,2,3},
        {16,103,pbr,0,&owner,nullptr,RtGeometryRole::Static,5,static_cast<std::uint32_t>(families.size()-5)}}};
    const bool partitionReady = partitioned.Initialize(ranges, diagnostic);
    Check(partitionReady,
          "three actual chapter ranges share one packed native asset");
    if (!partitionReady) return;
    Check(complete.Indices() == partitioned.Indices() &&
          complete.Vertices().size() == partitioned.Vertices().size() &&
          std::memcmp(complete.Vertices().data(), partitioned.Vertices().data(),
                      complete.Measurements().vertexBytes) == 0 &&
          complete.Measurements().primitiveMetadataBytes == partitioned.Measurements().primitiveMetadataBytes &&
          complete.Measurements().materialBytes == partitioned.Measurements().materialBytes &&
          complete.TextureArrayCounts().baseColor == partitioned.TextureArrayCounts().baseColor,
          "native owner partition preserves every triangle, vertex byte, material row and atlas allocation");
    std::uint32_t visited = 0;
    for (const auto& range : ranges) {
        const auto& row = partitioned.InstanceMetadata()[range.instanceCustomIndex];
        Check(row.primitiveBase == range.primitiveOffset && row.primitiveCount == range.primitiveCount,
              "actual BLAS-local geometry indices resolve to the intended packed chapter range");
        for (std::uint32_t local = 0; local < row.primitiveCount; ++local) {
            const auto& metadata = partitioned.PrimitiveMetadata()[row.primitiveBase + local];
            const auto& source = owner.primitives[range.primitiveOffset + local];
            Check(metadata.vertexOffset == source.vertexOffset && metadata.indexOffset == source.indexOffset &&
                  metadata.indexCount == source.indexCount && metadata.materialIndex == source.materialIndex,
                  "native per-owner hit decode keeps source positions/indices and exact material identity");
            ++visited;
        }
    }
    Check(visited == owner.primitives.size(),
          "native ownership ranges cover all chapter primitives exactly once");
    const auto verifySelection = [&](std::span<const StaticRtAssetRegistration> selectedRanges,
                                     const char* label) {
        RtStaticMeshSlot candidate;
        const bool ready = candidate.InitializeSelectedGeometry(selectedRanges, diagnostic);
        Check(ready, std::string(label) + " selected native geometry initializes: " + diagnostic);
        if (!ready) return;
        std::uint64_t expectedVertices = 0, expectedIndices = 0;
        std::uint32_t expectedPrimitives = 0;
        for (const auto& range : selectedRanges) {
            const auto& metadata = candidate.InstanceMetadata()[range.instanceCustomIndex];
            const auto selectedCount = range.primitiveSelection.empty()
                ? range.primitiveCount : range.primitiveSelection.size();
            Check(metadata.primitiveCount == selectedCount &&
                  metadata.stableObjectId == range.stableObjectId && metadata.flags == range.flags,
                  "selected native owner retains its logical identity and full geometry count");
            for (std::uint32_t local = 0; local < selectedCount; ++local) {
                const auto sourceIndex = range.primitiveSelection.empty()
                    ? range.primitiveOffset + local : range.primitiveSelection[local];
                const auto& source = owner.primitives[sourceIndex];
                const auto& packed = candidate.PrimitiveMetadata()[metadata.primitiveBase + local];
                const std::size_t sourceEnd = sourceIndex + 1 < owner.primitives.size()
                    ? owner.primitives[sourceIndex + 1].vertexOffset : owner.vertices.size();
                const auto count = sourceEnd - source.vertexOffset;
                const bool inBounds = packed.vertexOffset <= candidate.Vertices().size() &&
                    count <= candidate.Vertices().size() - packed.vertexOffset &&
                    packed.indexOffset <= candidate.Indices().size() &&
                    source.indexCount <= candidate.Indices().size() - packed.indexOffset;
                Check(inBounds, "selected native hit decode stays inside its packed upload payload");
                if (!inBounds) continue;
                Check(packed.indexCount == source.indexCount &&
                      packed.materialIndex == source.materialIndex &&
                      candidate.GeometryTransforms()[metadata.primitiveBase + local] ==
                          complete.GeometryTransforms()[sourceIndex] &&
                      candidate.PrimitiveVertexCounts()[metadata.primitiveBase + local] == count &&
                      std::memcmp(candidate.Vertices().data() + packed.vertexOffset,
                          owner.vertices.data() + source.vertexOffset, count * sizeof(StaticRtVertex)) == 0 &&
                      std::equal(owner.indices.begin() + source.indexOffset,
                          owner.indices.begin() + source.indexOffset + source.indexCount,
                          candidate.Indices().begin() + packed.indexOffset),
                      "every retained native triangle/normal/tangent/UV/local index/material is exact");
                expectedVertices += count; expectedIndices += source.indexCount; ++expectedPrimitives;
            }
        }
        Check(candidate.Vertices().size() == expectedVertices &&
              candidate.Indices().size() == expectedIndices &&
              candidate.PrimitiveMetadata().size() == expectedPrimitives &&
              candidate.Measurements().vertexBytes == expectedVertices * sizeof(StaticRtVertex) &&
              candidate.Measurements().indexBytes == expectedIndices * sizeof(std::uint32_t) &&
              candidate.Measurements().vertexBytes < complete.Measurements().vertexBytes &&
              candidate.Measurements().indexBytes < complete.Measurements().indexBytes,
              "absent native zone geometry costs no candidate vertex/index bytes or hidden padding");
        Check(candidate.Materials().size() == complete.Materials().size() &&
              std::memcmp(candidate.Materials().data(), complete.Materials().data(),
                  complete.Measurements().materialBytes) == 0 &&
              candidate.TextureArrayCounts().baseColor == complete.TextureArrayCounts().baseColor &&
              candidate.TextureArrayCounts().normal == complete.TextureArrayCounts().normal &&
              candidate.TextureArrayCounts().orm == complete.TextureArrayCounts().orm,
              "native candidate keeps shared texture layers/material identities unchanged");
        std::cout << "Native selected geometry " << label << ": primitives=" << expectedPrimitives
                  << " vertexBytes=" << candidate.Measurements().vertexBytes
                  << " indexBytes=" << candidate.Measurements().indexBytes
                  << " removedVertexBytes=" << complete.Measurements().vertexBytes - candidate.Measurements().vertexBytes
                  << " removedIndexBytes=" << complete.Measurements().indexBytes - candidate.Measurements().indexBytes
                  << "; CPU preparation only; common masonry still includes tomb surfaces\n";
    };
    const std::array tombRanges{ranges[0], ranges[1]};
    const std::array forestRanges{ranges[0], ranges[2]};
    verifySelection(tombRanges, "common+tomb");
    verifySelection(forestRanges, "common+forest");
    // Production has no spare primitive or instance row. Disconnected source
    // families must therefore pack into the existing collapse owner, preserving
    // the same BLAS-local decode rather than inventing extra world instances.
    const std::array<std::uint32_t,10> forestFamilies{{0,1,5,6,7,8,9,10,11,12}};
    auto forestOwner = StaticRtAssetRegistration{21,100,pbr,0,&owner};
    forestOwner.primitiveSelection = forestFamilies;
    verifySelection(std::array{forestOwner}, "one-owner common+forest");
    auto tombOwner = StaticRtAssetRegistration{21,100,pbr,0,&owner};
    tombOwner.primitiveCount = 5;
    verifySelection(std::array{tombOwner}, "one-owner common+tomb");
    std::cout << "Native chapter ownership: common 2 (includes mixed tomb masonry), tomb 3, exterior 8; "
              << "primitiveRows=" << visited << " vertexBytes=" << complete.Measurements().vertexBytes
              << " indexBytes=" << complete.Measurements().indexBytes << "; CPU admission only\n";
}

void TestTriangleRegionFailures()
{
    StaticMeshAsset original;
    original.vertices.resize(9);original.indices={0,1,2,0,1,2,0,1,2};
    original.materials.resize(2);original.materials[0].name="shared-family";original.materials[1].name="indoor-family";
    original.nodeTransforms.resize(1);
    for(unsigned i=0;i<9;++i){original.vertices[i].position[0]=static_cast<float>(i);original.vertices[i].normal[1]=1;original.vertices[i].tangent[0]=1;}
    original.primitives={{0,0,3,0,0},{3,3,3,1,0},{6,6,3,0,0}};
    original.triangleRegions={StaticTriangleRegion::Shared,StaticTriangleRegion::TombDressing,StaticTriangleRegion::ExteriorDressing};
    std::string diagnostic;
    auto reordered=original;
    auto adjacent=original;adjacent.primitives[1].materialIndex=0;
    Check(CoalesceAdjacentWorldBakedPrimitives(adjacent,diagnostic) && adjacent.triangleRegions==original.triangleRegions,
          "adjacent-row coalescing preserves triangle-order provenance");
    Check(ConsolidateWorldBakedMaterialFamilies(reordered,diagnostic) &&
          reordered.triangleRegions==std::vector{StaticTriangleRegion::Shared,StaticTriangleRegion::ExteriorDressing,StaticTriangleRegion::TombDressing},
          "disconnected family consolidation reorders region provenance with its actual triangles");
    StaticMeshAsset selected;
    Check(SelectStaticTriangleRegions(reordered,2,selected,diagnostic) && selected.indices.size()==6 &&
          selected.vertices[3].position[0]==6 && selected.materials.size()==2,
          "disconnected exterior triangles survive exact rebasing beside shared geometry");
    auto unclassified=original;unclassified.triangleRegions.clear();
    Check(SelectStaticTriangleRegions(unclassified,0,selected,diagnostic) && selected.indices==original.indices,
          "missing provenance conservatively retains all unclassified geometry");
    const auto rejects=[&](StaticMeshAsset source,std::uint8_t mask,const char* label) {
        StaticMeshAsset sentinel;sentinel.indices={17};sentinel.vertices.resize(1);sentinel.vertices[0].position[0]=123;
        Check(!SelectStaticTriangleRegions(source,mask,sentinel,diagnostic) && sentinel.indices==std::vector<std::uint32_t>{17} &&
              sentinel.vertices.size()==1 && sentinel.vertices[0].position[0]==123,label);
    };
    rejects(original,4,"unknown retained-region bit fails without overwriting the previous candidate");
    auto allIndoor=original;allIndoor.triangleRegions.assign(3,StaticTriangleRegion::TombDressing);
    rejects(allIndoor,2,"empty retained candidate fails without destroying prior output");
    auto invalid=original;invalid.triangleRegions.push_back(StaticTriangleRegion::Shared);
    rejects(invalid,2,"excess region entries fail atomically");
    invalid=original;invalid.triangleRegions[1]=static_cast<StaticTriangleRegion>(5);
    rejects(invalid,2,"unknown source region fails atomically");
    invalid=original;invalid.indices[3]=UINT32_MAX;
    rejects(invalid,2,"invalid index in even an omitted triangle fails atomically");
    invalid=original;invalid.primitives[1].indexOffset=1;
    rejects(invalid,2,"unaligned overlapping triangle spans fail atomically");
    invalid=original;invalid.primitives[1].vertexOffset=UINT32_MAX;
    rejects(invalid,2,"unaddressable vertex span fails atomically");
    invalid=original;invalid.indices.push_back(0);
    rejects(invalid,2,"unowned trailing index fails atomically");
    Check(!SelectStaticTriangleRegions(original,2,original,diagnostic) && original.indices.size()==9,
          "selection never overwrites its source master");
}

} // namespace

int main(int argc,char** argv)
{
    if(argc==2 && std::string_view(argv[1])=="--bellwether-hearth-rest") {TestBellwetherHearthRest();return failures?1:0;}
    if(argc==2 && std::string_view(argv[1])=="--flask-basins") {auditRestBasins=true;TestNativeChapterPrimitiveOwnership();return failures?1:0;}
    if(argc==2 && std::string_view(argv[1])=="--containment") {auditContainment=true;TestFullSurroundings();return failures?1:0;}
    if(argc==2 && std::string_view(argv[1])=="--surroundings480") { TestFullSurroundings();return failures?1:0; }
    if(argc==2 && std::string_view(argv[1])=="--bellwether-benchmark-track") { TestFullSurroundings(true);return failures?1:0; }
    if(argc==2 && std::string_view(argv[1])=="--f01-north68") {
        TestF01NorthPrototype();TestNativeChapterPrimitiveOwnership(true);
        std::cout<<"F01 prototype failures="<<failures<<'\n';return failures?1:0;
    }
    if(argc!=1)return 2;
    TestNativeTreePairAndAppend();
    TestCleanFailures();
    TestPreparedMasterOwnership();
    TestSharedMasterPacking();
    TestNativeTerrainAndTrailClearance();
    TestUnsafeRootFootprintsFailAtomically();
    TestNativeChapterPrimitiveOwnership();
    TestTriangleRegionFailures();
    if (failures == 0)
    {
        std::cout << "Native forest tree-pair import, grounding, grouping, and clean-failure checks passed.\n";
        return 0;
    }
    std::cerr << failures << " forest dressing check(s) failed.\n";
    return 1;
}

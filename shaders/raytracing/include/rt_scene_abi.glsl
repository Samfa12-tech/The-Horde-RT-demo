layout(set = 0, binding = 0) uniform accelerationStructureEXT topLevelAS;
layout(set = 0, binding = 1, rgba8) uniform writeonly image2D outputImage;
#ifdef HORDE_RT_RECON_GUIDES
layout(set = 0, binding = 28, rgba16f) uniform writeonly image2D reconstructionHdrImage;
layout(set = 0, binding = 29, r32f) uniform writeonly image2D reconstructionDepthImage;
layout(set = 0, binding = 30, rgba16f) uniform writeonly image2D reconstructionTemporalMotionImage;
#ifdef HORDE_RT_DLSS_GUIDES
layout(set = 0, binding = 31, rgba16f) uniform writeonly image2D reconstructionNormalImage;
layout(set = 0, binding = 32, rgba16f) uniform writeonly image2D reconstructionAlbedoImage;
layout(set = 0, binding = 33, rgba16f) uniform writeonly image2D reconstructionSpecularImage;
layout(set = 0, binding = 34, r32f) uniform writeonly image2D reconstructionProjectedDepthImage;
layout(set = 0, binding = 35, rg16f) uniform writeonly image2D reconstructionDlssMotionImage;
layout(set = 0, binding = 36, r32f) uniform writeonly image2D reconstructionSpecularHitDistanceImage;
#endif
#endif

struct SkeletonVertex
{
    vec4 position;
    vec4 normal;
};
layout(std430, set = 0, binding = 2) readonly buffer SkeletonVertices
{
    SkeletonVertex vertices[];
} skeleton;
layout(set = 0, binding = 3) uniform sampler2DArray materialDiffuse;
layout(set = 0, binding = 4) uniform sampler2DArray materialNormal;
layout(set = 0, binding = 5) uniform sampler2DArray materialArm;
layout(std430, set = 0, binding = 6) readonly buffer WorldSurfaceCodes
{
    uint codes[];
} worldSurfaces;

struct LichVertex
{
    vec4 position;
    vec4 normal;
    vec4 texcoord;
};
layout(std430, set = 0, binding = 7) readonly buffer LichVertices
{
    LichVertex vertices[];
} lich;
layout(set = 0, binding = 8) uniform sampler2DArray lichBaseColor;
layout(set = 0, binding = 9) uniform sampler2DArray lichEmissive;
layout(std430, set = 0, binding = 10) readonly buffer SecondSkeletonVertices
{
    SkeletonVertex vertices[];
} secondSkeleton;

#include "rt_scene_abi.generated.glsl"

#ifdef HORDE_RT_RECON_GUIDES
struct ReconstructionInstance
{
    vec4 rowX;
    vec4 rowY;
    vec4 rowZ;
    uvec4 validity;
};
// Three scalar members keep a 12-byte std430 stride without scalar block layout.
struct ReconstructionPosition { float x; float y; float z; };
layout(std430, set = 0, binding = 37) readonly buffer ReconstructionFrame
{
    vec4 previousOrigin;
    vec4 previousForward;
    vec4 previousRight;
    vec4 previousUp;
    vec4 jitterAndHistory;
    ReconstructionInstance instances[kRtTlasInstanceCapacity];
    ReconstructionPosition positions[];
} reconstructionFrame;

vec3 reconstructionPreviousWorld(ReconstructionInstance previous, vec3 local)
{
    vec4 point = vec4(local, 1.0);
    return vec3(dot(previous.rowX, point), dot(previous.rowY, point), dot(previous.rowZ, point));
}

vec3 reconstructionPreviousVertex(uint index)
{
    ReconstructionPosition position = reconstructionFrame.positions[index];
    return vec3(position.x, position.y, position.z);
}
#endif

layout(push_constant) uniform SceneControls
{
    float yaw;
    float pitch;
    float torchLight;
    float time;
    float cameraX;
    float cameraZ;
    float walkAmount;
    // Packed integer mode: bit 0 swaps R/B; bits 1-3 select pre-rotation.
    // Identity retains released values 0/1 and the 32-float push ABI.
    float outputRedBlueSwap;
    float outputExposure;
    float damageFlash;
    float enemyKind;
    float staffLightStrength;
    float staffX;
    float staffY;
    float staffZ;
    float finaleSkylightOpen;
    float finaleDawnReveal;
    float heldPropDepth;
    float waterQuality;
    float waterfallWidthScale;
    float fogDensityScale;
    float torchHueDegrees;
    float torchIntensityScale;
    float skylightHueDegrees;
    float skylightIntensityScale;
    float passageHueDegrees;
    float passageIntensityScale;
    float staffHueDegrees;
    float staffIntensityScale;
    float workloadPreset;
    float genericTransmissionActive;
    float guidanceLightStrength;
} controls;

// The CPU binds this shader variant only when a visible TLAS instance owns a
// transmitting material. Keeping the choice compile-time lets phone drivers
// discard the bounded dielectric traversal from ordinary corridor frames.
#ifndef HORDE_GENERIC_TRANSMISSION_VARIANT
#define HORDE_GENERIC_TRANSMISSION_VARIANT 1
#endif

bool genericTransmissionEnabled()
{
    return HORDE_GENERIC_TRANSMISSION_VARIANT != 0;
}

struct HitInfo
{
    bool hit;
    float t;
    int primitive;
    int instance;
    int material;
    vec3 position;
    vec3 normal;
    vec3 geometricNormal;
    vec3 base;
    float occlusion;
    float metallic;
    float reflectivity;
    float roughness;
    float emissive;
    float transmission;
    float ior;
    float thickness;
    float attenuationDistance;
    vec3 attenuationColor;
    uint materialFlags;
#ifdef HORDE_RT_RECON_GUIDES
    vec3 reconstructionPreviousPosition;
    bool reconstructionPositionValid;
#endif
#ifdef HORDE_RT_PATH_TRACE
    vec3 pathEmission;
    bool pathFrontFace;
#endif
#if HORDE_GENERIC_TRANSMISSION_VARIANT
    vec3 dielectricSpawnPosition;
    bool dielectricSpawnGuarded;
    float dielectricSpawnMinimumNormalBias;
#endif
};

#ifdef HORDE_RT_DLSS_GUIDES
float reconstructionSpecularHitDistance = 0.0;

void recordReconstructionReflection(HitInfo primary, HitInfo reflected)
{
    if (reflected.hit && reconstructionSpecularHitDistance == 0.0)
        reconstructionSpecularHitDistance = length(reflected.position - primary.position);
}
#endif

const vec3 kMoonDirection = vec3(-0.180027, 0.930140, -0.320048);
const int kMaterialDryStone = 0;
const int kMaterialWetCobble = 1;
const int kMaterialMossyStone = 2;
const int kMaterialDampGround = 3;
const int kMaterialAgedMetal = 4;
const int kMaterialFlame = 5;
const int kMaterialDarkFigure = 6;
const int kMaterialHiddenShell = 7;
const int kMaterialMirror = 8;
const int kMaterialClearGlass = 9;
const int kMaterialWater = 10;
const int kWaterfallInstance = 19;
const int kLightTorch = 0;
const int kLightSkylight = 1;
const int kLightPassage = 2;
const int kLightStaff = 3;

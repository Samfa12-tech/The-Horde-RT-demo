#include "rt_dielectric_spawn.glsl"

const int kKeeperInstanceMetadataIndex = 25;

#include "rt_regional_water.glsl"

vec3 normalForSurfaceCode(uint code)
{
    uint normalCode = (code >> 8u) & 0xffu;
    if (normalCode < 6u)
    {
        uint axis = normalCode / 2u;
        vec3 unitAxis = vec3(axis == 1u, axis == 0u, axis == 2u);
        return unitAxis * (1.0 - 2.0 * float(normalCode & 1u));
    }
    return normalize(vec3(0.46, 0.42, 0.0));
}

const float kWaterStreamBottomY = -0.91;
const float kWaterStreamTopY = 2.16;
const float kWaterStreamBottomScale = 0.70;
const float kWaterStreamTaperSlope = 0.30 / (kWaterStreamTopY - kWaterStreamBottomY);

void waterStreamProfile(vec3 p, out float centreZ, out float radiusX,
                        out float radiusZ, out float scale)
{
    scale = kWaterStreamBottomScale + clamp(p.y - kWaterStreamBottomY,
        0.0, kWaterStreamTopY - kWaterStreamBottomY) * kWaterStreamTaperSlope;
    float widthScale = controls.waterfallWidthScale;
    centreZ = -15.26;
    radiusX = 0.006;
    radiusZ = 0.065 * widthScale;
    float nearest = abs(p.z - centreZ) / (radiusZ * scale);
    float sideCentreZ = -15.26 + (-15.44 + 15.26) * widthScale;
    float candidate = abs(p.z - sideCentreZ) / (0.014 * widthScale * scale);
    if (candidate < nearest)
    {
        centreZ = sideCentreZ;
        radiusX = 0.003;
        radiusZ = 0.014 * widthScale;
        nearest = candidate;
    }
    sideCentreZ = -15.26 + (-15.06 + 15.26) * widthScale;
    candidate = abs(p.z - sideCentreZ) / (0.012 * widthScale * scale);
    if (candidate < nearest)
    {
        centreZ = sideCentreZ;
        radiusX = 0.003;
        radiusZ = 0.012 * widthScale;
    }
}

vec3 waterBaseNormal(vec3 p, vec3 geometricNormal)
{
    vec3 authoredNormal = normalize(geometricNormal);
    if (abs(authoredNormal.y) > 0.65)
    {
        return authoredNormal;
    }

    // Geometry and shading share a fixed centreline and common linear taper.
    // This implicit-gradient normal makes the eight-sided phone-safe mesh read
    // as a smooth falling sheet, including its slight acceleration taper.
    float centreZ = 0.0;
    float radiusX = 0.0;
    float radiusZ = 0.0;
    float scale;
    waterStreamProfile(p, centreZ, radiusX, radiusZ, scale);
    vec3 radialGradient = vec3((p.x + 2.32) / (radiusX * radiusX),
                               -scale * kWaterStreamTaperSlope,
                               (p.z - centreZ) / (radiusZ * radiusZ));
    return normalize(radialGradient);
}

vec3 waterSurfaceNormal(vec3 p, vec3 geometricNormal, int profileIndex)
{
    vec3 n = waterBaseNormal(p, geometricNormal);
    if (profileIndex >= 0)
    {
        vec4 coordinate;
        vec3 alongGradient, bankGradient;
        waterProfileCoordinates(profileIndex, p, coordinate, alongGradient, bankGradient);
        vec3 gradient;
        if (coordinate.w > 0.5)
        {
            float phase = coordinate.x - coordinate.z * controls.time;
            // Two small advected height bands with continuous phase warping.
            // Analytic chain-rule derivatives avoid rigid cross-channel stripes.
            float warpA = phase * 0.41 + coordinate.y * 0.77;
            float warpB = phase * 0.73 - coordinate.y * 1.17;
            float a = phase * 5.1 + coordinate.y * 0.35 + 0.9 * sin(warpA);
            float b = phase * 12.7 + coordinate.y * 2.9 + 0.65 * sin(warpB);
            gradient = alongGradient * (0.004 * (5.1 + 0.369 * cos(warpA)) * cos(a)
                + 0.0015 * (12.7 + 0.4745 * cos(warpB)) * cos(b)) +
                bankGradient * (0.004 * (0.35 + 0.693 * cos(warpA)) * cos(a)
                + 0.0015 * (2.9 - 0.7605 * cos(warpB)) * cos(b));
        }
        else
        {
            float a = dot(p.xz, vec2(2.2, 1.8)) - controls.time * 0.9;
            float b = dot(p.xz, vec2(-4.1, 3.2)) - controls.time * 0.7;
            vec2 slope = vec2(2.2, 1.8) * (0.008 * cos(a)) + vec2(-4.1, 3.2) * (0.003 * cos(b));
            gradient = vec3(slope.x, 0.0, slope.y);
        }
        return normalize(n - gradient);
    }
    bool runoff = abs(n.y) > 0.65;
    vec3 flow = runoff ? vec3(-1.0, 0.0, 0.0) : vec3(0.0, -1.0, 0.0);
    vec3 across = normalize(cross(flow, n));
    float alongPosition = dot(p, flow);
    float acrossPosition = dot(p, across);
    float slopeA = sin(alongPosition * 3.6 - controls.time * 4.0
                     + sin(acrossPosition * 1.7) * 0.24);
    float slopeB = sin(alongPosition * 7.1 - controls.time * 6.8
                     + acrossPosition * 2.9);
    float amplitude = runoff ? 0.008 : 0.018;
    vec3 perturbed = n + flow * slopeA * amplitude
                       + across * slopeB * amplitude * 0.65;
    // Water material hits on the horizontal catchment and runoff share this
    // bounded normal-only contact wave. The underlying admitted surfaces keep
    // their positions and remain the membership test; no displaced sheet or
    // coordinate-only overlay is introduced.
    vec2 offset = p.xz - rtWaterContactRipple.value.xy;
    float distanceToImpact = length(offset);
    float age = max(rtWaterContactRipple.value.z, 0.0);
    float envelope = clamp(rtWaterContactRipple.value.w, 0.0, 1.0)
                   * (runoff ? 1.0 : 0.0)
                   * step(0.0005, distanceToImpact)
                   * (1.0 - smoothstep(0.62, 1.0, distanceToImpact))
                   * (1.0 - smoothstep(0.35, 0.90, age));
    float radialSlope = cos(distanceToImpact * 39.0 - age * 7.5)
                      * envelope * 0.022;
    perturbed += vec3(offset.x, 0.0, offset.y)
               * (radialSlope / max(distanceToImpact, 0.0005));
    return normalize(perturbed);
}

bool waterStreamExit(vec3 entryPoint, vec3 insideDirection,
                     out vec3 exitPoint, out vec3 exitOutwardNormal,
                     out float waterDistance)
{
    float centreZ = 0.0;
    float radiusX = 0.0;
    float radiusZ = 0.0;
    float entryScale;
    waterStreamProfile(entryPoint, centreZ, radiusX, radiusZ, entryScale);

    // The stream is the exact implicit surface
    //   dx^2/rx^2 + dz^2/rz^2 - scale(y)^2 = 0.
    // Since scale(y) is linear, substituting the ray produces a quadratic even
    // when the camera ray has a vertical component. The farther positive root
    // is the real back interface of the closed stream.
    vec3 insideStart = entryPoint + insideDirection * 0.0004;
    float localX = insideStart.x + 2.32;
    float localZ = insideStart.z - centreZ;
    float inverseRadiusXSquared = 1.0 / (radiusX * radiusX);
    float inverseRadiusZSquared = 1.0 / (radiusZ * radiusZ);
    float scale = kWaterStreamBottomScale + clamp(insideStart.y - kWaterStreamBottomY,
        0.0, kWaterStreamTopY - kWaterStreamBottomY) * kWaterStreamTaperSlope;
    float scaleRate = kWaterStreamTaperSlope * insideDirection.y;
    float a = insideDirection.x * insideDirection.x * inverseRadiusXSquared
            + insideDirection.z * insideDirection.z * inverseRadiusZSquared
            - scaleRate * scaleRate;
    float b = 2.0 * (localX * insideDirection.x * inverseRadiusXSquared
                   + localZ * insideDirection.z * inverseRadiusZSquared
                   - scale * scaleRate);
    float c = localX * localX * inverseRadiusXSquared
            + localZ * localZ * inverseRadiusZSquared - scale * scale;
    float discriminant = b * b - 4.0 * a * c;
    if (a <= 0.000001 || discriminant < 0.0)
    {
        exitPoint = entryPoint;
        exitOutwardNormal = waterBaseNormal(entryPoint, vec3(1.0, 0.0, 0.0));
        waterDistance = 0.0;
        return false;
    }

    float root = sqrt(discriminant);
    float firstDistance = (-b - root) / (2.0 * a);
    float secondDistance = (-b + root) / (2.0 * a);
    float exitDistance = max(firstDistance, secondDistance);
    if (exitDistance <= 0.0002 || exitDistance > 0.20)
    {
        exitPoint = entryPoint;
        exitOutwardNormal = waterBaseNormal(entryPoint, vec3(1.0, 0.0, 0.0));
        waterDistance = 0.0;
        return false;
    }

    exitPoint = insideStart + insideDirection * exitDistance;
    float exitScale = kWaterStreamBottomScale + clamp(exitPoint.y - kWaterStreamBottomY,
        0.0, kWaterStreamTopY - kWaterStreamBottomY) * kWaterStreamTaperSlope;
    exitOutwardNormal = normalize(vec3(
        (exitPoint.x + 2.32) * inverseRadiusXSquared,
        -exitScale * kWaterStreamTaperSlope,
        (exitPoint.z - centreZ) * inverseRadiusZSquared));
    waterDistance = exitDistance + 0.0004;
    return true;
}

vec3 scaledTangentNormal(vec3 sampledNormal, float strength)
{
    // Equivalent direction to XY multiplication, with no overflow for finite
    // signed glTF strengths. Preserve default sample length for dungeon blending.
    float divisor = max(1.0, abs(strength));
    vec3 scaled = vec3(sampledNormal.xy * (strength / divisor),
                       sampledNormal.z / divisor);
    return dot(scaled, scaled) > 1e-20 ? scaled : vec3(0.0, 0.0, 1.0);
}

void materialForPrimitive(int primitive,
                          int instance,
                          vec3 p,
                          out int material,
                          out vec3 normal,
                          out vec3 geometricNormal,
                          out vec3 base,
                          out float metallic,
                          out float reflectivity,
                          out float occlusion,
                          out float emissive)
{
    occlusion = 1.0;
    material = -1;
    if (instance == kWaterfallInstance)
    {
        material = kMaterialWater;
        geometricNormal = waterBaseNormal(p, vec3(1.0, 0.0, 0.0));
        // Secondary water hits terminate at the geometric interface. Animated
        // normals belong to the primary water shader, not every hit decode.
        normal = geometricNormal;
        base = vec3(1.0);
        metallic = 0.0;
        reflectivity = 0.0204;
        emissive = 0.0;
        return;
    }
    if (instance >= 4 && instance <= 16)
    {
        normal = normalize(vec3(controls.cameraX, 0.75 + rtHeldLight.value.playerTransform.x, controls.cameraZ) - p);
        geometricNormal = normal;
        if (instance == 4)
        {
            bool brass = primitive >= 60 && primitive < 72;
            bool leather = (primitive >= 48 && primitive < 60) ||
                           (primitive >= 72 && primitive < 96) || primitive >= 120;
            base = brass ? vec3(0.52, 0.29, 0.065) :
                   (leather ? vec3(0.24, 0.090, 0.030) : vec3(0.18, 0.028, 0.034));
            metallic = brass ? 0.82 : (leather ? 0.08 : 0.0);
            reflectivity = brass ? 0.72 : (leather ? 0.20 : 0.08);
        }
        else
        {
            bool boots = instance == 14 || instance == 15;
            bool leather = instance == 6 || instance == 8 || instance == 9 ||
                           instance == 11 || instance == 13;
            bool head = instance == 16;
            base = boots ? vec3(0.028, 0.014, 0.011) :
                   (head ? vec3(0.16, 0.085, 0.055) :
                   (leather ? vec3(0.19, 0.064, 0.023) : vec3(0.14, 0.024, 0.030)));
            metallic = boots ? 0.02 : (leather ? 0.05 : 0.0);
            reflectivity = boots ? 0.13 : (leather ? 0.18 : 0.08);
        }
        emissive = 0.0;
        return;
    }

    if (instance == 2 || instance == 18 || instance == kKeeperInstanceMetadataIndex)
    {
        normal = vec3(0.0, 1.0, 0.0);
        geometricNormal = normal;
        // Keep the untextured proof readable under a moving torch. The previous
        // floor/hash lookup changed colour in hard 10 cm cells and looked like
        // checkerboard lighting across the animated mesh.
        float age = 0.5 + 0.5 * sin(p.y * 3.1 + p.x * 1.7 + p.z * 2.3);
        bool lichInstance = instance == kKeeperInstanceMetadataIndex;
        base = lichInstance ? vec3(0.16, 0.13, 0.19)
                            : mix(vec3(0.34, 0.29, 0.21), vec3(0.48, 0.42, 0.30), age * 0.42);
        metallic = lichInstance ? 0.08 : 0.04;
        reflectivity = lichInstance ? 0.18 : 0.24;
        emissive = 0.0;
        return;
    }

    // Non-StaticPbr owners share the procedural surface-code transport. Their
    // BLAS-local primitive ID is relative to this instance's explicit range.
    uint code = worldSurfaces.codes[uint(primitive) + rtInstances.values[instance].primitiveBase];
    uint normalCode = (code >> 8u) & 0xffu;
    material = int(code & 0xffu);
    normal = normalForSurfaceCode(code);
    geometricNormal = normal;
    base = vec3(0.16, 0.15, 0.135);
    metallic = 0.0;
    reflectivity = 0.07;
    emissive = 0.0;

    if (material >= kMaterialDryStone && material <= kMaterialAgedMetal)
    {
        // Upper surface-code bits carry material-record index+1. Zero retains
        // the accepted authored defaults while a scene without records migrates.
        vec4 normalUvBlend = vec4(1.0, 0.42, 0.42, 0.34);
        vec3 materialBaseColor = vec3(1.0);
        uint materialRecord = code >> 16u;
        if (materialRecord > 0u && materialRecord <= kRtMaterialCapacity &&
            materialRecord <= uint(rtMaterials.values.length()))
        {
            normalUvBlend = rtMaterials.values[materialRecord - 1u].normalScaleUvScaleBlend;
            materialBaseColor = rtMaterials.values[materialRecord - 1u].baseColorFactor.rgb;
        }
        float layer = float(material);
        float puddle = material == kMaterialWetCobble && normalCode == 0u ? puddleMask(p) : 0.0;
        vec2 uv;
        vec3 galleryBitangent = vec3(0.0);
        if (normalCode == 6u)
        {
            galleryBitangent = normalize(cross(geometricNormal, vec3(0.0, 0.0, 1.0)));
            uv = vec2(p.z, dot(p, galleryBitangent)) * normalUvBlend.yz;
        }
        else
        {
            uv = (abs(normal.y) > 0.5 ? p.xz : (abs(normal.x) > 0.5 ? p.zy : p.xy)) * normalUvBlend.yz;
        }
        vec4 albedo = texture(materialDiffuse, vec3(uv, layer));
        vec3 arm = texture(materialArm, vec3(uv, layer)).rgb;
        if (puddle > 0.18)
        {
            albedo = mix(albedo, texture(materialDiffuse, vec3(uv * 0.72, float(kMaterialDampGround))), puddle * 0.65);
            arm.g = mix(arm.g, 0.08, puddle);
        }
        base = albedo.rgb * materialBaseColor;
        occlusion = mix(0.62, 1.0, arm.r);
        metallic = arm.b;
        reflectivity = clamp(1.0 - arm.g, 0.05, 0.96);
        vec3 tangentNormal = scaledTangentNormal(
            texture(materialNormal, vec3(uv, layer)).xyz * 2.0 - 1.0,
            normalUvBlend.x);
        vec3 mapped;
        if (normalCode == 6u)
        {
            mapped = normalize(vec3(0.0, 0.0, 1.0) * tangentNormal.x
                + galleryBitangent * tangentNormal.y + geometricNormal * tangentNormal.z);
        }
        else
        {
            mapped = abs(normal.y) > 0.5 ? vec3(tangentNormal.x, tangentNormal.z * sign(normal.y), tangentNormal.y)
                : (abs(normal.x) > 0.5 ? vec3(tangentNormal.z * sign(normal.x), tangentNormal.y, tangentNormal.x)
                                           : vec3(tangentNormal.x, tangentNormal.y, tangentNormal.z * sign(normal.z)));
        }
        normal = normalize(mix(normal, mapped, normalUvBlend.w));
    }
    else if (material == kMaterialFlame)
    {
        vec3 authoredFlame = p.x < -23.5 ? vec3(0.19, 0.95, 0.26) :
                              (p.x < -18.5 ? vec3(1.0, 0.055, 0.018) :
                              (p.x < -13.5 ? vec3(0.055, 0.24, 1.0) : vec3(1.0, 0.44, 0.055)));
        base = tunedLightColor(authoredFlame, kLightPassage);
        emissive = 2.2 + 0.45 * sin((p.y + p.x) * 35.0 + controls.time * 18.0);
    }
    else if (material == kMaterialMirror)
    {
        base = vec3(0.045, 0.032, 0.022);
        metallic = 0.95;
        reflectivity = 0.95;
    }
    else if (material == kMaterialDarkFigure)
    {
        base = vec3(0.012, 0.016, 0.014);
        reflectivity = 0.12;
        float eyeBand = 1.0 - smoothstep(0.0, 0.055, abs(p.y + 0.13));
        float eyePair = 1.0 - smoothstep(0.0, 0.11, abs(abs(fract(p.x * 3.7) - 0.5) - 0.19));
        base += vec3(0.08, 0.82, 0.21) * eyeBand * eyePair;
    }
    else if (material == kMaterialHiddenShell)
    {
        base = vec3(0.15, 0.14, 0.125);
        reflectivity = 0.06;
    }
    else if (material == kMaterialClearGlass)
    {
        base = vec3(0.32, 0.48, 0.52);
        reflectivity = 0.22;
    }
    else if (material == kMaterialWater)
    {
        base = vec3(1.0);
        int waterProfile = waterProfileIndex(code);
        geometricNormal = waterProfile >= 0
            ? rtWaterContactRipple.surfaces[waterProfile].normalKind.xyz
            : waterBaseNormal(p, geometricNormal);
        normal = geometricNormal;
        metallic = 0.0;
        reflectivity = 0.0204;
    }
}

void loadPbrTriangle(RtInstanceMetadata instance, uint i0, uint i1, uint i2,
                     out StaticRtVertex v0, out StaticRtVertex v1, out StaticRtVertex v2)
{
    if (instance.geometryRole == kRtGeometryRolePlayerWorldBody)
    {
        v0 = rtWorldPlayerVertices.values[i0];
        v1 = rtWorldPlayerVertices.values[i1];
        v2 = rtWorldPlayerVertices.values[i2];
    }
    else if (instance.geometryRole == kRtGeometryRolePlayerViewmodel)
    {
        v0 = rtViewmodelVertices.values[i0];
        v1 = rtViewmodelVertices.values[i1];
        v2 = rtViewmodelVertices.values[i2];
    }
    else
    {
        v0 = rtStaticVertices.values[i0];
        v1 = rtStaticVertices.values[i1];
        v2 = rtStaticVertices.values[i2];
    }
}

HitInfo traceScene(vec3 origin, vec3 direction, float maxDistance, uint mask,
                   float minimumDistance, bool ignoreWater,
                   bool ignorePlayerNearFace)
{
    HitInfo h;
    h.hit = false;
    h.t = maxDistance;
    h.primitive = -1;
    h.instance = 0;
    h.material = -1;
    h.position = origin + direction * maxDistance;
    h.normal = vec3(0.0, 1.0, 0.0);
    h.geometricNormal = h.normal;
    h.base = vec3(0.0);
    h.occlusion = 1.0;
    h.metallic = 0.0;
    h.reflectivity = 0.0;
    h.roughness = 1.0;
    h.emissive = 0.0;
    h.transmission = 0.0;
    h.ior = 1.5;
    h.thickness = 0.0;
    h.attenuationDistance = 0.0;
    h.attenuationColor = vec3(1.0);
    h.materialFlags = 0u;
#ifdef HORDE_RT_RECON_GUIDES
    h.reconstructionPreviousPosition = vec3(0.0);
    h.reconstructionPositionValid = false;
#endif
#ifdef HORDE_RT_PATH_TRACE
    h.pathEmission = vec3(0.0);
    h.pathFrontFace = true;
#endif
#if HORDE_GENERIC_TRANSMISSION_VARIANT
    h.dielectricSpawnPosition = h.position;
    h.dielectricSpawnGuarded = false;
    h.dielectricSpawnMinimumNormalBias = 0.0;
#endif

    rayQueryEXT query;
    uint rayFlags = (ignoreWater || ignorePlayerNearFace)
        ? gl_RayFlagsNoOpaqueEXT : gl_RayFlagsOpaqueEXT;
    rayQueryInitializeEXT(query, topLevelAS, rayFlags, mask, origin,
                          max(minimumDistance, 0.0), direction, maxDistance);
    while (rayQueryProceedEXT(query))
    {
        if ((!ignoreWater && !ignorePlayerNearFace) ||
            rayQueryGetIntersectionTypeEXT(query, false) != gl_RayQueryCandidateIntersectionTriangleEXT)
        {
            continue;
        }
        int candidateInstance = int(rayQueryGetIntersectionInstanceCustomIndexEXT(query, false));
        int candidatePrimitive = rayQueryGetIntersectionPrimitiveIndexEXT(query, false);
        bool candidateIsWater = candidateInstance == kWaterfallInstance ||
            (candidateInstance == 0 &&
             int(worldSurfaces.codes[candidatePrimitive] & 0xffu) == kMaterialWater);
        bool candidateIsPlayerNearFace = false;
        if (ignorePlayerNearFace &&
            rtInstances.values[candidateInstance].geometryRole == kRtGeometryRolePlayerWorldBody)
        {
            RtInstanceMetadata playerMetadata = rtInstances.values[candidateInstance];
            uint geometryIndex = rayQueryGetIntersectionGeometryIndexEXT(query, false);
            if (geometryIndex < playerMetadata.primitiveCount)
            {
                RtPrimitiveMetadata playerPrimitive =
                    rtPrimitives.values[playerMetadata.primitiveBase + geometryIndex];
                uint playerFlags = rtMaterials.values[playerPrimitive.materialIndex].materialFlags.x;
                // A dedicated viewmodel owns the primary arm/gauntlet surfaces.
                // Only the explicit disjoint remainder may enter primary rays
                // from this world-body instance; secondary visibility is intact.
                uint excludedRegion = playerFlags & (kRtMaterialFlagHeadPrimaryMasked |
                                                     kRtMaterialFlagNearFacePrimaryMasked);
                uint remainderOnly = uint((playerMetadata.flags & kRtInstanceFlagBodyRemainderOnlyPrimary) != 0u);
                uint outsideRemainder = uint((playerFlags & kRtMaterialFlagBodyRemainderPrimaryVisible) == 0u);
                candidateIsPlayerNearFace = (excludedRegion | (remainderOnly & outsideRemainder)) != 0u;
            }
        }
        if ((!ignoreWater || !candidateIsWater) &&
            (!ignorePlayerNearFace || !candidateIsPlayerNearFace))
        {
            rayQueryConfirmIntersectionEXT(query);
        }
    }

    if (rayQueryGetIntersectionTypeEXT(query, true) != gl_RayQueryCommittedIntersectionNoneEXT)
    {
        h.hit = true;
        h.t = rayQueryGetIntersectionTEXT(query, true);
        h.primitive = rayQueryGetIntersectionPrimitiveIndexEXT(query, true);
        h.instance = int(rayQueryGetIntersectionInstanceCustomIndexEXT(query, true));
        h.position = origin + direction * h.t;
#ifdef HORDE_RT_RECON_GUIDES
        ReconstructionInstance reconstructionPrevious;
        uint reconstructionMode = 0u;
        if (ignorePlayerNearFace && reconstructionFrame.jitterAndHistory.z > 0.5)
        {
            uint lane = rayQueryGetIntersectionInstanceIdEXT(query, true);
            if (lane < kRtTlasInstanceCapacity)
            {
                reconstructionPrevious = reconstructionFrame.instances[lane];
                reconstructionMode = reconstructionPrevious.validity.x;
                if (reconstructionMode == 1u)
                {
                    h.reconstructionPreviousPosition = h.position;
                    h.reconstructionPositionValid = true;
                }
                else if (reconstructionMode == 2u)
                {
                    vec3 local = rayQueryGetIntersectionWorldToObjectEXT(query, true) * vec4(h.position, 1.0);
                    h.reconstructionPreviousPosition = reconstructionPreviousWorld(reconstructionPrevious, local);
                    h.reconstructionPositionValid = true;
                }
            }
        }
#endif
#ifdef HORDE_RT_PATH_TRACE
        h.pathFrontFace = rayQueryGetIntersectionFrontFaceEXT(query, true);
#endif
        RtInstanceMetadata instanceMetadata = rtInstances.values[h.instance];
        uint geometryIndex = rayQueryGetIntersectionGeometryIndexEXT(query, true);
        if ((instanceMetadata.flags & kRtInstanceFlagStaticPbr) != 0u)
        {
            if (geometryIndex < instanceMetadata.primitiveCount)
            {
                RtPrimitiveMetadata primitiveMetadata =
                    rtPrimitives.values[instanceMetadata.primitiveBase + geometryIndex];
                uint triangleIndex = primitiveMetadata.indexOffset + uint(h.primitive) * 3u;
                uint i0 = primitiveMetadata.vertexOffset + rtStaticIndices.values[triangleIndex];
                uint i1 = primitiveMetadata.vertexOffset + rtStaticIndices.values[triangleIndex + 1u];
                uint i2 = primitiveMetadata.vertexOffset + rtStaticIndices.values[triangleIndex + 2u];
                vec2 bary = rayQueryGetIntersectionBarycentricsEXT(query, true);
                vec3 weights = vec3(1.0 - bary.x - bary.y, bary.x, bary.y);
#ifdef HORDE_RT_RECON_GUIDES
                if (reconstructionMode == 3u)
                {
                    // Same primitive and barycentrics on the previous submitted pose.
                    // Packed vertex indices are translated to this actor's private slab.
                    uvec3 local = uvec3(i0, i1, i2) - reconstructionPrevious.validity.y;
                    if (all(lessThan(local, uvec3(reconstructionPrevious.validity.w))))
                    {
                        uvec3 prior = local + reconstructionPrevious.validity.z;
                        vec3 point = reconstructionPreviousVertex(prior.x) * weights.x +
                            reconstructionPreviousVertex(prior.y) * weights.y +
                            reconstructionPreviousVertex(prior.z) * weights.z;
                        h.reconstructionPreviousPosition = reconstructionPreviousWorld(reconstructionPrevious, point);
                        h.reconstructionPositionValid = true;
                    }
                }
#endif
                StaticRtVertex v0, v1, v2;
                loadPbrTriangle(instanceMetadata, i0, i1, i2, v0, v1, v2);
                vec2 uv = v0.uv0.xy * weights.x + v1.uv0.xy * weights.y +
                          v2.uv0.xy * weights.z;
                mat3 objectToWorld = mat3(rayQueryGetIntersectionObjectToWorldEXT(query, true));
                mat3 normalToWorld = transpose(inverse(objectToWorld));
                vec3 localNormal = normalize(v0.normal.xyz * weights.x +
                                             v1.normal.xyz * weights.y +
                                             v2.normal.xyz * weights.z);
                vec4 localTangent = v0.tangent * weights.x +
                                    v1.tangent * weights.y +
                                    v2.tangent * weights.z;
                vec3 p0 = objectToWorld * v0.position.xyz;
                vec3 p1 = objectToWorld * v1.position.xyz;
                vec3 p2 = objectToWorld * v2.position.xyz;
                vec3 edge1 = p1 - p0;
                vec3 edge2 = p2 - p0;
                vec3 crossEdges = cross(edge1, edge2);
                h.geometricNormal = normalize(crossEdges);
                vec3 worldNormal = normalize(normalToWorld * localNormal);
                if (dot(worldNormal, h.geometricNormal) < 0.0)
                    worldNormal = -worldNormal;
                vec3 worldTangent = objectToWorld * localTangent.xyz;
                worldTangent -= worldNormal * dot(worldNormal, worldTangent);
                if (dot(worldTangent, worldTangent) <= 0.00000001)
                    worldTangent = normalize(cross(
                        abs(worldNormal.y) < 0.9 ? vec3(0.0, 1.0, 0.0)
                                                 : vec3(1.0, 0.0, 0.0),
                        worldNormal));
                else
                    worldTangent = normalize(worldTangent);
                vec3 worldBitangent = normalize(cross(worldNormal, worldTangent)) *
                                      (localTangent.w < 0.0 ? -1.0 : 1.0);
                RtMaterialGpu staticMaterial =
                    rtMaterials.values[primitiveMetadata.materialIndex];
                uv *= staticMaterial.normalScaleUvScaleBlend.yz;
                vec3 normalSample;
                vec4 baseSample;
                vec3 orm;
                if ((staticMaterial.materialFlags.x & kRtMaterialFlagRayFootprintMip) != 0u)
                {
                    // Project a pixel cone onto the triangle and convert it to UV.
                    // The projected cone is elliptical at grazing angles.
                    vec2 delta1 = v1.uv0.xy - v0.uv0.xy;
                    vec2 delta2 = v2.uv0.xy - v0.uv0.xy;
                    // The admitted maps share the base-colour atlas dimensions.
                    vec2 atlasSize = vec2(textureSize(rtBaseColorTextures, 0).xy);
                    vec2 texelScale = staticMaterial.normalScaleUvScaleBlend.yz * atlasSize;
                    float projectedArea = max(abs(dot(direction, crossEdges)), 1e-10);
                    float perspective = mix(1.0, abs(dot(direction, cameraForward)), ignorePlayerNearFace);
                    float cone = h.t * cameraPixelSpread * perspective / projectedArea;
                    vec3 gradU = cross(delta1.x * edge2 - delta2.x * edge1, direction) * (texelScale.x * cone);
                    vec3 gradV = cross(delta1.y * edge2 - delta2.y * edge1, direction) * (texelScale.y * cone);
                    float uu = dot(gradU, gradU);
                    float vv = dot(gradV, gradV);
                    float uvCross = dot(gradU, gradV);
                    float anisotropy = length(vec2(0.5 * (uu - vv), uvCross));
                    float majorSquared = 0.5 * (uu + vv) + anisotropy;
                    float major = sqrt(majorSquared);
                    float minor = sqrt(max(0.0, 0.5 * (uu + vv) - anisotropy));
                    // Keep the mip narrow across the stretch. Two taps cover the
                    // major direction, with a bounded ratio at extreme angles.
                    float tapWidth = max(minor, major * 0.25);
                    // Preserve the authored ground detail with the combined
                    // trilinear and split-tap filter in use.
                    const float kGroundMipBias = -1.25;
                    float mip = max(0.0, log2(max(1.0, tapWidth)) + kGroundMipBias);
                    vec2 majorAxis = mix(vec2(uvCross, majorSquared - uu),
                                        vec2(majorSquared - vv, uvCross), bvec2(uu >= vv));
                    majorAxis *= inversesqrt(max(dot(majorAxis, majorAxis), 1e-12));
                    vec2 offset = majorAxis * (0.25 * max(major - max(tapWidth, 1.0), 0.0)) / atlasSize;
                    vec2 firstUv = uv - offset;
                    vec2 secondUv = uv + offset;
                    vec3 layers = vec3(staticMaterial.textureLayers.xyz);
                    normalSample = 0.5 * (textureLod(rtNormalTextures, vec3(firstUv, layers.y), mip).xyz +
                                          textureLod(rtNormalTextures, vec3(secondUv, layers.y), mip).xyz);
                    baseSample = 0.5 * (textureLod(rtBaseColorTextures, vec3(firstUv, layers.x), mip) +
                                        textureLod(rtBaseColorTextures, vec3(secondUv, layers.x), mip));
                    orm = 0.5 * (textureLod(rtOrmTextures, vec3(firstUv, layers.z), mip).rgb +
                                 textureLod(rtOrmTextures, vec3(secondUv, layers.z), mip).rgb);
                }
                else
                {
                    normalSample = (staticMaterial.materialFlags.x & kRtMaterialFlagNormalTexture) != 0u
                        ? texture(rtNormalTextures, vec3(uv, float(staticMaterial.textureLayers.y))).xyz
                        : vec3(0.5, 0.5, 1.0);
                    baseSample = (staticMaterial.materialFlags.x & kRtMaterialFlagBaseColorTexture) != 0u
                        ? texture(rtBaseColorTextures, vec3(uv, float(staticMaterial.textureLayers.x)))
                        : vec4(1.0);
                    orm = (staticMaterial.materialFlags.x & kRtMaterialFlagOrmTexture) != 0u
                        ? texture(rtOrmTextures, vec3(uv, float(staticMaterial.textureLayers.z))).rgb
                        : vec3(1.0);
                }
                vec3 sampledNormal = normalSample * 2.0 - 1.0;
                sampledNormal = scaledTangentNormal(
                    sampledNormal, staticMaterial.normalScaleUvScaleBlend.x);
                vec3 mappedNormal = worldTangent * sampledNormal.x +
                                      worldBitangent * sampledNormal.y +
                                      worldNormal * sampledNormal.z;
                h.normal = normalize(mix(worldNormal, mappedNormal,
                    staticMaterial.normalScaleUvScaleBlend.w));
                h.normal = mix(h.normal, -h.normal, bvec3(dot(h.normal, h.geometricNormal) < 0.0));
                vec3 emissiveSample = (staticMaterial.materialFlags.x &
                    kRtMaterialFlagEmissiveTexture) != 0u
                    ? texture(rtEmissiveTextures,
                        vec3(uv, float(staticMaterial.textureLayers.w))).rgb
                    : vec3(1.0);
                h.material = 100 + int(primitiveMetadata.materialIndex);
                h.base = baseSample.rgb * staticMaterial.baseColorFactor.rgb;
                h.occlusion = mix(1.0, orm.r,
                    staticMaterial.metallicRoughnessOcclusionTransmission.z);
                h.metallic = clamp(orm.b *
                    staticMaterial.metallicRoughnessOcclusionTransmission.x, 0.0, 1.0);
                float roughness = clamp(orm.g *
                    staticMaterial.metallicRoughnessOcclusionTransmission.y, 0.04, 1.0);
                h.roughness = roughness;
                h.reflectivity = mix(0.04, 0.92, h.metallic) * (1.0 - roughness * 0.45);
                h.transmission = clamp(
                    staticMaterial.metallicRoughnessOcclusionTransmission.w, 0.0, 1.0);
                h.ior = clamp(staticMaterial.iorThicknessAttenuationDistance.x, 1.0, 4.0);
                h.thickness = max(staticMaterial.iorThicknessAttenuationDistance.y, 0.0);
                h.attenuationDistance = staticMaterial.iorThicknessAttenuationDistance.z;
                h.attenuationColor = clamp(staticMaterial.attenuationColor.rgb,
                                            vec3(0.0), vec3(1.0));
                h.materialFlags = staticMaterial.materialFlags.x;
#if HORDE_GENERIC_TRANSMISSION_VARIANT
                if ((h.materialFlags & kRtMaterialFlagTransmission) != 0u)
                {
                    // Spawn dielectric paths on the intersected triangle, not
                    // origin+direction*t: cancellation can place a near-corner
                    // entry outside its adjacent micrometre-scale exit. Keep
                    // object-space interpolation and add translation last.
                    precise vec3 localPosition = v0.position.xyz +
                        (bary.x * (v1.position.xyz - v0.position.xyz) +
                         bary.y * (v2.position.xyz - v0.position.xyz));
                    precise vec3 surfacePosition = objectToWorld * localPosition +
                        rayQueryGetIntersectionObjectToWorldEXT(query, true)[3];
                    h.position = surfacePosition;
                    h.dielectricSpawnPosition = surfacePosition;
                    if ((h.materialFlags & kRtMaterialFlagCertifiedRectangularVolume) != 0u)
                        h.dielectricSpawnGuarded = guardedRectangularDielectricSpawn(
                            v0.position.xyz, v1.position.xyz, v2.position.xyz, bary,
                            localPosition, surfacePosition, h.geometricNormal,
                            rayQueryGetIntersectionObjectToWorldEXT(query, true),
                            rayQueryGetIntersectionWorldToObjectEXT(query, true),
                            staticMaterial.iorThicknessAttenuationDistance.w,
                            staticMaterial.attenuationColor.w,
                            h.dielectricSpawnPosition, h.dielectricSpawnMinimumNormalBias);
                }
#endif
                vec3 emission = emissiveSample * staticMaterial.emissiveFactorStrength.rgb *
                                staticMaterial.emissiveFactorStrength.w;
                h.emissive = max(emission.r, max(emission.g, emission.b));
#ifdef HORDE_RT_PATH_TRACE
                h.pathEmission = emission;
#else
                if (h.emissive > 0.0001) h.base = emission / h.emissive;
#endif
            }
            else if (instanceMetadata.emitterIndex != 0u &&
                     geometryIndex >= instanceMetadata.primitiveCount)
            {
                RtFireEmitterGpu emitter;
                bool emitterActive = findFireEmitter(instanceMetadata.emitterIndex, emitter);
                h.base = emitterActive
                    ? tunedLightColor(emitter.colourIntensity.rgb, kLightTorch)
                    : vec3(0.045, 0.025, 0.018);
                h.emissive = emitterActive ? emitter.colourIntensity.w * 4.6 : 0.0;
#ifdef HORDE_RT_PATH_TRACE
                h.pathEmission = h.base * h.emissive;
#endif
                if (!emitterActive || emitter.colourIntensity.w <= 0.001)
                    h.base = vec3(0.045, 0.025, 0.018);
                h.normal = normalize(-direction);
                h.geometricNormal = h.normal;
                h.metallic = 0.0;
                h.reflectivity = 0.0;
            }
        }
        else
        {
            // Explicit procedural owners project in their BLAS coordinates,
            // so rigid movement carries the texture with the geometry. Ordinary
            // world/water/player proofs keep their accepted world projection.
            vec3 materialPosition = h.position;
            if (rtInstances.values[h.instance].reserved1 != 0u)
                materialPosition = rayQueryGetIntersectionObjectRayOriginEXT(query, true)
                    + rayQueryGetIntersectionObjectRayDirectionEXT(query, true) * h.t;
            materialForPrimitive(h.primitive, h.instance, materialPosition, h.material,
                                 h.normal, h.geometricNormal, h.base, h.metallic,
                                 h.reflectivity, h.occlusion, h.emissive);
        if (h.instance == 2 || h.instance == 18 || h.instance == kKeeperInstanceMetadataIndex)
        {
            const int firstVertex = h.primitive * 3;
            const vec2 bary = rayQueryGetIntersectionBarycentricsEXT(query, true);
            const float w0 = 1.0 - bary.x - bary.y;
            bool lichInstance = h.instance == kKeeperInstanceMetadataIndex;
            bool secondSkeletonPose = h.instance == 18;
            vec3 localNormal = lichInstance
                ? normalize(lich.vertices[firstVertex].normal.xyz * w0
                    + lich.vertices[firstVertex + 1].normal.xyz * bary.x
                    + lich.vertices[firstVertex + 2].normal.xyz * bary.y)
                : (secondSkeletonPose
                    ? normalize(secondSkeleton.vertices[firstVertex].normal.xyz * w0
                        + secondSkeleton.vertices[firstVertex + 1].normal.xyz * bary.x
                        + secondSkeleton.vertices[firstVertex + 2].normal.xyz * bary.y)
                    : normalize(skeleton.vertices[firstVertex].normal.xyz * w0
                        + skeleton.vertices[firstVertex + 1].normal.xyz * bary.x
                        + skeleton.vertices[firstVertex + 2].normal.xyz * bary.y));
            const mat3 objectToWorld = mat3(rayQueryGetIntersectionObjectToWorldEXT(query, true));
            h.normal = normalize(objectToWorld * localNormal);
            vec3 edgeA = lichInstance
                ? lich.vertices[firstVertex + 1].position.xyz - lich.vertices[firstVertex].position.xyz
                : (secondSkeletonPose
                    ? secondSkeleton.vertices[firstVertex + 1].position.xyz - secondSkeleton.vertices[firstVertex].position.xyz
                    : skeleton.vertices[firstVertex + 1].position.xyz - skeleton.vertices[firstVertex].position.xyz);
            vec3 edgeB = lichInstance
                ? lich.vertices[firstVertex + 2].position.xyz - lich.vertices[firstVertex].position.xyz
                : (secondSkeletonPose
                    ? secondSkeleton.vertices[firstVertex + 2].position.xyz - secondSkeleton.vertices[firstVertex].position.xyz
                    : skeleton.vertices[firstVertex + 2].position.xyz - skeleton.vertices[firstVertex].position.xyz);
            vec3 faceNormal = cross(edgeA, edgeB);
            h.geometricNormal = length(faceNormal) > 0.00001
                ? normalize(objectToWorld * normalize(faceNormal))
                : h.normal;
            if (dot(h.geometricNormal, -direction) < 0.0)
            {
                h.geometricNormal = -h.geometricNormal;
            }
            if (lichInstance)
            {
                vec2 uv = lich.vertices[firstVertex].texcoord.xy * w0
                    + lich.vertices[firstVertex + 1].texcoord.xy * bary.x
                    + lich.vertices[firstVertex + 2].texcoord.xy * bary.y;
                vec3 albedo = texture(lichBaseColor, vec3(uv, 0.0)).rgb;
                vec3 glow = texture(lichEmissive, vec3(uv, 0.0)).rgb;
                float glowMask = smoothstep(0.025, 0.50, max(glow.r, max(glow.g, glow.b)));
                vec3 authoredStaffEmission = mix(albedo * 0.72, vec3(0.72, 0.12, 1.0), glowMask);
                h.base = glowMask > 0.0 ? tunedLightColor(authoredStaffEmission, kLightStaff)
                                        : albedo * 0.72;
                h.emissive = glowMask * (3.8 + controls.staffLightStrength * 2.3);
            }
        }
        }
#ifdef HORDE_RT_PATH_TRACE
        if ((instanceMetadata.flags & kRtInstanceFlagStaticPbr) == 0u)
            h.pathEmission = h.base * h.emissive;
#endif
    }
    return h;
}

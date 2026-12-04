#include "rt_fire.glsl"

vec2 lightTuning(int group)
{
    if (group == kLightTorch)
        return vec2(controls.torchHueDegrees, controls.torchIntensityScale);
    if (group == kLightSkylight)
        return vec2(controls.skylightHueDegrees, controls.skylightIntensityScale);
    if (group == kLightPassage)
        return vec2(controls.passageHueDegrees, controls.passageIntensityScale);
    return vec2(controls.staffHueDegrees, controls.staffIntensityScale);
}

vec3 tunedLightColor(vec3 authoredColor, int group)
{
    vec2 tuning = lightTuning(group);
    float maximum = max(authoredColor.r, max(authoredColor.g, authoredColor.b));
    float intensityScale = tuning.y;
    if (maximum <= 0.0 || intensityScale <= 0.0)
    {
        return vec3(0.0);
    }
    if (abs(tuning.x) <= 0.0001)
    {
        return authoredColor * intensityScale;
    }

    float minimum = min(authoredColor.r, min(authoredColor.g, authoredColor.b));
    float chroma = maximum - minimum;
    float hue = 0.0;
    if (chroma > 0.000001)
    {
        hue = authoredColor.r >= maximum
            ? (authoredColor.g - authoredColor.b) / chroma
            : (authoredColor.g >= maximum
                ? 2.0 + (authoredColor.b - authoredColor.r) / chroma
                : 4.0 + (authoredColor.r - authoredColor.g) / chroma);
        hue = fract(hue / 6.0 + tuning.x / 360.0);
    }
    float saturation = chroma / maximum;
    vec3 phase = abs(fract(hue + vec3(0.0, 2.0 / 3.0, 1.0 / 3.0)) * 6.0 - 3.0);
    vec3 rotated = maximum * mix(vec3(1.0), clamp(phase - 1.0, 0.0, 1.0), saturation);
    return rotated * intensityScale;
}

float villageDaylight()
{
    return rtHeldLight.value.playerTransform.y;
}

vec3 morningSunDirection(float progress)
{
    // The eastern sky brightens in twilight before the sun crosses the horizon.
    float ascent = smoothstep(0.60, 1.0, progress);
    return normalize(vec3(0.94, mix(-0.12, 0.66, ascent), -0.34));
}

vec3 environmentRadiance(vec3 d, bool includeDiscs)
{
    // The same real ray direction samples the panorama for primary misses,
    // glass transmission and reflected misses. It adds no scene light or
    // visibility shortcut. sRGB texture views return linear colour here.
    d = normalize(d);
    const float pi = 3.141592653589793;
    vec2 environmentUv = vec2(0.5 + atan(d.z, d.x) / (2.0 * pi),
                              acos(clamp(d.y, -1.0, 1.0)) / pi);
    // Raygen/compute have no implicit derivatives. Use a bounded common LOD
    // from actual render extent, retaining mip0 at ordinary demo resolutions.
    vec2 texelRatio = vec2(textureSize(rtEnvironmentTexture, 0)) /
                     max(vec2(HORDE_RT_PIXEL_EXTENT.xy), vec2(1.0));
    float environmentLod = max(0.0, log2(max(texelRatio.x, texelRatio.y)));
    vec3 sky = textureLod(rtEnvironmentTexture, environmentUv, environmentLod).rgb;
    float moonAlignment = max(dot(d, kMoonDirection), 0.0);
    float moonDisc = smoothstep(0.99945, 0.99988, moonAlignment);
    float moonHalo = pow(moonAlignment, 96.0);
    if (includeDiscs) sky += vec3(0.52, 0.62, 0.82) * moonDisc;
    sky += vec3(0.10, 0.14, 0.23) * moonHalo;
    sky += vec3(0.045, 0.018, 0.008) * smoothstep(-0.35, 0.15, -d.y);
    float day = villageDaylight();
    if (day > 0.0)
    {
        vec3 sun = morningSunDirection(day);
        float alignment = max(dot(d, sun), 0.0);
        float elevation = clamp(d.y, 0.0, 1.0);
        float morning = smoothstep(0.16, 0.80, day);
        vec3 horizon = mix(vec3(0.44, 0.19, 0.12), vec3(0.84, 0.74, 0.61), morning);
        vec3 zenith = mix(vec3(0.065, 0.14, 0.29), vec3(0.17, 0.41, 0.73), morning);
        vec3 air = mix(horizon, zenith, sqrt(elevation));
        // Broad cloud masses in the native panorama carry through first light.
        float cloud = smoothstep(0.012,0.15,dot(sky,vec3(0.2126,0.7152,0.0722)));
        air = mix(air, mix(horizon,vec3(0.85,0.87,0.90),morning), cloud*0.49);
        air += vec3(0.51,0.23,0.075)*pow(alignment,12.0)*(1.0-0.65*morning);
        sky = mix(sky, air, smoothstep(0.0, 0.68, day));
        if (includeDiscs)
            sky += vec3(4.8,3.4,1.8)*smoothstep(0.99984,0.99998,alignment)*smoothstep(0.70,0.82,day);
    }
    return tunedLightColor(sky, kLightSkylight);
}

vec3 skyColor(vec3 d)
{
    return environmentRadiance(d,true);
}

float puddleMask(vec3 p)
{
    return (1.0 - smoothstep(0.0, 0.20, abs(p.x + 0.28)))
         * (1.0 - smoothstep(0.0, 2.1, abs(p.z - 0.4)));
}

#include "rt_hit_decode.glsl"
vec3 dielectricBeerLambert(vec3 attenuationColor, float pathLength,
                           float attenuationDistance);
float dielectricRayEpsilon(vec3 position, float interfaceDistance);
vec3 advanceDielectricRayOrigin(vec3 position, vec3 geometricNormal,
                                vec3 direction, float epsilon);

const int kMobileShadowInterfaces = 4;
const int kHighShadowInterfaces = 8;
const int kMobileShadowVolumes = 2;
const int kHighShadowVolumes = 4;

#if defined(HORDE_RT_VARIANT_QUALITY)
#define HORDE_RT_SHADOW_INTERFACE_CEILING kRtVariantShadowInterfaceBudget
#define HORDE_RT_SHADOW_VOLUME_CAPACITY kRtVariantShadowVolumeBudget
#else
#define HORDE_RT_SHADOW_INTERFACE_CEILING kHighShadowInterfaces
#define HORDE_RT_SHADOW_VOLUME_CAPACITY kHighShadowVolumes
#endif

struct ShadowHit
{
    bool hit;
    bool transparent;
    bool thinWall;
    bool certifiedClosedVolume;
    bool entering;
    float t;
    uint instance;
    uint material;
    float transmission;
    vec3 tint;
    vec3 attenuationColor;
    float attenuationDistance;
};

ShadowHit traceNearestShadowHit(vec3 origin, vec3 direction,
                                float maxDistance, uint mask,
                                float minimumDistance)
{
    ShadowHit result;
    result.hit = false;
    result.transparent = false;
    result.thinWall = false;
    result.certifiedClosedVolume = false;
    result.entering = true;
    result.t = maxDistance;
    result.instance = 0u;
    result.material = 0u;
    result.transmission = 0.0;
    result.tint = vec3(1.0);
    result.attenuationColor = vec3(1.0);
    result.attenuationDistance = 0.0;

    rayQueryEXT query;
    rayQueryInitializeEXT(query, topLevelAS, gl_RayFlagsNoOpaqueEXT, mask,
                          origin, max(minimumDistance, 0.000001), direction,
                          max(maxDistance, 0.000004));
    while (rayQueryProceedEXT(query))
    {
        if (rayQueryGetIntersectionTypeEXT(query, false) !=
            gl_RayQueryCandidateIntersectionTriangleEXT)
            continue;
        int candidateInstance = int(
            rayQueryGetIntersectionInstanceCustomIndexEXT(query, false));
        int candidatePrimitive = rayQueryGetIntersectionPrimitiveIndexEXT(query, false);
        bool transparentWorldPane = candidateInstance == kWaterfallInstance;
        if (candidateInstance == 0)
        {
            int material = int(worldSurfaces.codes[candidatePrimitive] & 0xffu);
            transparentWorldPane = material == kMaterialClearGlass ||
                                   material == kMaterialWater;
        }
        if (!transparentWorldPane)
            rayQueryConfirmIntersectionEXT(query);
    }

    if (rayQueryGetIntersectionTypeEXT(query, true) ==
        gl_RayQueryCommittedIntersectionNoneEXT)
        return result;

    result.hit = true;
    result.t = rayQueryGetIntersectionTEXT(query, true);
    result.instance = uint(
        rayQueryGetIntersectionInstanceCustomIndexEXT(query, true));
    result.entering = rayQueryGetIntersectionFrontFaceEXT(query, true);
    RtInstanceMetadata instanceMetadata = rtInstances.values[result.instance];
    if ((instanceMetadata.flags & kRtInstanceFlagStaticPbr) == 0u)
        return result;
    uint geometryIndex = rayQueryGetIntersectionGeometryIndexEXT(query, true);
    if (geometryIndex >= instanceMetadata.primitiveCount)
        return result;
    RtPrimitiveMetadata primitiveMetadata = rtPrimitives.values[
        instanceMetadata.primitiveBase + geometryIndex];
    RtMaterialGpu material = rtMaterials.values[primitiveMetadata.materialIndex];
    float transmission = clamp(
        material.metallicRoughnessOcclusionTransmission.w, 0.0, 1.0);
    float metallic = clamp(
        material.metallicRoughnessOcclusionTransmission.x, 0.0, 1.0);
    bool materialTransmits =
        (material.materialFlags.x & kRtMaterialFlagTransmission) != 0u &&
        transmission > 0.001 && metallic <= 0.5;
    if (!materialTransmits)
        return result;
    result.transparent = true;
    result.thinWall =
        (material.materialFlags.x & kRtMaterialFlagThinWall) != 0u;
    result.certifiedClosedVolume =
        (material.materialFlags.x & kRtMaterialFlagCertifiedClosedVolume) != 0u;
    result.material = primitiveMetadata.materialIndex;
    result.transmission = transmission;
    result.tint = clamp(material.baseColorFactor.rgb, vec3(0.0), vec3(1.0));
    result.attenuationColor = clamp(
        material.attenuationColor.rgb, vec3(0.0), vec3(1.0));
    result.attenuationDistance =
        material.iorThicknessAttenuationDistance.z;
    return result;
}

vec3 shadowTransmittanceMask(vec3 origin, vec3 direction,
                             float maxDistance, uint mask)
{
#if defined(HORDE_RT_VARIANT_QUALITY)
    const int interfaceBudget = kRtVariantShadowInterfaceBudget;
    const int volumeBudget = kRtVariantShadowVolumeBudget;
#else
    int interfaceBudget = controls.waterQuality >= 1.5
        ? kHighShadowInterfaces : kMobileShadowInterfaces;
    int volumeBudget = controls.waterQuality >= 1.5
        ? kHighShadowVolumes : kMobileShadowVolumes;
#endif
    int interfaceCount = 0;
    uint volumeInstances[HORDE_RT_SHADOW_VOLUME_CAPACITY];
    uint volumeMaterials[HORDE_RT_SHADOW_VOLUME_CAPACITY];
    uint volumeMaterialFlags[HORDE_RT_SHADOW_VOLUME_CAPACITY];
    float volumeEntryDistances[HORDE_RT_SHADOW_VOLUME_CAPACITY];
    vec4 volumeAttenuation[HORDE_RT_SHADOW_VOLUME_CAPACITY];
    int volumeDepth = 0;
    bool observedClosedVolumeEntry = false;
    vec3 transmittance = vec3(1.0);
    vec3 currentOrigin = origin;
    float travelledDistance = 0.0;
    float remainingDistance = max(maxDistance, 0.0);
    for (int traversal = 0; traversal <= HORDE_RT_SHADOW_INTERFACE_CEILING; ++traversal)
    {
        if (remainingDistance <= 0.0)
        {
            if (volumeDepth > 0)
                RT_DIAG_ADD(shadowFiniteEndpointVolumeCount,
                          uint(volumeDepth));
            for (int volumeIndex = 0; volumeIndex < volumeDepth; ++volumeIndex)
            {
                vec4 attenuation = volumeAttenuation[volumeIndex];
                transmittance *= dielectricBeerLambert(
                    attenuation.rgb,
                    max(maxDistance - volumeEntryDistances[volumeIndex], 0.0),
                    attenuation.a);
            }
            return clamp(transmittance, vec3(0.0), vec3(1.0));
        }
        float epsilon = dielectricRayEpsilon(currentOrigin, travelledDistance);
        float minimumDistance = interfaceCount == 0 ? 0.0015 : epsilon * 0.5;
        ShadowHit nearest = traceNearestShadowHit(
            currentOrigin, direction, remainingDistance, mask, minimumDistance);
        if (!nearest.hit)
        {
            // A shadow query is a finite segment to a sampled light. Open
            // media here mean that the light endpoint is inside each medium,
            // so retain their partial path attenuation without inventing an
            // exit surface beyond the endpoint.
            if (volumeDepth > 0)
                RT_DIAG_ADD(shadowFiniteEndpointVolumeCount,
                          uint(volumeDepth));
            for (int volumeIndex = 0; volumeIndex < volumeDepth; ++volumeIndex)
            {
                vec4 attenuation = volumeAttenuation[volumeIndex];
                transmittance *= dielectricBeerLambert(
                    attenuation.rgb,
                    max(maxDistance - volumeEntryDistances[volumeIndex], 0.0),
                    attenuation.a);
            }
            return clamp(transmittance, vec3(0.0), vec3(1.0));
        }
        if (!nearest.transparent)
        {
            bool everyOpenVolumeCertified = volumeDepth > 0;
            for (int volumeIndex = 0; volumeIndex < HORDE_RT_SHADOW_VOLUME_CAPACITY;
                 ++volumeIndex)
            {
                if (volumeIndex < volumeDepth)
                    everyOpenVolumeCertified = everyOpenVolumeCertified &&
                        (volumeMaterialFlags[volumeIndex] &
                         kRtMaterialFlagCertifiedClosedVolume) != 0u;
            }
            if (everyOpenVolumeCertified)
            {
                RT_DIAG_ADD(shadowCertifiedClosedVolumeRecoveryCount,
                          1u);
                RT_DIAG_OR(certifiedClosedVolumeRecoveryReasonMask,
                         32u);
            }
            return vec3(0.0);
        }
        if (interfaceCount >= interfaceBudget)
        {
            bool everyOpenVolumeCertified = nearest.certifiedClosedVolume;
            for (int volumeIndex = 0; volumeIndex < HORDE_RT_SHADOW_VOLUME_CAPACITY;
                 ++volumeIndex)
            {
                if (volumeIndex < volumeDepth)
                    everyOpenVolumeCertified = everyOpenVolumeCertified &&
                        (volumeMaterialFlags[volumeIndex] &
                         kRtMaterialFlagCertifiedClosedVolume) != 0u;
            }
            if (everyOpenVolumeCertified)
            {
                RT_DIAG_ADD(shadowCertifiedClosedVolumeRecoveryCount,
                          1u);
                RT_DIAG_OR(certifiedClosedVolumeRecoveryReasonMask,
                         64u);
                return vec3(0.0);
            }
            RT_DIAG_ADD(shadowOverflowCount, 1u);
            if (nearest.instance == 8u ||
                (volumeDepth > 0 && volumeInstances[volumeDepth - 1] == 8u))
                RT_DIAG_ADD(productionPaneStackFailureCount, 1u);
            return clamp(transmittance * vec3(0.08), vec3(0.0), vec3(1.0));
        }
        ++interfaceCount;
        float absoluteDistance = travelledDistance + nearest.t;
        if (nearest.thinWall)
        {
            transmittance *= nearest.transmission *
                mix(vec3(1.0), nearest.tint, 0.12);
        }
        else if (nearest.entering)
        {
            if (volumeDepth >= volumeBudget)
            {
                bool everyOpenVolumeCertified = nearest.certifiedClosedVolume;
                for (int volumeIndex = 0; volumeIndex < HORDE_RT_SHADOW_VOLUME_CAPACITY;
                     ++volumeIndex)
                {
                    if (volumeIndex < volumeDepth)
                        everyOpenVolumeCertified = everyOpenVolumeCertified &&
                            (volumeMaterialFlags[volumeIndex] &
                             kRtMaterialFlagCertifiedClosedVolume) != 0u;
                }
                if (everyOpenVolumeCertified)
                {
                    RT_DIAG_ADD(shadowCertifiedClosedVolumeRecoveryCount,
                              1u);
                    RT_DIAG_OR(certifiedClosedVolumeRecoveryReasonMask,
                             128u);
                    return vec3(0.0);
                }
                RT_DIAG_ADD(shadowOverflowCount, 1u);
                if (nearest.instance == 8u)
                    RT_DIAG_ADD(productionPaneStackFailureCount, 1u);
                return clamp(transmittance * vec3(0.08), vec3(0.0), vec3(1.0));
            }
            observedClosedVolumeEntry = true;
            volumeInstances[volumeDepth] = nearest.instance;
            volumeMaterials[volumeDepth] = nearest.material;
            volumeMaterialFlags[volumeDepth] = nearest.certifiedClosedVolume
                ? kRtMaterialFlagCertifiedClosedVolume : 0u;
            volumeEntryDistances[volumeDepth] = absoluteDistance;
            volumeAttenuation[volumeDepth] = vec4(
                nearest.attenuationColor, nearest.attenuationDistance);
            ++volumeDepth;
            transmittance *= nearest.transmission;
        }
        else
        {
            if (volumeDepth <= 0 && !observedClosedVolumeEntry)
            {
                // Surface and emissive samples can physically begin inside a
                // closed dielectric. Consecutive leading exits represent
                // nested origin-containing media. Account for each complete
                // origin-to-boundary path without fabricating a stack entry.
                transmittance *= nearest.transmission * dielectricBeerLambert(
                    nearest.attenuationColor, absoluteDistance,
                    nearest.attenuationDistance);
                RT_DIAG_ADD(shadowImplicitOriginExitCount, 1u);
            }
            else if (volumeDepth <= 0 ||
                volumeInstances[volumeDepth - 1] != nearest.instance ||
                volumeMaterials[volumeDepth - 1] != nearest.material)
            {
                bool everyOpenVolumeCertified = nearest.certifiedClosedVolume;
                for (int volumeIndex = 0; volumeIndex < HORDE_RT_SHADOW_VOLUME_CAPACITY;
                     ++volumeIndex)
                {
                    if (volumeIndex < volumeDepth)
                        everyOpenVolumeCertified = everyOpenVolumeCertified &&
                            (volumeMaterialFlags[volumeIndex] &
                             kRtMaterialFlagCertifiedClosedVolume) != 0u;
                }
                if (everyOpenVolumeCertified)
                {
                    // The certified manifold cannot leak energy through a
                    // mismatched grazing edge. Block the sample and count the
                    // finite-precision recovery without hiding invalid assets.
                    RT_DIAG_ADD(shadowCertifiedClosedVolumeRecoveryCount,
                              1u);
                    RT_DIAG_OR(certifiedClosedVolumeRecoveryReasonMask,
                             256u);
                    return vec3(0.0);
                }
                RT_DIAG_ADD(unclosedVolumeCount, 1u);
                RT_DIAG_ADD(shadowUnclosedVolumeCount, 1u);
                if (nearest.instance == 8u ||
                    (volumeDepth > 0 && volumeInstances[volumeDepth - 1] == 8u))
                    RT_DIAG_ADD(productionPaneStackFailureCount, 1u);
                RT_DIAG_ADD(shadowMismatchedExitCount, 1u);
                if (volumeDepth <= 0)
                    RT_DIAG_ADD(shadowMismatchEmptyCount, 1u);
                return clamp(transmittance * vec3(0.08), vec3(0.0), vec3(1.0));
            }
            else
            {
                --volumeDepth;
                vec4 attenuation = volumeAttenuation[volumeDepth];
                transmittance *= dielectricBeerLambert(
                    attenuation.rgb,
                    max(absoluteDistance - volumeEntryDistances[volumeDepth], 0.0),
                    attenuation.a);
            }
        }

        vec3 hitPosition = currentOrigin + direction * nearest.t;
        epsilon = dielectricRayEpsilon(hitPosition, absoluteDistance);
        currentOrigin = hitPosition + direction * epsilon;
        travelledDistance = absoluteDistance + epsilon;
        remainingDistance = max(maxDistance - travelledDistance, 0.0);
    }
    bool everyOpenVolumeCertified = volumeDepth > 0;
    for (int volumeIndex = 0; volumeIndex < HORDE_RT_SHADOW_VOLUME_CAPACITY; ++volumeIndex)
    {
        if (volumeIndex < volumeDepth)
            everyOpenVolumeCertified = everyOpenVolumeCertified &&
                (volumeMaterialFlags[volumeIndex] &
                 kRtMaterialFlagCertifiedClosedVolume) != 0u;
    }
    if (everyOpenVolumeCertified)
    {
        RT_DIAG_ADD(shadowCertifiedClosedVolumeRecoveryCount,
                  1u);
        RT_DIAG_OR(certifiedClosedVolumeRecoveryReasonMask,
                 512u);
        return vec3(0.0);
    }
    RT_DIAG_ADD(shadowOverflowCount, 1u);
    if (volumeDepth > 0 && volumeInstances[volumeDepth - 1] == 8u)
        RT_DIAG_ADD(productionPaneStackFailureCount, 1u);
    return clamp(transmittance * vec3(0.08), vec3(0.0), vec3(1.0));
}

// Phone-safe ordered shadow transport for the production path. A shadow ray
// may cross several closed panes sequentially, but only one volume may be open
// at a time. That matches the asset contract for the lantern and fixture while
// making nested glass-on-glass terminate conservatively instead of carrying a
// dynamically indexed volume stack in every raygen invocation. Mobile and
// High retain the same entry/exit, thickness and Beer-Lambert model; High only
// raises the ordered interface ceiling.
vec3 compactShadowTransmittanceMask(vec3 origin, vec3 direction,
                                    float maxDistance, uint mask)
{
#if defined(HORDE_RT_VARIANT_QUALITY)
    const int interfaceBudget = kRtVariantShadowInterfaceBudget;
#else
    int interfaceBudget = controls.waterQuality >= 1.5
        ? kHighShadowInterfaces : kMobileShadowInterfaces;
#endif
    int interfaceCount = 0;
    bool volumeOpen = false;
    bool observedClosedVolumeEntry = false;
    bool volumeCertified = false;
    uint volumeInstance = 0u;
    uint volumeMaterial = 0u;
    float volumeEntryDistance = 0.0;
    vec3 volumeAttenuationColor = vec3(1.0);
    float volumeAttenuationDistance = 0.0;
    vec3 transmittance = vec3(1.0);
    vec3 currentOrigin = origin;
    float travelledDistance = 0.0;
    float remainingDistance = max(maxDistance, 0.0);

    for (int traversal = 0; traversal <= HORDE_RT_SHADOW_INTERFACE_CEILING; ++traversal)
    {
        if (remainingDistance <= 0.0)
        {
            if (volumeOpen)
            {
                transmittance *= dielectricBeerLambert(
                    volumeAttenuationColor,
                    max(maxDistance - volumeEntryDistance, 0.0),
                    volumeAttenuationDistance);
                RT_DIAG_ADD(shadowFiniteEndpointVolumeCount,
                          1u);
            }
            return clamp(transmittance, vec3(0.0), vec3(1.0));
        }

        float epsilon = dielectricRayEpsilon(currentOrigin, travelledDistance);
        float minimumDistance = interfaceCount == 0 ? 0.0015 : epsilon * 0.5;
        ShadowHit nearest = traceNearestShadowHit(
            currentOrigin, direction, remainingDistance, mask, minimumDistance);
        if (!nearest.hit)
        {
            if (volumeOpen)
            {
                transmittance *= dielectricBeerLambert(
                    volumeAttenuationColor,
                    max(maxDistance - volumeEntryDistance, 0.0),
                    volumeAttenuationDistance);
                RT_DIAG_ADD(shadowFiniteEndpointVolumeCount,
                          1u);
            }
            return clamp(transmittance, vec3(0.0), vec3(1.0));
        }
        if (!nearest.transparent)
        {
            if (volumeOpen && volumeCertified)
            {
                RT_DIAG_ADD(shadowCertifiedClosedVolumeRecoveryCount,
                    1u);
                RT_DIAG_OR(certifiedClosedVolumeRecoveryReasonMask,
                    32u);
            }
            return vec3(0.0);
        }
        if (interfaceCount >= interfaceBudget)
        {
            RT_DIAG_ADD(shadowOverflowCount, 1u);
            if (nearest.instance == 8u || (volumeOpen && volumeInstance == 8u))
                RT_DIAG_ADD(productionPaneStackFailureCount, 1u);
            return clamp(transmittance * vec3(0.08), vec3(0.0), vec3(1.0));
        }
        ++interfaceCount;

        float absoluteDistance = travelledDistance + nearest.t;
        if (nearest.thinWall)
        {
            transmittance *= nearest.transmission *
                mix(vec3(1.0), nearest.tint, 0.12);
        }
        else if (nearest.entering)
        {
            // The runtime asset contract forbids overlapping closed panes.
            // Treat a nested entry as a bounded invalid-stack recovery.
            if (volumeOpen)
            {
                RT_DIAG_ADD(shadowOverflowCount, 1u);
                if (nearest.instance == 8u || volumeInstance == 8u)
                    RT_DIAG_ADD(productionPaneStackFailureCount,
                        1u);
                return vec3(0.0);
            }
            observedClosedVolumeEntry = true;
            volumeOpen = true;
            volumeCertified = nearest.certifiedClosedVolume;
            volumeInstance = nearest.instance;
            volumeMaterial = nearest.material;
            volumeEntryDistance = absoluteDistance;
            volumeAttenuationColor = nearest.attenuationColor;
            volumeAttenuationDistance = nearest.attenuationDistance;
            transmittance *= nearest.transmission;
        }
        else if (!volumeOpen && !observedClosedVolumeEntry)
        {
            // The sampled light segment begins inside this closed medium.
            transmittance *= nearest.transmission * dielectricBeerLambert(
                nearest.attenuationColor, absoluteDistance,
                nearest.attenuationDistance);
            RT_DIAG_ADD(shadowImplicitOriginExitCount,
                      1u);
        }
        else if (!volumeOpen || volumeInstance != nearest.instance ||
                 volumeMaterial != nearest.material)
        {
            if (volumeCertified && nearest.certifiedClosedVolume)
            {
                RT_DIAG_ADD(shadowCertifiedClosedVolumeRecoveryCount,
                    1u);
                RT_DIAG_OR(certifiedClosedVolumeRecoveryReasonMask,
                    256u);
                return vec3(0.0);
            }
            RT_DIAG_ADD(unclosedVolumeCount, 1u);
            RT_DIAG_ADD(shadowUnclosedVolumeCount, 1u);
            RT_DIAG_ADD(shadowMismatchedExitCount, 1u);
            if (!volumeOpen)
                RT_DIAG_ADD(shadowMismatchEmptyCount, 1u);
            if (nearest.instance == 8u || (volumeOpen && volumeInstance == 8u))
                RT_DIAG_ADD(productionPaneStackFailureCount, 1u);
            return clamp(transmittance * vec3(0.08), vec3(0.0), vec3(1.0));
        }
        else
        {
            transmittance *= dielectricBeerLambert(
                volumeAttenuationColor,
                max(absoluteDistance - volumeEntryDistance, 0.0),
                volumeAttenuationDistance);
            volumeOpen = false;
            volumeCertified = false;
        }

        if (max(transmittance.r, max(transmittance.g, transmittance.b)) <= 0.001)
            return vec3(0.0);

        vec3 hitPosition = currentOrigin + direction * nearest.t;
        epsilon = dielectricRayEpsilon(hitPosition, absoluteDistance);
        currentOrigin = hitPosition + direction * epsilon;
        travelledDistance = absoluteDistance + epsilon;
        remainingDistance = max(maxDistance - travelledDistance, 0.0);
    }

    RT_DIAG_ADD(shadowOverflowCount, 1u);
    if (volumeOpen && volumeInstance == 8u)
        RT_DIAG_ADD(productionPaneStackFailureCount, 1u);
    return clamp(transmittance * vec3(0.08), vec3(0.0), vec3(1.0));
}

#include "rt_regional_water_bounds.generated.glsl"

bool shadowSegmentIntersectsBounds(vec3 origin, vec3 direction,
                                   float maxDistance,
                                   vec3 boundsMin, vec3 boundsMax)
{
    // Do not clamp a near-parallel direction: at regional distances that can
    // incorrectly exclude a real crossing and make opaque water cast shadows.
    bvec3 parallel = lessThan(abs(direction), vec3(1e-20));
    bvec3 outside = notEqual(clamp(origin, boundsMin, boundsMax), origin);
    if (any(notEqual(uvec3(parallel) * uvec3(outside), uvec3(0u)))) return false;
    vec3 reciprocal = 1.0 / mix(direction, vec3(1.0), parallel);
    vec3 a = (boundsMin - origin) * reciprocal;
    vec3 b = (boundsMax - origin) * reciprocal;
    vec3 nearPlane = mix(min(a, b), vec3(-1e30), parallel);
    vec3 farPlane = mix(max(a, b), vec3(1e30), parallel);
    float first = max(max(nearPlane.x, nearPlane.y), max(nearPlane.z, 0.0));
    float last = min(min(farPlane.x, farPlane.y), min(farPlane.z, maxDistance));
    return last >= first && maxDistance > 0.0;
}

bool shadowSegmentCrossesTransparentWorld(vec3 origin, vec3 direction,
                                          float maxDistance)
{
    // Procedural world geometry currently shares one BLAS geometry and is
    // therefore marked opaque at build time. These conservative world-space
    // bounds cover every clear roof pane, catchment/runoff sheet, and the full
    // tunable waterfall envelope. Only segments that can touch those surfaces
    // need NoOpaque candidate filtering; elsewhere Vulkan can commit opaque
    // stone/metal in hardware and expose only imported dielectric geometry.
    if (rtWaterContactRipple.surfaceMetadata.x > 0u)
    {
        if (shadowSegmentIntersectsBounds(origin, direction, maxDistance,
            chapterRegionalWaterBoundsMin[0] - vec3(0.01), chapterRegionalWaterBoundsMax[0] + vec3(0.01))) return true;
        if (shadowSegmentIntersectsBounds(origin, direction, maxDistance,
            chapterRegionalWaterBoundsMin[1] - vec3(0.01), chapterRegionalWaterBoundsMax[1] + vec3(0.01))) return true;
        if (shadowSegmentIntersectsBounds(origin, direction, maxDistance,
            chapterRegionalWaterBoundsMin[2] - vec3(0.01), chapterRegionalWaterBoundsMax[2] + vec3(0.01))) return true;
    }
    return shadowSegmentIntersectsBounds(
               origin, direction, maxDistance,
               vec3(-0.80, 1.27, -5.30), vec3(0.70, 1.40, -3.30)) ||
           shadowSegmentIntersectsBounds(
               origin, direction, maxDistance,
               vec3(-5.45, -1.02, -16.90), vec3(-1.75, 2.60, -13.50));
}

// Collect real intersections on one finite light segment, then consume them
// nearest-first: Vulkan candidate visitation order is not distance order.
// Closed-medium absorption uses measured entry/exit (or finite endpoint)
// distances, never the authored thickness. This remains a straight visibility
// segment, not a refractive caustic solver; primary transport owns refraction.
// Scratch storage and crossing/volume limits remain quality-specialised.
#if HORDE_GENERIC_TRANSMISSION_VARIANT
vec3 boundedShadowTransmittanceMask(vec3 origin, vec3 direction,
                                    float maxDistance, uint mask)
{
#if defined(HORDE_RT_VARIANT_QUALITY)
    const int interfaceBudget = kRtVariantShadowInterfaceBudget;
    const int volumeBudget = kRtVariantShadowVolumeBudget;
#else
    int interfaceBudget = controls.waterQuality >= 1.5
        ? kHighShadowInterfaces : kMobileShadowInterfaces;
    int volumeBudget = controls.waterQuality >= 1.5
        ? kHighShadowVolumes : kMobileShadowVolumes;
#endif
    if (maxDistance <= 0.000001)
        return vec3(1.0);
    int interfaceCount = 0;
    bool overflow = false;
    bool productionPaneOverflow = false;
    float interfaceDistances[HORDE_RT_SHADOW_INTERFACE_CEILING];
    // instance, material, entering/thin flags, primitive (stable tie break).
    uvec4 interfaceMetadata[HORDE_RT_SHADOW_INTERFACE_CEILING];

    rayQueryEXT query;
    uint shadowFlags = shadowSegmentCrossesTransparentWorld(
        origin, direction, maxDistance) ? gl_RayFlagsNoOpaqueEXT : 0u;
    rayQueryInitializeEXT(query, topLevelAS, shadowFlags, mask,
                          origin, 0.000001, direction, maxDistance);
    while (rayQueryProceedEXT(query))
    {
        if (rayQueryGetIntersectionTypeEXT(query, false) !=
            gl_RayQueryCandidateIntersectionTriangleEXT)
            continue;

        uint instance = uint(
            rayQueryGetIntersectionInstanceCustomIndexEXT(query, false));
        int primitive = rayQueryGetIntersectionPrimitiveIndexEXT(query, false);
        bool transparentWorldPane = int(instance) == kWaterfallInstance;
        if (instance == 0u)
        {
            int material = int(worldSurfaces.codes[primitive] & 0xffu);
            transparentWorldPane = material == kMaterialClearGlass ||
                                   material == kMaterialWater;
        }
        if (transparentWorldPane)
            continue;

        bool materialTransmits = false;
        uint materialIndex = 0u;
        RtMaterialGpu material;
        RtInstanceMetadata instanceMetadata = rtInstances.values[instance];
        if ((instanceMetadata.flags & kRtInstanceFlagStaticPbr) != 0u)
        {
            uint geometryIndex =
                rayQueryGetIntersectionGeometryIndexEXT(query, false);
            if (geometryIndex < instanceMetadata.primitiveCount)
            {
                RtPrimitiveMetadata primitiveMetadata = rtPrimitives.values[
                    instanceMetadata.primitiveBase + geometryIndex];
                materialIndex = primitiveMetadata.materialIndex;
                material = rtMaterials.values[primitiveMetadata.materialIndex];
                float transmission = clamp(
                    material.metallicRoughnessOcclusionTransmission.w,
                    0.0, 1.0);
                float metallic = clamp(
                    material.metallicRoughnessOcclusionTransmission.x,
                    0.0, 1.0);
                materialTransmits =
                    (material.materialFlags.x &
                     kRtMaterialFlagTransmission) != 0u &&
                    transmission > 0.001 && metallic <= 0.5;
            }
        }

        if (!materialTransmits)
        {
            rayQueryConfirmIntersectionEXT(query);
            continue;
        }

        float distance = rayQueryGetIntersectionTEXT(query, false);
        uint flags = (rayQueryGetIntersectionFrontFaceEXT(query, false) ? 1u : 0u) |
            ((material.materialFlags.x & kRtMaterialFlagThinWall) != 0u ? 2u : 0u);
        // A watertight shared edge can expose coincident triangle candidates.
        // Merge only an exactly identical oriented boundary of the same medium;
        // no epsilon may erase a distinct micrometre-scale crossing.
        bool duplicate = false;
        for (int index = 0; index < interfaceCount; ++index)
        {
            uvec4 prior = interfaceMetadata[index];
            duplicate = duplicate || (interfaceDistances[index] == distance &&
                prior.x == instance && prior.y == materialIndex && prior.z == flags);
        }
        if (duplicate) continue;
        if (interfaceCount >= interfaceBudget)
        {
            overflow = true;
            productionPaneOverflow = productionPaneOverflow || instance == 8u;
            continue;
        }
        interfaceDistances[interfaceCount] = distance;
        interfaceMetadata[interfaceCount] =
            uvec4(instance, materialIndex, flags, uint(primitive));
        ++interfaceCount;
    }

    if (rayQueryGetIntersectionTypeEXT(query, true) !=
        gl_RayQueryCommittedIntersectionNoneEXT)
        return vec3(0.0);
    if (overflow)
    {
        RT_DIAG_ADD(shadowOverflowCount, 1u);
        if (productionPaneOverflow)
            RT_DIAG_ADD(productionPaneStackFailureCount,
                1u);
        // This is an invalid bounded path, not permission to invent 8% light.
        return vec3(0.0);
    }

    vec3 transmittance = vec3(1.0);
    uvec2 volumeIdentity[HORDE_RT_SHADOW_VOLUME_CAPACITY];
    float volumeEntryDistances[HORDE_RT_SHADOW_VOLUME_CAPACITY];
    vec4 volumeAttenuation[HORDE_RT_SHADOW_VOLUME_CAPACITY];
    int volumeDepth = 0;
    bool observedClosedVolumeEntry = false;
    for (int crossing = 0; crossing < HORDE_RT_SHADOW_INTERFACE_CEILING; ++crossing)
    {
        if (crossing >= interfaceCount) break;
        int nearest = -1;
        for (int index = 0; index < interfaceCount; ++index)
        {
            if (interfaceDistances[index] < 0.0) continue;
            bool choose = nearest < 0;
            if (!choose)
            {
                uvec4 next = interfaceMetadata[index];
                uvec4 previous = interfaceMetadata[nearest];
                // At exactly coincident distances close before opening another
                // volume. Stable identity makes this independent of BVH order.
                bool tieFirst = next.z < previous.z ||
                    (next.z == previous.z && (next.x < previous.x ||
                    (next.x == previous.x && (next.y < previous.y ||
                    (next.y == previous.y && next.w < previous.w)))));
                choose = interfaceDistances[index] < interfaceDistances[nearest] ||
                    (interfaceDistances[index] == interfaceDistances[nearest] && tieFirst);
            }
            if (choose) nearest = index;
        }
        if (nearest < 0) break;
        float distance = interfaceDistances[nearest];
        interfaceDistances[nearest] = -1.0;
        uvec4 boundary = interfaceMetadata[nearest];
        RtMaterialGpu material = rtMaterials.values[boundary.y];
        transmittance *= clamp(
            material.metallicRoughnessOcclusionTransmission.w, 0.0, 1.0);
        if ((boundary.z & 2u) != 0u)
        {
            // A thin sheet has no volume path length; use its authored RGB tint.
            transmittance *= clamp(material.baseColorFactor.rgb, vec3(0.0), vec3(1.0));
            continue;
        }
        if ((boundary.z & 1u) != 0u)
        {
            if (volumeDepth >= volumeBudget)
            {
                RT_DIAG_ADD(shadowOverflowCount, 1u);
                if (boundary.x == 8u)
                    RT_DIAG_ADD(productionPaneStackFailureCount, 1u);
                return vec3(0.0);
            }
            observedClosedVolumeEntry = true;
            volumeIdentity[volumeDepth] = boundary.xy;
            volumeEntryDistances[volumeDepth] = distance;
            volumeAttenuation[volumeDepth] = vec4(
                clamp(material.attenuationColor.rgb, vec3(0.0), vec3(1.0)),
                material.iorThicknessAttenuationDistance.z);
            ++volumeDepth;
        }
        else if (volumeDepth == 0 && !observedClosedVolumeEntry)
        {
            transmittance *= dielectricBeerLambert(material.attenuationColor.rgb,
                distance, material.iorThicknessAttenuationDistance.z);
            RT_DIAG_ADD(shadowImplicitOriginExitCount, 1u);
        }
        else if (volumeDepth == 0 ||
                 any(notEqual(volumeIdentity[volumeDepth - 1], boundary.xy)))
        {
            RT_DIAG_ADD(unclosedVolumeCount, 1u);
            RT_DIAG_ADD(shadowUnclosedVolumeCount, 1u);
            RT_DIAG_ADD(shadowMismatchedExitCount, 1u);
            if (volumeDepth == 0)
                RT_DIAG_ADD(shadowMismatchEmptyCount, 1u);
            if (boundary.x == 8u || (volumeDepth > 0 &&
                volumeIdentity[volumeDepth - 1].x == 8u))
                RT_DIAG_ADD(productionPaneStackFailureCount, 1u);
            return vec3(0.0);
        }
        else
        {
            --volumeDepth;
            vec4 attenuation = volumeAttenuation[volumeDepth];
            transmittance *= dielectricBeerLambert(attenuation.rgb,
                max(distance - volumeEntryDistances[volumeDepth], 0.0), attenuation.a);
        }
    }
    if (volumeDepth > 0)
    {
        RT_DIAG_ADD(shadowFiniteEndpointVolumeCount, uint(volumeDepth));
        for (int volume = 0; volume < volumeDepth; ++volume)
        {
            vec4 attenuation = volumeAttenuation[volume];
            transmittance *= dielectricBeerLambert(attenuation.rgb,
                max(maxDistance - volumeEntryDistances[volume], 0.0), attenuation.a);
        }
    }
    return clamp(transmittance, vec3(0.0), vec3(1.0));
}
#endif

float visibilityMask(vec3 origin, vec3 direction, float maxDistance, uint mask)
{
    rayQueryEXT query;
    rayQueryInitializeEXT(query, topLevelAS, gl_RayFlagsNoOpaqueEXT, mask,
                          origin, 0.0015, direction, max(maxDistance, 0.004));
    while (rayQueryProceedEXT(query))
    {
        if (rayQueryGetIntersectionTypeEXT(query, false) !=
            gl_RayQueryCandidateIntersectionTriangleEXT)
            continue;
        int instance = int(rayQueryGetIntersectionInstanceCustomIndexEXT(query, false));
        int primitive = rayQueryGetIntersectionPrimitiveIndexEXT(query, false);
        bool transparentWorldPane = instance == kWaterfallInstance;
        if (instance == 0)
        {
            int material = int(worldSurfaces.codes[primitive] & 0xffu);
            transparentWorldPane = material == kMaterialClearGlass ||
                                   material == kMaterialWater;
        }
        if (!transparentWorldPane) rayQueryConfirmIntersectionEXT(query);
    }
    return rayQueryGetIntersectionTypeEXT(query, true) ==
        gl_RayQueryCommittedIntersectionNoneEXT ? 1.0 : 0.0;
}

vec3 sceneShadowTransmittanceMask(vec3 origin, vec3 direction,
                                  float maxDistance, uint mask)
{
#if HORDE_GENERIC_TRANSMISSION_VARIANT
    return boundedShadowTransmittanceMask(
        origin, direction, maxDistance, mask);
#else
    return vec3(visibilityMask(origin, direction, maxDistance, mask));
#endif
}

vec3 offsetRayOrigin(HitInfo h, vec3 direction)
{
    bool genericTransmissionActive = genericTransmissionEnabled();
    if (genericTransmissionActive)
    {
        return advanceDielectricRayOrigin(
            h.position, h.geometricNormal, direction,
            dielectricRayEpsilon(h.position, h.t));
    }
    float side = dot(h.geometricNormal, direction) >= 0.0 ? 1.0 : -1.0;
    return h.position + h.geometricNormal * side * 0.004;
}

float visibility(vec3 origin, vec3 direction, float maxDistance)
{
    // Held prop meshes stay excluded from their own direct-light estimate. The
    // world uses bit 0x01 and the separate player body uses bit 0x04. Visibility
    // is a world-space property: never change the caster set based on screen Y,
    // because the same water or stone receiver must keep its shadow when the
    // camera, placement, or reflected/refracted view changes.
    // Instance 16 is reflection-only for primary rays, but participates here so
    // the player's head casts real shadows. Instance 17 is the moving roof slab.
    return visibilityMask(origin, direction, maxDistance, 0x35u);
}

float transparentVisibility(vec3 origin, vec3 direction, float maxDistance)
{
    vec3 transmittance = sceneShadowTransmittanceMask(
        origin, direction, maxDistance, 0x35u);
    return dot(transmittance, vec3(0.2126, 0.7152, 0.0722));
}

const int kShadowSampleCapacity = 4;
// A single low-frequency irradiance sample represents a broad solid angle.
// Test world and roof geometry without resolving nearby player silhouettes.
const uint kDiffuseIrradianceMask = 0x21u;

mat4 transparentTransmittanceBatch(vec3 origins[kShadowSampleCapacity],
                                   vec3 directions[kShadowSampleCapacity],
                                   float distances[kShadowSampleCapacity],
                                   bvec4 enabled, uint fourthMask)
{
    // glslang inlines every rayQuery helper into raygen. Keeping the four
    // direct-light samples in one bounded loop preserves the exact queries
    // while avoiding separately expanded copies of the material traversal.
    mat4 result = mat4(0.0);
    for (int shadowSample = 0; shadowSample < kShadowSampleCapacity; ++shadowSample)
    {
        if (!enabled[shadowSample]) continue;
        uint mask = mix(0x35u, fourthMask, shadowSample == 3);
        result[shadowSample] = vec4(sceneShadowTransmittanceMask(
            origins[shadowSample], directions[shadowSample],
            distances[shadowSample], mask), 1.0);
    }
    return result;
}

void activeLocalLight(out vec3 position, out vec3 color, out float strength);
// Independent Graphics policy; these bounds never alter transparent traversal,
// mist, reflection or bounce budgets. Secondary receivers always retain one ray.
int primaryLocalShadowSamples()
{
#if defined(HORDE_RT_VARIANT_QUALITY) && HORDE_RT_VARIANT_QUALITY == HORDE_RT_QUALITY_HIGH
    return clamp(int(rtQualityControls.value.controls.y), 1, 4);
#else
    return clamp(int(rtQualityControls.value.controls.y), 1, 2);
#endif
}
int primarySkyShadowSamples()
{
    return clamp(int(rtQualityControls.value.controls.z), 1, 2);
}
bool highMaxAreaShadows()
{
    return primaryLocalShadowSamples() == 4;
}
int areaShadowSampleIndex()
{
    return highMaxAreaShadows()
        ? 0 : int((HORDE_RT_PIXEL_ID.x + HORDE_RT_PIXEL_ID.y) & 1u);
}
vec3 areaShadowOffset(int index)
{
    // Current and Higher retain their authored offsets and spatial alternation.
    // The retired centre-sample Lower path is deliberately absent.
    const vec3 offsets[4] = vec3[4](vec3(-0.075, 0.03, -0.045),
        vec3(0.070, 0.10, 0.060), vec3(-0.075, 0.10, 0.060),
        vec3(0.070, 0.03, -0.045));
    return offsets[clamp(index, 0, 3)];
}
vec3 areaLightTransmittance(HitInfo h, vec3 lightPosition, bool primaryReceiver)
{
    int samples = primaryReceiver ? primaryLocalShadowSamples() : 1;
    int first = samples > 1 ? 0 : areaShadowSampleIndex();
    vec3 result = vec3(0.0);
    for (int sampleNumber = 0; sampleNumber < 4; ++sampleNumber)
    {
        if (sampleNumber >= samples) break;
        vec3 vector = lightPosition + areaShadowOffset(samples > 1 ? sampleNumber : first) - h.position;
        float distance = length(vector);
        vec3 direction = vector / max(distance, 0.001);
        result += sceneShadowTransmittanceMask(offsetRayOrigin(h, direction),
            direction, distance - 0.02, 0x35u);
    }
    return result / float(samples);
}

vec3 fireEmitterDirectLighting(HitInfo h, vec3 rayDirection, bool primaryReceiver,
                               bool allowAnalyticSpecular);

vec3 bounceSample(HitInfo h, vec3 incoming, bool lightAwareMirror)
{
    if (!h.hit)
    {
        // A single bounce may see the sky, but it must not turn the torch's indirect light blue.
        return skyColor(incoming) * 0.22;
    }
    if (h.emissive > 0.0)
    {
        return h.base * h.emissive;
    }
    if (h.material == kMaterialWater)
    {
        // Water secondary hits deliberately stop here. Primary water shading
        // owns its one reflection and one transmission query, so this keeps
        // water-on-water paths bounded and deterministic on the phone.
        return skyColor(incoming) * 0.18 + h.base * 0.35;
    }
    if (!lightAwareMirror)
    {
        return h.base * h.occlusion * (0.11 + 0.16 * max(dot(h.normal, kMoonDirection), 0.0));
    }

    // A mirror bounce must share the scene's current darkness. The former
    // constant moon term made reflected characters look studio-lit even after
    // the lantern had gone out. Use only a very low ambient floor plus the same
    // currently active local emitter, with one bounded visibility query.
    vec3 localLightPosition;
    vec3 localLightColor;
    float localLightStrength;
    activeLocalLight(localLightPosition, localLightColor, localLightStrength);

    vec3 toLight = localLightPosition - h.position;
    float lightDistance = length(toLight);
    vec3 lightDirection = toLight / max(lightDistance, 0.001);
    bool genericTransmissionActive = genericTransmissionEnabled();
    // Passage/staff lights may be absent while the held fire emitter remains
    // active. Do not launch a second shadow ray toward the zero placeholder;
    // the emitter query below still supplies the physically coherent coloured
    // light for the reflected hit.
    vec3 lightTransmittance = localLightStrength > 0.001
        ? sceneShadowTransmittanceMask(
            offsetRayOrigin(h, lightDirection), lightDirection,
            lightDistance - 0.02, 0x35u)
        : vec3(0.0);
    float lightVisibility = lightTransmittance.x;
    float diffuse = max(dot(h.normal, lightDirection), 0.0);
    float attenuation = 1.0 / (1.0 + lightDistance * lightDistance * 0.58);
    vec3 authoredDirect;
    if (!genericTransmissionActive)
    {
        authoredDirect = h.base *
            (0.008 * h.occlusion + localLightColor * diffuse * attenuation * lightVisibility *
             localLightStrength * 2.25);
    }
    else
    {
        authoredDirect = h.base *
            (0.008 * h.occlusion + localLightColor * lightTransmittance * diffuse * attenuation *
             localLightStrength * 2.25);
    }
    return authoredDirect + fireEmitterDirectLighting(h, incoming, false, false);
}

void activeLocalLight(out vec3 position, out vec3 color, out float strength)
{
    position = vec3(0.0);
    color = vec3(0.0);
    strength = 0.0;
    if (controls.guidanceLightStrength > 0.001)
    {
        position = vec3(controls.staffX, controls.staffY, controls.staffZ);
        color = tunedLightColor(vec3(1.0, 0.48, 0.12), kLightPassage);
        strength = controls.guidanceLightStrength;
        return;
    }
    if (controls.cameraX <= -8.5 && controls.cameraX >= -28.5 &&
        controls.cameraZ >= -16.8 && controls.cameraZ <= -13.6)
    {
        float bayX = controls.cameraX > -13.5 ? -11.0 :
                     (controls.cameraX > -18.5 ? -16.0 :
                     (controls.cameraX > -23.5 ? -21.0 : -26.0));
        position = vec3(bayX, 0.67, -13.98);
        vec3 authoredColor = bayX > -13.5 ? vec3(1.0, 0.42, 0.06) :
                             (bayX > -18.5 ? vec3(0.055, 0.22, 1.0) :
                             (bayX > -23.5 ? vec3(1.0, 0.045, 0.018) :
                                             vec3(0.16, 0.78, 0.22)));
        color = tunedLightColor(authoredColor, kLightPassage);
        strength = 1.0;
    }
    if (controls.enemyKind > 0.5 && controls.staffLightStrength > 0.001)
    {
        position = vec3(controls.staffX, controls.staffY, controls.staffZ);
        color = tunedLightColor(vec3(0.58, 0.10, 1.0), kLightStaff);
        strength = controls.staffLightStrength;
    }
}

vec3 fireEmitterDirectLighting(HitInfo h, vec3 rayDirection, bool primaryReceiver,
                               bool allowAnalyticSpecular)
{
    float reflective = max(h.metallic, h.reflectivity);
    bool genericTransmissionActive = genericTransmissionEnabled();
    vec3 result = vec3(0.0);
    for (uint emitterIndex = 0u; emitterIndex < kRtActiveFireEmitterCapacity;
         ++emitterIndex)
    {
        RtFireEmitterGpu emitter = rtFireEmitters.values[emitterIndex];
        float strength = emitter.lightPositionStrength.w;
        if (emitter.identity.x == 0u || strength <= 0.001) continue;

        vec3 lightPosition = emitter.lightPositionStrength.xyz;
        vec3 lightColor = tunedLightColor(emitter.colourIntensity.rgb, kLightTorch);
        vec3 toLight = lightPosition - h.position;
        float lightDistance = length(toLight);
        vec3 lightDirection = toLight / max(lightDistance, 0.001);
        float attenuation = 1.0 / (1.0 + lightDistance * lightDistance * 0.58);
        float diffuse = max(dot(h.normal, lightDirection), 0.0);
        float specular = allowAnalyticSpecular
            ? pow(max(dot(reflect(-lightDirection, h.normal),
                          -rayDirection), 0.0),
                  mix(34.0, 5.0, reflective))
            : 0.0;
        // A shadow ray cannot affect a mathematically zero lighting term.
        // Rejecting that work before traversal is exact (not a visibility
        // approximation) and matters for the three orthogonal corridor faces.
        if (diffuse <= 0.0 && specular <= 0.0)
            continue;
        vec3 lightTransmittance = areaLightTransmittance(h, lightPosition, primaryReceiver);
        float lightVisibility = lightTransmittance.x;
        if (!genericTransmissionActive)
        {
            result += h.base * lightColor * diffuse * attenuation * lightVisibility *
                      strength * 2.65;
        }
        else
        {
            result += h.base * lightColor * lightTransmittance * diffuse * attenuation *
                      strength * 2.65;
        }
        if (allowAnalyticSpecular)
        {
            if (!genericTransmissionActive)
            {
                result += lightColor * specular * attenuation * lightVisibility *
                          strength * (0.12 + reflective * 1.04);
            }
            else
            {
                result += lightColor * lightTransmittance * specular * attenuation *
                          strength * (0.12 + reflective * 1.04);
            }
        }
    }
    return result;
}

bool activeSkyLight(vec3 surfacePosition, int sampleIndex, out vec3 direction,
                    out float distance, out vec3 radiance, out float gain)
{
    bool inSkylightChamber = surfacePosition.x >= -8.5 && surfacePosition.x <= -2.5 &&
                             surfacePosition.z >= -18.0 && surfacePosition.z <= -12.4;
    bool inFinaleChamber = surfacePosition.x >= -36.9 && surfacePosition.x <= -30.5 &&
                           surfacePosition.z >= -18.4 && surfacePosition.z <= -12.0;
    if (inFinaleChamber && controls.finaleSkylightOpen > 0.001)
    {
        vec3 target = sampleIndex == 0 ? vec3(-34.35, 2.76, -16.02) : vec3(-33.05, 2.76, -14.38);
        vec3 toSky = target - surfacePosition;
        distance = length(toSky);
        direction = toSky / max(distance, 0.001);
        gain = smoothstep(0.0, 0.88, controls.finaleSkylightOpen);
        radiance = tunedLightColor(mix(vec3(0.38, 0.52, 0.76), vec3(1.12, 0.54, 0.23),
            smoothstep(0.0, 1.0, controls.finaleDawnReveal)), kLightSkylight);
        return false;
    }
    float day = villageDaylight();
    // Keep the moon on the ground through first light. By sunrise the dome
    // already illuminates receivers with an open view of the sky.
    bool sunlight = day > 0.70;
    vec3 moonColor = inSkylightChamber ? vec3(0.28, 0.44, 0.72) : vec3(0.26, 0.34, 0.48);
    distance = sunlight ? 1200.0 : 18.0;
    direction = sunlight ? morningSunDirection(day) : kMoonDirection;
    gain = sunlight ? smoothstep(0.70, 1.0, day) : 1.0 - smoothstep(0.22, 0.70, day);
    radiance = tunedLightColor(sunlight ? mix(vec3(2.3, 0.65, 0.22), vec3(2.8, 2.39, 1.85), day)
                                        : moonColor, kLightSkylight);
    return true;
}

vec3 shadeOpaqueDirect(HitInfo h, vec3 rayDirection, bool primaryReceiver,
                       bool allowAnalyticFireSpecular, vec3 skyProbeDirection, out vec3 diffuseSkyVisibility,
                       out float localVisibility, out float skyVisibility,
                       out float skyDiffuse, out vec3 localColor,
                       out float localStrength)
{
    bool dualVisibility = primaryReceiver && primaryLocalShadowSamples() > 1;
    bool dualSkyVisibility = primaryReceiver && primarySkyShadowSamples() > 1;
    vec3 localPosition;
    activeLocalLight(localPosition, localColor, localStrength);
    vec3 localVector = localPosition - h.position;
    float localDistance = length(localVector);
    vec3 localDirection = localVector / max(localDistance, 0.001);
    int sampleIndex = areaShadowSampleIndex();
    vec3 sampleVector = localPosition + areaShadowOffset(sampleIndex) - h.position;
    float sampleDistance = length(sampleVector);
    vec3 sampleDirection = sampleVector / max(sampleDistance, 0.001);
    bool genericTransmissionActive = genericTransmissionEnabled();
    vec3 localTransmittance = vec3(0.0);
    vec3 skyTransmittance = vec3(0.0);
    vec3 skyDirection;
    float skyDistance;
    vec3 skyRadiance;
    float skyGain;
    vec3 otherDirection = sampleDirection;
    float otherDistance = sampleDistance;
    if (dualVisibility && localStrength > 0.001)
    {
        vec3 otherVector = localPosition + areaShadowOffset(1 - sampleIndex) - h.position;
        otherDistance = length(otherVector);
        otherDirection = otherVector / max(otherDistance, 0.001);
    }
    bool directional = activeSkyLight(h.position, sampleIndex, skyDirection, skyDistance,
                                      skyRadiance, skyGain);
    // Outside the finale aperture the two direct sky samples share a direction.
    // Use the fourth visibility lane for the sky dome when diffuse transport needs it.
    bool probeSky = directional && skyProbeDirection.y > 0.0;
    dualSkyVisibility = dualSkyVisibility && !probeSky;
    vec3 otherSkyDirection = probeSky ? skyProbeDirection : skyDirection;
    float otherSkyDistance = probeSky ? 1200.0 : skyDistance;
    float otherSkyGain = skyGain;
    if (dualSkyVisibility)
    {
        vec3 otherSkyRadiance;
        activeSkyLight(h.position, 1 - sampleIndex, otherSkyDirection,
                       otherSkyDistance, otherSkyRadiance, otherSkyGain);
        skyRadiance = 0.5 * (skyRadiance + otherSkyRadiance);
    }
    float reflective = max(h.metallic, h.reflectivity);
    float localDiffuse = max(dot(h.normal, localDirection), 0.0);
    float localSpecular = pow(max(dot(reflect(-localDirection, h.normal),
                                      -rayDirection), 0.0),
                              mix(34.0, 5.0, reflective));
    float localAttenuation = 1.0 / (1.0 + localDistance * localDistance * 0.58);
    skyDiffuse = max(dot(h.normal, skyDirection), 0.0);
    vec3 skyHalf = normalize(skyDirection - rayDirection);
    float skySpecular = pow(max(dot(h.normal, skyHalf), 0.0),
                            mix(12.0, 96.0, reflective));
    bool localContributes = localStrength > 0.001 &&
        (localDiffuse > 0.0 || localSpecular > 0.0);
    bool skyContributes = (skyGain > 0.0 || otherSkyGain > 0.0) &&
        (skyDiffuse > 0.0 || skySpecular > 0.0);
    vec3 visibilityOrigins[kShadowSampleCapacity] = vec3[kShadowSampleCapacity](
        offsetRayOrigin(h, sampleDirection), offsetRayOrigin(h, otherDirection),
        offsetRayOrigin(h, skyDirection), offsetRayOrigin(h, otherSkyDirection));
    vec3 visibilityDirections[kShadowSampleCapacity] = vec3[kShadowSampleCapacity](
        sampleDirection, otherDirection, skyDirection, otherSkyDirection);
    float visibilityDistances[kShadowSampleCapacity] = float[kShadowSampleCapacity](
        sampleDistance - 0.02, otherDistance - 0.02,
        skyDistance - 0.02, otherSkyDistance - 0.02);
    mat4 transmittanceSamples = transparentTransmittanceBatch(
        visibilityOrigins, visibilityDirections, visibilityDistances,
        bvec4(localContributes,
              dualVisibility && localContributes,
              skyContributes, probeSky || (dualSkyVisibility && skyContributes)),
        mix(0x35u, kDiffuseIrradianceMask, probeSky));
    localTransmittance = dualVisibility
        ? 0.5 * (transmittanceSamples[0].xyz + transmittanceSamples[1].xyz)
        : transmittanceSamples[0].xyz;
    skyTransmittance = dualSkyVisibility
        ? 0.5 * (transmittanceSamples[2].xyz * skyGain +
                 transmittanceSamples[3].xyz * otherSkyGain)
        : transmittanceSamples[2].xyz * skyGain;
#if defined(HORDE_RT_VARIANT_QUALITY) && HORDE_RT_VARIANT_QUALITY == HORDE_RT_QUALITY_HIGH
    if (dualVisibility && highMaxAreaShadows() && localContributes)
    {
        const vec3 extraOffsets[2] = vec3[2](vec3(-0.075, 0.10, 0.060),
                                            vec3(0.070, 0.03, -0.045));
        localTransmittance *= 0.5;
        for (int areaSample = 0; areaSample < 2; ++areaSample)
        {
            vec3 areaVector = localPosition + extraOffsets[areaSample] - h.position;
            float areaDistance = length(areaVector);
            vec3 areaDirection = areaVector / max(areaDistance, 0.001);
            localTransmittance += 0.25 * sceneShadowTransmittanceMask(
                offsetRayOrigin(h, areaDirection), areaDirection,
                areaDistance - 0.02, 0x35u);
        }
    }
#endif
    localVisibility = !genericTransmissionActive
        ? localTransmittance.x
        : dot(localTransmittance, vec3(0.2126, 0.7152, 0.0722));
    skyVisibility = !genericTransmissionActive
        ? skyTransmittance.x
        : dot(skyTransmittance, vec3(0.2126, 0.7152, 0.0722));
    diffuseSkyVisibility = probeSky
        ? mix(vec3(skyVisibility), transmittanceSamples[3].xyz, smoothstep(0.0, 0.25, villageDaylight()))
        : vec3(skyVisibility);

    float skyFresnel = pow(1.0 - max(dot(h.normal, -rayDirection), 0.0), 5.0);
    vec3 cold = tunedLightColor(vec3(0.15, 0.20, 0.28), kLightSkylight);

    // glTF AO describes unresolved ambient occlusion, not direct-light shadowing.
    // Local/moon/fire and RT-tested bounce visibility remain authoritative.
    vec3 color = h.base * h.occlusion * vec3(0.025, 0.028, 0.032);
    color += fireEmitterDirectLighting(
        h, rayDirection, primaryReceiver, allowAnalyticFireSpecular);
    if (!genericTransmissionActive)
    {
        color += h.base * localColor * localDiffuse * localAttenuation * localVisibility
            * localStrength * 2.65;
        color += localColor * localSpecular * localAttenuation * localVisibility
            * localStrength * (0.12 + reflective * 1.04);
        color += h.base * cold * skyDiffuse * skyVisibility * 0.10;
        color += h.base * skyRadiance * skyDiffuse * skyVisibility * 0.86;
        color += skyRadiance * skySpecular * skyVisibility
            * mix(0.025, 0.44, reflective) * (0.45 + 0.55 * skyFresnel);
    }
    else
    {
        color += h.base * localColor * localTransmittance * localDiffuse * localAttenuation
            * localStrength * 2.65;
        color += localColor * localTransmittance * localSpecular * localAttenuation
            * localStrength * (0.12 + reflective * 1.04);
        color += h.base * cold * skyTransmittance * skyDiffuse * 0.10;
        color += h.base * skyRadiance * skyTransmittance * skyDiffuse * 0.86;
        color += skyRadiance * skyTransmittance * skySpecular
            * mix(0.025, 0.44, reflective) * (0.45 + 0.55 * skyFresnel);
    }
    return color;
}

vec3 shadeOpaqueSecondary(HitInfo h, vec3 incoming)
{
    // This is the terminal radiance evaluation for a reflected water ray. It
    // shares the ordinary material and active-light BRDF plus real shadow rays,
    // but never traces another reflection, refraction or indirect bounce.
    if (!h.hit)
    {
        return skyColor(incoming);
    }
    if (h.emissive > 0.0)
    {
        return h.base * h.emissive;
    }
    if (h.material == kMaterialWater)
    {
        return skyColor(reflect(incoming, h.geometricNormal)) * 0.06 + vec3(0.008);
    }
    float localVisibility;
    float skyVisibility;
    float skyDiffuse;
    vec3 localColor;
    float localStrength;
    vec3 unusedDiffuseSky;
    vec3 color = shadeOpaqueDirect(h, incoming, false, false, vec3(0.0), unusedDiffuseSky, localVisibility,
                                   skyVisibility, skyDiffuse, localColor,
                                   localStrength);
    float fog = 1.0 - exp(-h.t * h.t * 0.012 * controls.fogDensityScale);
    vec3 fogColor = tunedLightColor(
        mix(vec3(0.028, 0.034, 0.046), vec3(0.052, 0.064, 0.086),
            skyVisibility * skyDiffuse * 0.55),
        kLightSkylight);
    color = mix(color, fogColor, fog);
    // Match primary receivers: do not add unoccluded local-emitter colour
    // after the shared visibility-tested surface lighting and fog.
    return color;
}

vec3 shadeTerminalOpaqueEmissive(HitInfo h, vec3 incoming)
{
    // Generic terminal path: opaque/emissive lighting is evaluated once and
    // may cast visibility rays, but it never owns another glossy transport ray.
    return shadeOpaqueSecondary(h, incoming);
}

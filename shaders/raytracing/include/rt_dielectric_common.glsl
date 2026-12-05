vec3 shadeBoundedDielectric(HitInfo firstHit, vec3 rayDirection);
vec3 shadeProductionBoundedDielectric(HitInfo firstHit, vec3 rayDirection);

float dielectricSchlick(float incidentCosine, float incidentIor, float transmittedIor)
{
    float etaI = clamp(incidentIor, 1.0, 4.0);
    float etaT = clamp(transmittedIor, 1.0, 4.0);
    float ratio = (etaI - etaT) / max(etaI + etaT, 0.000001);
    float r0 = ratio * ratio;
    return r0 + (1.0 - r0) * pow(1.0 - clamp(incidentCosine, 0.0, 1.0), 5.0);
}

float dielectricEffectiveFresnel(float incidentCosine, float incidentIor,
                                  float transmittedIor, float roughness)
{
    float smoothFresnel = dielectricSchlick(
        incidentCosine, incidentIor, transmittedIor);
    float normalFresnel = dielectricSchlick(
        1.0, incidentIor, transmittedIor);
    float clampedRoughness = clamp(roughness, 0.0, 1.0);
    float roughnessBlend = clampedRoughness * clampedRoughness * 0.25;
    return clamp(mix(smoothFresnel, normalFresnel, roughnessBlend), 0.0, 1.0);
}

float dielectricRayEpsilon(vec3 position, float interfaceDistance)
{
    float maximumCoordinate = max(max(abs(position.x), abs(position.y)),
                                  max(abs(position.z), 1.0));
    return clamp(max(0.00002,
                     max(maximumCoordinate * 0.000002,
                         abs(interfaceDistance) * 0.0000001)),
                 0.00002, 0.00025);
}

const float kDielectricRayMinimumDistance = 0.000001;

vec3 dielectricSpawnPoint(HitInfo hit)
{
#if HORDE_GENERIC_TRANSMISSION_VARIANT
    if (hit.dielectricSpawnGuarded) return hit.dielectricSpawnPosition;
#endif
    return hit.position;
}

float dielectricQueryMinimum(HitInfo hit)
{
#if HORDE_GENERIC_TRANSMISSION_VARIANT
    // A proven source-face-separated spawn must not discard a valid tiny exit.
    if (hit.dielectricSpawnGuarded) return 0.0;
#endif
    return kDielectricRayMinimumDistance;
}

float dielectricSpawnEpsilon(HitInfo hit, float interfaceDistance)
{
    float epsilon = dielectricRayEpsilon(hit.position, interfaceDistance);
#if HORDE_GENERIC_TRANSMISSION_VARIANT
    if (hit.dielectricSpawnGuarded) return max(epsilon, hit.dielectricSpawnMinimumNormalBias);
#endif
    return epsilon;
}

vec3 advanceDielectricRayOrigin(vec3 position, vec3 geometricNormal,
                                vec3 direction, float epsilon)
{
    float side = dot(geometricNormal, direction) >= 0.0 ? 1.0 : -1.0;
    // Do not advance tangentially past a nearby side exit at a pane corner.
    // The normal offset supplies source-face separation; traversal tMin is
    // independently small so that it cannot discard that valid short exit.
    return position + geometricNormal * side * epsilon;
}

vec3 dielectricBeerLambert(vec3 attenuationColor, float pathLength,
                           float attenuationDistance)
{
    if (attenuationDistance <= 0.0 || isinf(attenuationDistance))
    {
        return vec3(1.0);
    }
    float distanceRatio = max(pathLength, 0.0) / max(attenuationDistance, 0.000001);
    return pow(clamp(attenuationColor, vec3(0.0), vec3(1.0)), vec3(distanceRatio));
}

vec3 shadeThinWater(HitInfo h, vec3 rayDirection)
{
    int waterProfile = -1;
    if ((rtInstances.values[h.instance].flags & kRtInstanceFlagStaticPbr) == 0u)
        waterProfile = waterProfileIndex(worldSurfaces.codes[uint(h.primitive) + rtInstances.values[h.instance].primitiveBase]);
    bool regionalWater = waterProfile >= 0;
    h.normal = waterSurfaceNormal(h.position, h.geometricNormal, waterProfile);
    vec3 baseNormal = waterBaseNormal(h.position, h.geometricNormal);
    vec3 geometricNormal = dot(baseNormal, -rayDirection) < 0.0
        ? -baseNormal : baseNormal;
    vec3 surfaceNormal = dot(h.normal, -rayDirection) < 0.0 ? -h.normal : h.normal;

    const float waterIor = 1.333;
    const float inverseWaterIor = 0.7501875;
    bool runoff = abs(geometricNormal.y) > 0.65;

    // Air -> water at the real primary interface.
    vec3 insideDirection = rayDirection;
    vec3 transmissionDirection = rayDirection;
    vec3 exitSurfaceNormal = surfaceNormal;
    vec3 exitPoint = h.position;
    float waterPathLength = 0.0;
    bool transmissionAvailable = true;
    if (controls.waterQuality >= 0.5)
    {
        insideDirection = refract(rayDirection, surfaceNormal, inverseWaterIor);
        if (dot(insideDirection, insideDirection) < 0.25)
        {
            insideDirection = rayDirection;
        }

        if (regionalWater)
        {
            // A lake/river has one real top interface. Continue inside it to
            // the actual RT riverbed; never invent a six-millimetre back face.
            transmissionDirection = insideDirection;
        }
        else if (runoff)
        {
            // The catchment and runnel are a six-millimetre parallel film.
            waterPathLength = 0.006 /
                max(-dot(insideDirection, geometricNormal), 0.18);
            exitPoint += insideDirection * waterPathLength;
            exitSurfaceNormal = waterSurfaceNormal(
                exitPoint + vec3(-0.08, 0.0, 0.012), geometricNormal, -1);
        }
        else
        {
            // The falling streams are closed tapered ellipses. Solve the actual
            // far interface instead of treating the front facet as a short slab;
            // that old mismatch collapsed the refracted view into a dark column.
            vec3 exitOutwardNormal = geometricNormal;
            if (waterStreamExit(h.position, insideDirection, exitPoint,
                                exitOutwardNormal, waterPathLength))
            {
                exitSurfaceNormal = waterSurfaceNormal(
                    exitPoint + vec3(0.0, -0.08, 0.0), exitOutwardNormal, -1);
            }
            else
            {
                // Degenerate near-grazing rays keep a bounded thin-sheet
                // approximation instead of producing NaNs or an unbounded path.
                waterPathLength = 0.010 /
                    max(-dot(insideDirection, geometricNormal), 0.18);
                exitPoint += insideDirection * waterPathLength;
                exitSurfaceNormal = surfaceNormal;
            }
        }
        if (!regionalWater)
        {
            if (dot(exitSurfaceNormal, -insideDirection) < 0.0)
                exitSurfaceNormal = -exitSurfaceNormal;
            transmissionDirection = refract(insideDirection, exitSurfaceNormal, waterIor);
            if (dot(transmissionDirection, transmissionDirection) < 0.25)
            {
                // Total internal reflection has no transmitted path.
                transmissionAvailable = false;
            }
        }
    }
    vec3 transmitted = vec3(0.0);
    float receiverDepth = 12.0;
    bool bedHit = false;
    if (transmissionAvailable)
    {
        HitInfo transmittedHit = traceScene(exitPoint + transmissionDirection * 0.004,
                                             transmissionDirection, 12.0, 0x23u,
                                             0.002, true, false);
        if (regionalWater)
        {
            waterPathLength = transmittedHit.hit ? min(transmittedHit.t, 12.0) : 12.0;
            receiverDepth = waterPathLength * max(-dot(transmissionDirection, geometricNormal), 0.0);
            bedHit = transmittedHit.hit;
        }
        // The bed-hit distance already includes travel inside regional water;
        // the thin-film path starts its query after a separate exit distance.
        transmittedHit.t += h.t + waterPathLength * float(!regionalWater);
        transmitted = shadeOpaqueSecondary(transmittedHit, transmissionDirection);
        transmitted *= exp(-vec3(0.060, 0.018, 0.008) * waterPathLength);
    }
    if (controls.waterQuality < 0.5)
    {
        return transmitted;
    }

    vec3 reflectionDirection = reflect(rayDirection, surfaceNormal);
    vec3 reflected = skyColor(reflectionDirection);
    bool fireRayReflectionOwned = controls.waterQuality >= 1.5;
    if (fireRayReflectionOwned)
    {
        HitInfo reflectedHit = traceScene(h.position + geometricNormal * 0.006,
                                          reflectionDirection, 12.0, 0x37u,
                                          0.002, false, false);
#ifdef HORDE_RT_DLSS_GUIDES
        recordReconstructionReflection(h, reflectedHit);
#endif
        float reflectedLocalDistance = reflectedHit.hit ? reflectedHit.t : 12.0;
        reflectedHit.t += h.t;
        reflected = shadeOpaqueSecondary(reflectedHit, reflectionDirection);
        vec4 reflectedFire = integrateFireEmitters(
            h.position + geometricNormal * 0.006,
            reflectionDirection,
            min(reflectedLocalDistance, 12.0),
            true);
        reflected = reflected * reflectedFire.a + reflectedFire.rgb;
    }

    float viewCosine = clamp(dot(surfaceNormal, -rayDirection), 0.0, 1.0);
    float fresnel = transmissionAvailable
        ? 0.0204 + 0.9796 * pow(1.0 - viewCosine, 5.0) : 1.0;
    vec3 localPosition;
    vec3 localColor;
    float localStrength;
    activeLocalLight(localPosition, localColor, localStrength);
    vec3 toLocal = localPosition - h.position;
    float localDistanceSquared = max(dot(toLocal, toLocal), 0.001);
    float localDistance = sqrt(localDistanceSquared);
    vec3 localDirection = toLocal / localDistance;
    vec3 localHalf = normalize(localDirection - rayDirection);
    float localHighlight = pow(max(dot(surfaceNormal, localHalf), 0.0), 72.0);
    // The six-millimetre catchment/runoff film is roughened by impact ripples
    // and moving cobbles underneath it. Give only that horizontal water a broad
    // view-dependent local-light lobe so Mobile's analytic reflection does not turn
    // the pool and drain runnel black at approach angles. This remains an
    // interface reflection, now shadowed by the same world/player geometry as
    // every ordinary direct-light sample.
    float runoffLocalHighlight = runoff && !regionalWater
        ? pow(max(dot(surfaceNormal, localHalf), 0.0), 14.0) : 0.0;
    bool genericTransmissionActive = genericTransmissionEnabled();
    vec3 localInterfaceTransmittance = localStrength > 0.001
        ? (primaryLocalShadowSamples() > 1
            ? areaLightTransmittance(h, localPosition, true)
            : sceneShadowTransmittanceMask(offsetRayOrigin(h, localDirection),
                                  localDirection, localDistance - 0.02, 0x35u))
        : vec3(0.0);
    int skySample = areaShadowSampleIndex();
    vec3 skyDirection;
    float skyDistance;
    vec3 skyRadiance;
    float skyGain;
    activeSkyLight(h.position, skySample, skyDirection, skyDistance,
                   skyRadiance, skyGain);
    vec3 skyInterfaceTransmittance = sceneShadowTransmittanceMask(
        offsetRayOrigin(h, skyDirection), skyDirection,
        skyDistance - 0.02, 0x35u) * skyGain;
    if (primarySkyShadowSamples() > 1)
    {
        vec3 secondDirection;
        float secondDistance;
        vec3 secondRadiance;
        float secondGain;
        activeSkyLight(h.position, 1 - skySample, secondDirection, secondDistance,
                       secondRadiance, secondGain);
        skyInterfaceTransmittance = 0.5 * (skyInterfaceTransmittance +
            sceneShadowTransmittanceMask(offsetRayOrigin(h, secondDirection), secondDirection,
                secondDistance - 0.02, 0x35u) * secondGain);
        skyRadiance = 0.5 * (skyRadiance + secondRadiance);
    }
    float localInterfaceVisibility = localInterfaceTransmittance.x;
    float skyInterfaceVisibility = skyInterfaceTransmittance.x;
    float skyHighlight = pow(max(dot(surfaceNormal,
        normalize(skyDirection - rayDirection)), 0.0), 96.0);
    vec3 interfaceLight = !genericTransmissionActive
        ? localColor * (localHighlight * 3.2 + runoffLocalHighlight * 1.15)
            * localStrength * localInterfaceVisibility
            / (1.0 + localDistanceSquared * 0.58)
        : localColor * localInterfaceTransmittance
            * (localHighlight * 3.2 + runoffLocalHighlight * 1.15)
            * localStrength / (1.0 + localDistanceSquared * 0.58);
    float surfaceTurbulence = clamp(length(surfaceNormal - exitSurfaceNormal) * 5.0, 0.0, 1.0);
    // Entrained micro-bubbles are what make a real falling stream visible at
    // near-normal incidence. Keep this single-scattering term low and confined
    // to actual water geometry; the background remains dominant and refracted.
    float breakup = clamp(0.56
        + sin(h.position.y * 7.3 - controls.time * 5.1) * 0.27
        + sin(h.position.y * 13.7 + h.position.z * 17.0
              - controls.time * 8.4) * 0.17, 0.0, 1.0);
    float entrainedAir = regionalWater ? 0.0 : runoff ? 0.004
        : 0.010 + pow(breakup, 3.0) * 0.028 + surfaceTurbulence * 0.010;
    // Clear water has no opaque-surface fire diffuse lobe. Only its existing
    // entrained-air fraction scatters direct fire light; keep the specular lobe
    // and ordinary opaque lighting on transmitted/reflected scenery unchanged.
    h.base = vec3(entrainedAir);
    interfaceLight += fireEmitterDirectLighting(
        h, rayDirection, true, !fireRayReflectionOwned);
    // The legacy path returns replicated scalar visibility; the generic path
    // returns RGB transmittance. Both use the same interface expression.
    interfaceLight += skyRadiance * skyInterfaceTransmittance * skyHighlight * 0.10;
    if (!regionalWater && runoff && h.position.x > -2.88)
    {
        float impactDistance = length(h.position.xz - vec2(-2.32, -15.26));
        float impactCrest = pow(0.5 + 0.5 * sin(
            impactDistance * 31.0 - controls.time * 6.2), 8.0)
            * (1.0 - smoothstep(0.07, 0.68, impactDistance));
        float impactCore = 1.0 - smoothstep(0.04, 0.22, impactDistance);
        vec3 impactLight = !genericTransmissionActive
            ? skyRadiance * skyInterfaceVisibility * 0.44
                + localColor * localStrength * localInterfaceVisibility * 0.24
            : skyRadiance * skyInterfaceTransmittance * 0.44
                + localColor * localInterfaceTransmittance * localStrength * 0.24;
        interfaceLight += impactLight * (impactCrest * 0.12 + impactCore * 0.045);
    }
    vec3 surfaceRadiance = mix(transmitted, reflected, fresnel) + interfaceLight;
    vec3 scatteringRadiance = !genericTransmissionActive
        ? skyRadiance * skyInterfaceVisibility * 0.38
            + localColor * localStrength * localInterfaceVisibility * 0.18
        : skyRadiance * skyInterfaceTransmittance * 0.38
            + localColor * localInterfaceTransmittance * localStrength * 0.18;
    if (regionalWater)
    {
        vec4 coordinate;
        vec3 alongGradient, bankGradient;
        waterProfileCoordinates(waterProfile, h.position, coordinate, alongGradient, bankGradient);
        float phase = coordinate.x - coordinate.z * controls.time;
        float bank = coordinate.w > 0.5 ? smoothstep(3.7, 4.8, abs(coordinate.y)) : 1.0;
        // Foam only where an actual opaque receiver is shallow. It moves with
        // the channel phase, scatters existing visible lights, and adds no ray.
        float shallow = bedHit ? 1.0 - smoothstep(0.04, 0.30, receiverDepth) : 0.0;
        float breakup = smoothstep(0.25, 0.72,
            sin(phase * 2.1 + coordinate.y * 4.3) * sin(phase * 3.71 - coordinate.y * 2.8));
        float foam = shallow * mix(0.015, 0.12, bank) * breakup;
        return mix(surfaceRadiance, scatteringRadiance, foam);
    }
    return mix(surfaceRadiance, scatteringRadiance, entrainedAir);
}

vec3 shadeOpaquePrimary(HitInfo h, vec3 rayDirection)
{
    bool leanWorkload = controls.workloadPreset < 0.5;
    bool maxWorkload = controls.workloadPreset >= 1.5;
    float reflective = max(h.metallic, h.reflectivity);
    bool wantsPlayerReflection = reflective > 0.38 ||
        (h.instance == 0 && h.material == kMaterialWetCobble && puddleMask(h.position) > 0.05);
    bool fireRayReflectionOwned = !leanWorkload && wantsPlayerReflection;
    bool diffuseTransport = rtHeldLight.value.playerTransform.w > 0.5;
    vec3 skySample = normalize(vec3(h.geometricNormal.x, 1.0, h.geometricNormal.z));
    bool needsSkyProbe = diffuseTransport && !leanWorkload && !wantsPlayerReflection &&
                         villageDaylight() > 0.0 && h.geometricNormal.y > -1.0;
    vec3 diffuseSkyVisibility;
    float localVisibility;
    float skyVisibility;
    float skyDiffuse;
    vec3 localLightColor;
    float localLightStrength;
    vec3 color = shadeOpaqueDirect(h, rayDirection, true, !fireRayReflectionOwned,
                                   needsSkyProbe ? skySample : vec3(0.0), diffuseSkyVisibility,
                                   localVisibility, skyVisibility, skyDiffuse,
                                   localLightColor, localLightStrength);
    // Keep the one RT bounce deterministic. The previous time-varying hemisphere sample was the main source of shimmer.
    vec3 bounce = vec3(0.0);
    bool ambientVisibility = rtHeldLight.value.playerTransform.z > 0.5;
    if (!leanWorkload && (wantsPlayerReflection || ambientVisibility || diffuseTransport))
    {
        // The sky is a broad source. Probe nearby surfaces towards the
        // ground-facing half of the diffuse lobe to collect local colour bleed.
        // Coplanar receivers share their basis as the camera and player move.
        vec3 bounceDirection = wantsPlayerReflection ? reflect(rayDirection, h.normal) :
            normalize(h.geometricNormal - vec3(0.0,0.55,0.0));
        uint bounceMask = mix(kDiffuseIrradianceMask, 0x37u, wantsPlayerReflection);
        HitInfo bounceHit = traceScene(offsetRayOrigin(h, bounceDirection), bounceDirection,
                                       wantsPlayerReflection ? 12.0 : 4.0, bounceMask, 0.002, false, false);
        if (wantsPlayerReflection)
        {
#ifdef HORDE_RT_DLSS_GUIDES
            recordReconstructionReflection(h, bounceHit);
#endif
            bounce = bounceSample(bounceHit, bounceDirection, true);
        }
        else
        {
            // This is the same closest hardware intersection for both effects.
            // Local occlusion only attenuates the unresolved ambient term.
            if (ambientVisibility && bounceHit.hit)
                color -= h.base*h.occlusion*vec3(0.025,0.028,0.032)*(1.0-smoothstep(0.03,1.25,bounceHit.t));
            if (diffuseTransport)
            {
                // For a uniform upper sky this is its cosine-weighted share of
                // the receiver hemisphere. Daylight tests the sampled sky
                // direction independently of shadows cast by the rising sun.
                float skyFraction=0.5+0.5*h.geometricNormal.y;
                vec3 incident=environmentRadiance(skySample,false)*diffuseSkyVisibility*skyFraction;
                if (bounceHit.hit)
                {
                    // A finite patch subtends progressively less solid angle.
                    // One remote triangle cannot stand in for an entire hemisphere.
                    // Fade to zero at the query boundary to keep the cutoff continuous.
                    float distanceSquared=bounceHit.t*bounceHit.t;
                    float patchWeight=0.64/(0.64+distanceSquared) *
                        (1.0-smoothstep(2.0,4.0,bounceHit.t));
                    incident=mix(incident,shadeOpaqueSecondary(bounceHit,bounceDirection),patchWeight);
                }
                color += h.base*(1.0-h.metallic)*h.occlusion*incident;
            }
        }
        if (wantsPlayerReflection)
        {
            vec4 reflectedFire = integrateFireEmitters(
                offsetRayOrigin(h, bounceDirection), bounceDirection,
                min(bounceHit.hit ? bounceHit.t : 12.0, 12.0), true);
            bounce = bounce * reflectedFire.a + reflectedFire.rgb;
        }
    }

    color += h.base * bounce * (0.10 + reflective * 0.16);
    float reflectionGain = h.instance == 0 && h.material == kMaterialMirror ? 0.82 : 0.32;
    color += bounce * reflective * reflectionGain;

    if (h.instance == 0 && h.material == kMaterialWetCobble)
    {
        float puddle = puddleMask(h.position);
        color += localLightColor * puddle * localVisibility * localLightStrength * 0.28;
        color += bounce * puddle * 0.46;
    }

    float fog = 1.0 - exp(-h.t * h.t * 0.012 * controls.fogDensityScale);
    vec3 fogColor = tunedLightColor(
        mix(vec3(0.028, 0.034, 0.046), vec3(0.052, 0.064, 0.086),
            skyVisibility * skyDiffuse * 0.55),
        kLightSkylight);
    // At regional distances, the air seen in front of terrain converges
    // to the same directional night sky as an unobstructed primary ray.
    // Keep the existing haze through the mapped chapter and leave nearby
    // room, reflection and transmission rays on their existing paths.
    if (h.t > 800.0 && fog > 0.0)
    {
        fogColor = mix(fogColor, skyColor(rayDirection),
                       smoothstep(800.0, 2400.0, h.t));
    }
    color = mix(color, fogColor, fog);
    // Local-emitter surface radiance is already visibility-tested above.
    // A camera-distance colour floor here would light even a fully occluded
    // receiver; it is not a participating-medium integration.
    return color;
}

vec3 shadePrimary(HitInfo h, vec3 rayDirection)
{
    if (!h.hit)
    {
        vec3 nightSky = skyColor(rayDirection);
        bool cameraInFinale = controls.cameraX >= -36.9 && controls.cameraX <= -30.5 &&
                              controls.cameraZ >= -18.4 && controls.cameraZ <= -12.0;
        float dawn = cameraInFinale ? smoothstep(0.0, 1.0, controls.finaleDawnReveal) : 0.0;
        vec3 dawnSky = tunedLightColor(
            mix(vec3(0.34, 0.14, 0.09), vec3(1.05, 0.52, 0.22),
                smoothstep(-0.12, 0.52, rayDirection.y)),
            kLightSkylight);
        return mix(nightSky, dawnSky, dawn);
    }
    if (h.emissive > 0.0)
    {
        return h.base * h.emissive;
    }

    if (genericTransmissionEnabled() && h.transmission > 0.001 &&
        (h.materialFlags & kRtMaterialFlagTransmission) != 0u)
    {
        return shadeProductionBoundedDielectric(h, rayDirection);
    }

    bool isThinGlass = h.instance == 0 && h.material == kMaterialClearGlass;
    if (isThinGlass)
    {
        // This showcase pane is intentionally modelled as thin transmission: the
        // outgoing direction remains parallel, while an RT query supplies what is
        // genuinely behind the glass. Schlick Fresnel adds a readable reflection
        // without pretending this single surface is a thick dielectric volume.
        HitInfo transmittedHit = traceScene(h.position + rayDirection * 0.012,
                                            rayDirection, 10000.0, 0x23u,
                                            0.002, false, false);
        vec3 transmitted = transmittedHit.hit
            ? bounceSample(transmittedHit, rayDirection, false) : skyColor(rayDirection);
        vec3 tint = vec3(0.82, 0.94, 1.0);
        float viewCosine = clamp(dot(h.geometricNormal, -rayDirection), 0.0, 1.0);
        float fresnel = 0.04 + 0.96 * pow(1.0 - viewCosine, 5.0);
        vec3 reflected = skyColor(reflect(rayDirection, h.geometricNormal));
        float transmission = 0.88;
        return mix(transmitted * tint * transmission, reflected, fresnel);
    }

    bool isThinWater = h.material == kMaterialWater;
    if (isThinWater)
    {
        return shadeThinWater(h, rayDirection);
    }

    return shadeOpaquePrimary(h, rayDirection);
}

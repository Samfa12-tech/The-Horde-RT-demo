// Windows opt-in: ray generation owns an iterative radiance path. All scene
// intersections and light visibility use the gameplay acceleration structures.
const float kPathPi = 3.14159265359;
const int kPathSamples = 2;
const int kPathSurfaceLimit = 8;
const int kPathMediumLimit = 4;
const uint kPathWorldMask = 0x37u;

float pathMax(vec3 v)
{
    return max(v.x, max(v.y, v.z));
}

float pathRandom(inout uint state)
{
    state = state * 747796405u + 2891336453u;
    uint bits = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
    return float(((bits >> 22u) ^ bits) >> 8u) * (1.0 / 16777216.0);
}

vec2 pathRandomPair(inout uint state)
{
    float x = pathRandom(state);
    return vec2(x, pathRandom(state));
}

mat3 pathBasis(vec3 n)
{
    vec3 tangent = normalize(cross(abs(n.z) < 0.99 ? vec3(0, 0, 1) : vec3(1, 0, 0), n));
    return mat3(tangent, cross(n, tangent), n);
}

struct PathBsdf
{
    mat3 basis;
    vec3 view;
    vec3 diffuse;
    vec3 f0;
    float alpha;
    float glossyProbability;
};

PathBsdf makePathBsdf(HitInfo hit, vec3 n, vec3 view)
{
    PathBsdf bsdf;
    bsdf.basis = pathBasis(n);
    bsdf.view = transpose(bsdf.basis) * view;
    vec3 base = clamp(hit.base, 0.0, 0.99);
    float metallic = clamp(hit.metallic, 0.0, 1.0);
    bsdf.diffuse = base * (1.0 - metallic);
    float dielectricF0 = hit.material < 100 ? clamp(hit.reflectivity * 0.25, 0.04, 0.20) : 0.04;
    bsdf.f0 = mix(vec3(dielectricF0), base, metallic);
    float roughness = hit.material < 100 && hit.roughness == 1.0
        ? mix(0.9, 0.18, clamp(hit.reflectivity, 0.0, 1.0)) : hit.roughness;
    bsdf.alpha = max(roughness * roughness, 0.025);
    bsdf.glossyProbability = clamp(pathMax(bsdf.f0) /
        max(pathMax(bsdf.f0) + pathMax(bsdf.diffuse), 0.001), 0.12, 0.94);
    return bsdf;
}

float pathGgxMasking(float cosine, float alphaSquared)
{
    return 2.0 * cosine / max(cosine +
        sqrt(alphaSquared + (1.0 - alphaSquared) * cosine * cosine), 0.000001);
}

// BRDF times the outgoing cosine and the density of its actual mixture sampler.
vec3 evaluatePathBsdf(PathBsdf bsdf, vec3 worldDirection, out float pdf)
{
    vec3 l = transpose(bsdf.basis) * worldDirection;
    pdf = 0.0;
    if (l.z <= 0.0 || bsdf.view.z <= 0.0) return vec3(0.0);
    vec3 h = normalize(bsdf.view + l);
    float vDotH = clamp(dot(bsdf.view, h), 0.0, 1.0);
    vec3 fresnel = mix(bsdf.f0, vec3(1.0), pow(1.0 - vDotH, 5.0));
    float alphaSquared = bsdf.alpha * bsdf.alpha;
    float d = 1.0 + (alphaSquared - 1.0) * h.z * h.z;
    float distribution = alphaSquared / (kPathPi * d * d);
    float gView = pathGgxMasking(bsdf.view.z, alphaSquared);
    float gLight = pathGgxMasking(l.z, alphaSquared);
    float glossyPdf = distribution * gView / (4.0 * max(bsdf.view.z, 0.000001));
    float diffusePdf = l.z / kPathPi;
    pdf = mix(diffusePdf, glossyPdf, bsdf.glossyProbability);
    return (vec3(1.0) - fresnel) * bsdf.diffuse * diffusePdf +
           fresnel * glossyPdf * gLight;
}

vec3 samplePathBsdf(PathBsdf bsdf, inout uint rng)
{
    float lobe = pathRandom(rng);
    vec2 u = pathRandomPair(rng);
    float angle = 2.0 * kPathPi * u.y;
    vec2 disc = sqrt(u.x) * vec2(cos(angle), sin(angle));
    if (lobe >= bsdf.glossyProbability)
        return bsdf.basis * vec3(disc, sqrt(max(0.0, 1.0 - dot(disc, disc))));

    // Sample the visible GGX normal distribution in stretched space. Its
    // reflected-direction density is the glossy term in evaluatePathBsdf.
    vec3 stretched = normalize(vec3(bsdf.alpha * bsdf.view.xy, bsdf.view.z));
    float lengthSquared = dot(stretched.xy, stretched.xy);
    vec3 t1 = lengthSquared > 0.0 ? vec3(-stretched.y, stretched.x, 0.0) *
        inversesqrt(lengthSquared) : vec3(1, 0, 0);
    vec3 t2 = cross(stretched, t1);
    disc.y = mix(sqrt(max(0.0, 1.0 - disc.x * disc.x)), disc.y, 0.5 * (1.0 + stretched.z));
    vec3 visible = t1 * disc.x + t2 * disc.y + stretched * sqrt(max(0.0, 1.0 - dot(disc, disc)));
    vec3 h = normalize(vec3(bsdf.alpha * visible.xy, max(0.0, visible.z)));
    return bsdf.basis * reflect(-bsdf.view, h);
}

struct PathLight
{
    vec3 position;
    vec3 power;
    float radius;
};

PathLight selectPathLight(vec3 receiver, inout uint rng)
{
    PathLight selected = PathLight(vec3(0.0), vec3(0.0), 0.0);
    float totalWeight = 0.0;
    float selectedWeight = 0.0;
    vec3 localPosition, localColor;
    float localStrength;
    activeLocalLight(localPosition, localColor, localStrength);
    // One weighted emitter sample represents the actual gameplay emitter
    // registry plus the authored guidance/staff light. It remains productive
    // when the registry only contains one visible or near emitter.
    for (uint i = 0u; i <= kRtActiveFireEmitterCapacity; ++i)
    {
        PathLight light = PathLight(localPosition, localColor * localStrength, 0.045);
        if (i < kRtActiveFireEmitterCapacity)
        {
            RtFireEmitterGpu emitter = rtFireEmitters.values[i];
            if (emitter.identity.x == 0u || emitter.lightPositionStrength.w <= 0.001) continue;
            light = PathLight(emitter.lightPositionStrength.xyz,
                tunedLightColor(emitter.colourIntensity.rgb, kLightTorch) * emitter.lightPositionStrength.w,
                clamp(emitter.shape.x, 0.035, 0.14));
        }
        vec3 delta = light.position - receiver;
        // A finite emitter near field keeps authored source strengths readable
        // at hand distance without singular point-source radiance.
        light.power *= (2.65 * kPathPi) / (1.0 + 0.58 * dot(delta, delta));
        float weight = pathMax(light.power);
        if (weight <= 0.0) continue;
        totalWeight += weight;
        if (pathRandom(rng) * totalWeight < weight)
        {
            selected = light;
            selectedWeight = weight;
        }
    }
    selected.power *= totalWeight / max(selectedWeight, 0.000001);
    return selected;
}

vec3 samplePathDirect(HitInfo hit, vec3 geometricNormal, PathBsdf bsdf, inout uint rng)
{
    vec3 skyDirection, skyPower;
    float skyDistance, skyGain;
    int apertureSample = pathRandom(rng) < 0.5 ? 0 : 1;
    activeSkyLight(hit.position, apertureSample, skyDirection, skyDistance, skyPower, skyGain);
    if (skyDistance >= 18.0)
    {
        vec2 u = pathRandomPair(rng);
        float angle = 2.0 * kPathPi * u.x;
        float radius = sqrt(u.y) * (skyDistance > 20.0 ? 0.012 : 0.025);
        skyDirection = pathBasis(skyDirection) * vec3(radius * cos(angle), radius * sin(angle),
            sqrt(1.0 - radius * radius));
        // Do not let a distant cave roof be bypassed by the baseline's local
        // moon-shadow budget. The directional emitter is beyond the scene.
        skyDistance = 10000.0;
    }
    PathLight local = selectPathLight(hit.position, rng);
    vec3 directionToLocal = local.position - hit.position;
    float localCenterDistance = length(directionToLocal);
    if (localCenterDistance > 0.024 && pathMax(local.power) > 0.0)
    {
        vec2 u = pathRandomPair(rng);
        float angle = 2.0 * kPathPi * u.x;
        directionToLocal += pathBasis(directionToLocal / localCenterDistance) *
            vec3(sqrt(u.y) * local.radius * vec2(cos(angle), sin(angle)), 0.0);
    }
    float localDistance = length(directionToLocal);
    vec3 radiance = vec3(0.0);
    for (int emitter = 0; emitter < 2; ++emitter)
    {
        vec3 direction = emitter == 0 ? skyDirection : directionToLocal / max(localDistance, 0.001);
        float distance = emitter == 0 ? skyDistance : localDistance;
        vec3 light = emitter == 0 ? skyPower * (skyGain * kPathPi) : local.power;
        if (distance <= 0.024 || pathMax(light) <= 0.0 || dot(geometricNormal, direction) <= 0.0) continue;
        float pdf;
        vec3 contribution = evaluatePathBsdf(bsdf, direction, pdf) * light;
        if (pathMax(contribution) <= 0.0) continue;
        radiance += contribution * sceneShadowTransmittanceMask(
            offsetRayOrigin(hit, direction), direction, distance - 0.02,
            emitter == 0 ? kPathWorldMask : 0x35u);
    }
    return radiance;
}

struct PathMedium
{
    int instance;
    int material;
    float ior;
    float attenuationDistance;
    vec3 attenuationColor;
};

float pathInterfaceFresnel(float cosineIn, float cosineOut, float etaIn, float etaOut)
{
    float sIn = etaIn * cosineIn;
    float sOut = etaOut * cosineOut;
    float pIn = etaOut * cosineIn;
    float pOut = etaIn * cosineOut;
    float s = (sIn - sOut) / max(sIn + sOut, 0.000001);
    float p = (pIn - pOut) / max(pIn + pOut, 0.000001);
    return clamp(0.5 * (s * s + p * p), 0.0, 1.0);
}

vec3 pathMiss(vec3 direction, bool seeSourceDiscs)
{
    vec3 sky = environmentRadiance(direction, seeSourceDiscs);
    bool finale = controls.cameraX >= -36.9 && controls.cameraX <= -30.5 &&
                  controls.cameraZ >= -18.4 && controls.cameraZ <= -12.0;
    vec3 dawn = tunedLightColor(mix(vec3(0.34, 0.14, 0.09), vec3(1.05, 0.52, 0.22),
        smoothstep(-0.12, 0.52, direction.y)), kLightSkylight);
    return mix(sky, dawn, finale ? smoothstep(0.0, 1.0, controls.finaleDawnReveal) : 0.0);
}

vec3 integratePath(vec3 origin, vec3 direction, uint primaryMask, inout uint rng, out HitInfo firstHit)
{
    PathMedium media[kPathMediumLimit];
    int mediumDepth = 0;
    float minimum = 0.002;
    vec3 radiance = vec3(0.0);
    vec3 throughput = vec3(1.0);
    bool previousWasDelta = true;
    bool waterReceiverSegment = false;
    for (int depth = 0; depth < kPathSurfaceLimit; ++depth)
    {
        bool primary = depth == 0;
        HitInfo hit = traceScene(origin, direction, 10000.0, primary ? primaryMask : kPathWorldMask,
                                 minimum, controls.waterQuality < 0.5 || waterReceiverSegment, primary);
        if (primary) firstHit = hit;
        if (waterReceiverSegment)
        {
            throughput *= exp(-vec3(0.060, 0.018, 0.008) * min(hit.t, 12.0));
            waterReceiverSegment = false;
        }
        if (mediumDepth > 0)
        {
            PathMedium medium = media[mediumDepth - 1];
            if (!hit.hit) break; // Open stack/missed closed exit cannot see air.
            throughput *= dielectricBeerLambert(medium.attenuationColor, hit.t, medium.attenuationDistance);
        }
        if (previousWasDelta)
        {
            // Keep real emitter volumes visible along the camera, reflection
            // and transmission segments using their existing quality budget.
            vec4 fire = integrateFireEmitters(origin, direction, hit.t, !primary);
            radiance += throughput * fire.rgb;
            throughput *= fire.a;
        }
        if (!hit.hit)
        {
            // The small source discs are visible to camera/delta paths. At a
            // diffuse or rough bounce the separate directional estimator owns them.
            radiance += throughput * pathMiss(direction, previousWasDelta);
            break;
        }
        radiance += throughput * hit.pathEmission;
        if (hit.material == kMaterialFlame || (hit.material < 0 && pathMax(hit.pathEmission) > 0.0)) break;

        vec3 outward = hit.geometricNormal;
        vec3 geometric = dot(outward, direction) < 0.0 ? outward : -outward;
        vec3 shading = dot(hit.normal, geometric) < 0.0 ? -hit.normal : hit.normal;
        if (dot(shading, -direction) < 0.0001) shading = geometric;
        bool water = hit.material == kMaterialWater;
        bool legacyGlass = hit.instance == 0 && hit.material == kMaterialClearGlass;
        bool genericGlass = (hit.materialFlags & kRtMaterialFlagTransmission) != 0u;
        bool thin = water || legacyGlass || (hit.materialFlags & kRtMaterialFlagThinWall) != 0u;
        float glassWeight = water || legacyGlass ? 1.0 :
            (genericGlass ? hit.transmission * (1.0 - hit.metallic) : 0.0);
        bool mirror = hit.material == kMaterialMirror;
        float opaqueWeight = 1.0 - glassWeight;
        PathBsdf bsdf = makePathBsdf(hit, shading, -direction);
        if (!mirror && opaqueWeight > 0.0)
            radiance += throughput * opaqueWeight * samplePathDirect(hit, geometric, bsdf, rng);
        if (depth + 1 == kPathSurfaceLimit) break;

        vec3 nextDirection;
        vec3 nextPosition = dielectricSpawnPoint(hit);
        vec3 nextOutward = outward;
        if (mirror)
        {
            nextDirection = normalize(reflect(direction, geometric));
            // The dark authored albedo is the substrate, below the mirror's
            // separate high-reflectance coating.
            throughput *= clamp(hit.reflectivity, 0.0, 0.99);
            previousWasDelta = true;
        }
        else if (glassWeight > 0.0 && pathRandom(rng) < glassWeight)
        {
            int waterProfile = -1;
            if (water)
            {
                if ((rtInstances.values[hit.instance].flags & kRtInstanceFlagStaticPbr) == 0u)
                    waterProfile = waterProfileIndex(worldSurfaces.codes[uint(hit.primitive) +
                        rtInstances.values[hit.instance].primitiveBase]);
                shading = waterSurfaceNormal(hit.position, outward, waterProfile);
                if (dot(shading, geometric) < 0.0) shading = -shading;
                if (dot(shading, -direction) < 0.0001) shading = geometric;
            }
            vec3 interfaceNormal = water ? shading : geometric;
            bool entering = thin || hit.pathFrontFace;
            float materialIor = water ? 1.333 : (legacyGlass ? 1.5 : hit.ior);
            float etaIn = mediumDepth > 0 ? media[mediumDepth - 1].ior : 1.0;
            float etaOut = entering ? materialIor : (mediumDepth > 1 ? media[mediumDepth - 2].ior : 1.0);
            if (!entering && mediumDepth == 0) etaIn = materialIor;
            if (!entering && mediumDepth > 0 &&
                (media[mediumDepth - 1].instance != hit.instance || media[mediumDepth - 1].material != hit.material)) break;
            vec3 transmitted = refract(direction, interfaceNormal, etaIn / etaOut);
            float fresnel = dot(transmitted, transmitted) < 0.5 ? 1.0 :
                pathInterfaceFresnel(clamp(dot(-direction, interfaceNormal), 0.0, 1.0),
                    clamp(dot(-transmitted, interfaceNormal), 0.0, 1.0), etaIn, etaOut);
            vec3 waterExit = hit.position;
            vec3 waterExitNormal = geometric;
            vec3 waterExitDirection = transmitted;
            float waterLength = 0.0;
            if (thin && (!water || waterProfile < 0)) fresnel = 2.0 * fresnel / (1.0 + fresnel);
            if (water && waterProfile < 0 && fresnel < 1.0)
            {
                bool runoff = abs(geometric.y) > 0.65;
                bool streamExit = !runoff && waterStreamExit(hit.position, transmitted,
                    waterExit, waterExitNormal, waterLength);
                if (!streamExit)
                {
                    waterLength = (runoff ? 0.006 : 0.010) / max(-dot(transmitted, geometric), 0.18);
                    waterExit = hit.position + transmitted * waterLength;
                }
                vec3 exitInterface = waterSurfaceNormal(waterExit, waterExitNormal, -1);
                if (dot(exitInterface, -transmitted) < 0.0) exitInterface = -exitInterface;
                waterExitDirection = refract(transmitted, exitInterface, etaOut / etaIn);
                if (dot(waterExitDirection, waterExitDirection) < 0.5) fresnel = 1.0;
            }
            if (pathRandom(rng) < fresnel)
            {
                nextDirection = reflect(direction, interfaceNormal);
                if (dot(nextDirection, geometric) <= 0.0) nextDirection = reflect(direction, geometric);
            }
            else
            {
                if (water)
                {
                    nextDirection = waterExitDirection;
                    nextPosition = waterExit;
                    nextOutward = waterExitNormal;
                    waterReceiverSegment = waterProfile >= 0;
                    throughput *= exp(-vec3(0.060, 0.018, 0.008) * waterLength);
                }
                else if (thin)
                {
                    nextDirection = direction;
                    vec3 tint = legacyGlass ? vec3(0.82, 0.94, 1.0) : clamp(hit.base, 0.0, 1.0);
                    throughput *= tint * dielectricBeerLambert(hit.attenuationColor,
                        hit.thickness / max(abs(dot(transmitted, interfaceNormal)), 0.05), hit.attenuationDistance);
                }
                else
                {
                    nextDirection = transmitted;
                    throughput *= (etaIn * etaIn) / (etaOut * etaOut);
                    if (entering)
                    {
                        if (mediumDepth >= kPathMediumLimit) break;
                        media[mediumDepth++] = PathMedium(hit.instance, hit.material, materialIor,
                            hit.attenuationDistance, hit.attenuationColor);
                        throughput *= clamp(hit.base, 0.0, 1.0);
                    }
                    else if (mediumDepth > 0) --mediumDepth;
                }
            }
            previousWasDelta = true;
        }
        else
        {
            nextDirection = samplePathBsdf(bsdf, rng);
            if (dot(nextDirection, geometric) <= 0.0) break;
            float pdf;
            vec3 response = evaluatePathBsdf(bsdf, nextDirection, pdf);
            if (pdf <= 0.000001) break;
            throughput *= response / pdf;
            previousWasDelta = false;
        }
        if (any(isnan(throughput)) || any(isinf(throughput)) || pathMax(throughput) <= 0.0) break;
        if (depth >= 3)
        {
            // Continue low-throughput paths probabilistically. Remove the
            // temporary radiance eta scale when judging survival inside glass.
            float currentIor = mediumDepth > 0 ? media[mediumDepth - 1].ior : 1.0;
            float survive = clamp(pathMax(throughput) * currentIor * currentIor, 0.08, 0.95);
            if (pathRandom(rng) >= survive) break;
            throughput /= survive;
        }
        direction = normalize(nextDirection);
        origin = advanceDielectricRayOrigin(nextPosition, nextOutward, direction,
            dielectricSpawnEpsilon(hit, hit.t));
        minimum = dielectricQueryMinimum(hit);
    }
    return radiance;
}

vec3 integratePathFrame(vec3 origin, vec3 forward, vec3 right, vec3 up,
                        vec2 screen, vec2 footprint, uint primaryMask,
                        out HitInfo primary, out vec3 firstDirection)
{
    uvec2 pixel = HORDE_RT_PIXEL_ID.xy;
    uint seed = pixel.x * 12601891u ^ pixel.y * 34175653u ^ 0x9787d047u;
    // Antithetic sub-pixel locations and distinct transport streams. Seeds are
    // stable in a still frame, avoiding random flicker or stale moving geometry.
#ifdef HORDE_RT_RECON_GUIDES
    // Reconstruction guide inputs need one known camera sample position per
    // pixel. Until a temporal jitter sequence is supplied by the host, use
    // the pixel center for both radiance paths so the shared first hit and
    // linear color have an honest zero jitter offset.
    vec2 jitter = vec2(0.0);
#else
    vec2 jitter = (pathRandomPair(seed) - 0.5) * footprint;
#endif
    vec3 color = vec3(0.0);
    for (int sampleIndex = 0; sampleIndex < kPathSamples; ++sampleIndex)
    {
        uint rng = seed ^ (uint(sampleIndex + 1) * 0x9e3779b9u);
        vec2 view = screen + (sampleIndex == 0 ? jitter : -jitter);
        vec3 direction = normalize(forward * 1.22 + right * view.x + up * view.y);
        HitInfo firstHit;
        color += integratePath(origin, direction, primaryMask, rng, firstHit);
        if (sampleIndex == 0)
        {
            primary = firstHit;
            firstDirection = direction;
        }
    }
    return color / float(kPathSamples);
}

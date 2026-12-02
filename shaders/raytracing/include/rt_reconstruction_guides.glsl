#ifdef HORDE_RT_RECON_GUIDES
const float kReconstructionNear = 0.002;
const float kReconstructionFar = 10000.0;

// Forward presentation mapping, inverse of rt_frame's primary-ray mapping.
vec2 uprightToInputUv(vec2 uv, uint transform)
{
    if (transform >= 4u) uv.x = 1.0 - uv.x;
    uint rotation = transform & 3u;
    if (rotation == 1u) return vec2(1.0 - uv.y, uv.x);
    if (rotation == 2u) return vec2(1.0) - uv;
    if (rotation == 3u) return vec2(uv.y, 1.0 - uv.x);
    return uv;
}

vec2 projectReconstructionVector(vec3 delta, vec3 right, vec3 up,
    float viewZ, float aspect, uint transform)
{
    vec2 cameraXY = vec2(dot(delta, right), dot(delta, up));
    vec2 upright = 0.5 + 0.61 * cameraXY / (viewZ * vec2(aspect, -0.74));
    return uprightToInputUv(upright, transform) * vec2(HORDE_RT_PIXEL_EXTENT.xy);
}

void writeReconstructionGuides(HitInfo hit, vec3 color, vec3 direction,
    vec3 origin, vec3 forward, vec3 right, vec3 up, float aspect, uint transform,
    float reactive)
{
    ivec2 pixel = ivec2(HORDE_RT_PIXEL_ID.xy);
    vec3 viewVector = hit.hit ? hit.position - origin : direction;
    float viewZ = dot(viewVector, forward);
    float linearDepth = hit.hit ? clamp(viewZ, kReconstructionNear, kReconstructionFar) : kReconstructionFar;
    vec2 motion = vec2(0.0);
    float previousDepth = 0.0;
    bool valid = reconstructionFrame.jitterAndHistory.z > 0.5 && viewZ > 0.0;
    vec3 previousVector = direction; // Sky uses rotation-only reprojection.
    if (hit.hit && valid)
    {
        valid = hit.reconstructionPositionValid;
        previousVector = hit.reconstructionPreviousPosition - reconstructionFrame.previousOrigin.xyz;
    }
    if (valid)
    {
        float previousZ = dot(previousVector, reconstructionFrame.previousForward.xyz);
        valid = previousZ > (hit.hit ? kReconstructionNear : 0.0001);
        if (valid)
        {
            vec2 currentPixel = projectReconstructionVector(viewVector, right, up, viewZ, aspect, transform);
            vec2 previousPixel = projectReconstructionVector(previousVector, reconstructionFrame.previousRight.xyz,
                reconstructionFrame.previousUp.xyz, previousZ, aspect, transform);
            motion = previousPixel - currentPixel;
            // Saturating an out-of-range projection preserves out-of-bounds rejection.
            motion = clamp(motion, vec2(-65504.0), vec2(65504.0));
            previousDepth = hit.hit ? min(previousZ, kReconstructionFar) : kReconstructionFar;
        }
    }

    bool water = hit.material == kMaterialWater;
    float transmission = (water || hit.material == kMaterialClearGlass) ? 1.0 : hit.transmission;
    float surfaceReactivity = max(max(transmission * 0.78, clamp(hit.reflectivity, 0.0, 1.0) * 0.7),
        (hit.emissive > 0.0 || hit.material == kMaterialFlame) ? 1.0 : 0.0);
    float rejection = valid ? clamp(max(reactive, surfaceReactivity), 0.0, 1.0) : 1.0;
    imageStore(reconstructionHdrImage, pixel, vec4(clamp(color, vec3(0.0), vec3(65504.0)), 1.0));
    imageStore(reconstructionDepthImage, pixel, vec4(linearDepth));
    imageStore(reconstructionTemporalMotionImage, pixel, vec4(motion, rejection, previousDepth));
#ifdef HORDE_RT_DLSS_GUIDES
    float roughness = hit.hit ? clamp(hit.roughness, 0.0, 1.0) : 1.0;
    vec3 base = clamp(hit.base, vec3(0.0), vec3(1.0));
    float metallic = clamp(hit.metallic, 0.0, 1.0);
    bool mirror = hit.material == kMaterialMirror;
    vec3 diffuse = hit.hit && !mirror ? base * (1.0 - metallic) * (1.0 - transmission) : vec3(0.0);
    vec3 normal = hit.hit ? normalize(hit.normal) : vec3(0.0);
    if (water)
    {
        int profile = -1;
        if ((rtInstances.values[hit.instance].flags & kRtInstanceFlagStaticPbr) == 0u)
            profile = waterProfileIndex(worldSurfaces.codes[uint(hit.primitive) +
                rtInstances.values[hit.instance].primitiveBase]);
        normal = waterSurfaceNormal(hit.position, hit.geometricNormal, profile);
    }
    else if (transmission > 0.0 || mirror)
        normal = normalize(hit.geometricNormal);
    if (dot(normal, direction) > 0.0) normal = -normal;
    imageStore(reconstructionNormalImage, pixel, vec4(normal, roughness));
    imageStore(reconstructionAlbedoImage, pixel, vec4(diffuse, hit.hit ? 1.0 : 0.0));
    float ior = water ? 1.333 : (transmission > 0.0 ? max(hit.ior, 1.0) : 1.5);
    float f0 = (ior - 1.0) / (ior + 1.0);
    vec3 reflectance = mix(vec3(f0 * f0), base, metallic);
    float noV = clamp(abs(dot(normal, -direction)), 0.0, 1.0);
    // Schlick angular Fresnel with roughness-limited grazing reflectance.
    vec3 specular = mix(reflectance, max(vec3(1.0 - roughness), reflectance), pow(1.0 - noV, 5.0));
    if (mirror) specular = vec3(clamp(hit.reflectivity, 0.0, 1.0));
    if (!hit.hit) specular = vec3(0.0);
    float projectedDepth = (1.0 - kReconstructionNear / linearDepth) /
                           (1.0 - kReconstructionNear / kReconstructionFar);
    imageStore(reconstructionSpecularImage, pixel, vec4(specular, hit.hit ? 1.0 : 0.0));
    imageStore(reconstructionProjectedDepthImage, pixel, vec4(clamp(projectedDepth, 0.0, 1.0)));
    imageStore(reconstructionDlssMotionImage, pixel, vec4(valid ? motion : vec2(65504.0), 0.0, 0.0));
    imageStore(reconstructionSpecularHitDistanceImage, pixel, vec4(reconstructionSpecularHitDistance));
#endif
}
#endif

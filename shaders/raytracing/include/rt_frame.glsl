// One per-pixel implementation; launchers supply only stage and pixel builtins.
#include "rt_scene_abi.glsl"
#include "rt_diagnostics.glsl"
const float kCameraPlaneDistance = 1.22;
float cameraPixelSpread;
vec3 cameraForward;
#include "rt_lighting.glsl"
#include "rt_dielectric_common.glsl"
#include "rt_dielectric_transport.glsl"
#include "rt_atmosphere.glsl"
#include "rt_indoor_dust.glsl"
#ifdef HORDE_RT_RECON_GUIDES
#include "rt_reconstruction_guides.glsl"
#endif

#ifdef HORDE_RT_PATH_TRACE
vec3 integratePathFrame(vec3 origin, vec3 forward, vec3 right, vec3 up,
                        vec2 screen, uint primaryMask, out HitInfo primary,
                        out vec3 firstDirection, inout float reactive);
#endif

void main()
{
#ifdef HORDE_RT_COMPUTE_ENTRY
    // Rounded-up groups must not trace or write beyond the RT storage image.
    if (any(greaterThanEqual(HORDE_RT_PIXEL_ID.xy, uvec2(HORDE_RT_PIXEL_EXTENT.xy))))
    {
        return;
    }
#endif
#ifdef HORDE_RT_RECON_GUIDES
    vec2 samplePixel = vec2(HORDE_RT_PIXEL_ID.xy) + vec2(0.5) + reconstructionFrame.jitterAndHistory.xy;
    vec2 uv = samplePixel / vec2(HORDE_RT_PIXEL_EXTENT.xy);
    float reactive = clamp(controls.damageFlash, 0.0, 1.0);
#else
    vec2 uv = (vec2(HORDE_RT_PIXEL_ID.xy) + vec2(0.5)) / vec2(HORDE_RT_PIXEL_EXTENT.xy);
#endif
    uint outputMode = uint(controls.outputRedBlueSwap + 0.5);
    uint presentationTransform = (outputMode >> 1u) & 7u;
    uint rotation = presentationTransform & 3u;
    // Sample the upright view in the inverse of the surface's clockwise
    // mirror-then-rotate mapping; store to the original image pixel below.
    if (rotation == 1u) uv = vec2(uv.y, 1.0 - uv.x);
    else if (rotation == 2u) uv = vec2(1.0) - uv;
    else if (rotation == 3u) uv = vec2(1.0 - uv.y, uv.x);
    if (presentationTransform >= 4u) uv.x = 1.0 - uv.x;
    float aspect = float(HORDE_RT_PIXEL_EXTENT.x) / max(float(HORDE_RT_PIXEL_EXTENT.y), 1.0);
    if (rotation == 1u || rotation == 3u) aspect = 1.0 / aspect;
    float uprightHeight = float((rotation == 1u || rotation == 3u)
        ? HORDE_RT_PIXEL_EXTENT.x : HORDE_RT_PIXEL_EXTENT.y);
    // Use the wider horizontal pixel step as a conservative angular cone.
    cameraPixelSpread = 2.0 / (kCameraPlaneDistance * max(uprightHeight, 1.0));
    float step = controls.time * 6.2;
    vec3 origin = vec3(controls.cameraX + sin(step * 0.5) * 0.035 * controls.walkAmount,
                       0.70 + rtHeldLight.value.playerTransform.x + abs(sin(step)) * 0.035 * controls.walkAmount,
                       controls.cameraZ);
    float pitch = clamp(controls.pitch + sin(step) * 0.012 * controls.walkAmount, -0.32, 0.28);
    vec3 forward = normalize(vec3(sin(controls.yaw), -0.05 + pitch, -cos(controls.yaw)));
    cameraForward = forward;
    vec3 right = normalize(cross(forward, vec3(0.0, 1.0, 0.0)));
    vec3 up = normalize(cross(right, forward));
    vec2 screen = uv * 2.0 - 1.0;
    screen.x *= aspect;
    screen.y *= -0.74;
    vec3 rayDirection = normalize(forward * kCameraPlaneDistance + right * screen.x + up * screen.y);

    // The first-person body only occupies the lower view. Skip its BLAS for
    // upper-screen primary rays, but retain it in lower-screen primary rays,
    // reflective bounces and lower-view direct-light visibility queries.
    // View-relative held arms stay in roughly the same screen region at either
    // pitch extreme, so move the boundary upward for both upward and downward
    // look. Raising it with positive pitch used to cull the lantern forearm.
    float playerPrimaryStart = clamp(0.68 - abs(controls.pitch), 0.34, 0.68);
    uint primaryMask = (uv.y > playerPrimaryStart ? 0x27u : 0x23u) |
                       kPlayerViewmodelPrimaryMask | kPlayerBodyRemainderPrimaryMask;
#ifdef HORDE_RT_PATH_TRACE
    HitInfo primary;
    vec3 color = integratePathFrame(origin, forward, right, up, screen,
        primaryMask, primary, rayDirection, reactive);
#else
    HitInfo primary = traceScene(origin, rayDirection, 10000.0, primaryMask,
                                 0.002, controls.waterQuality < 0.5, true);
    if (primary.hit)
    {
        if (primary.instance == 1)
            RT_DIAG_ADD(primaryTorchPixelCount, 1u);
        else if (primary.instance == 3)
            RT_DIAG_ADD(primarySwordPixelCount, 1u);
        else if (rtInstances.values[primary.instance].geometryRole == kRtGeometryRolePlayerWorldBody ||
                 rtInstances.values[primary.instance].geometryRole == kRtGeometryRolePlayerViewmodel ||
                 (primary.instance >= 10 && primary.instance <= 13))
            RT_DIAG_ADD(primaryPlayerPixelCount, 1u);
        else if (primary.instance == 7)
            RT_DIAG_ADD(primaryRewardRingPixelCount, 1u);
        else if (primary.instance == 8)
            RT_DIAG_ADD(primaryRewardBodyPixelCount, 1u);
    }
    vec3 color = shadePrimary(primary, rayDirection);
    vec4 fireVolume = integrateFireEmitters(
        origin, rayDirection, primary.hit ? primary.t : 10000.0, false);
#ifdef HORDE_RT_RECON_GUIDES
    reactive = max(reactive, clamp(max(length(fireVolume.rgb), 1.0 - fireVolume.a) * 2.0, 0.0, 1.0));
#endif
    color = color * fireVolume.a + fireVolume.rgb;
#endif
    vec4 lichMist = lichGroundMist(origin, rayDirection, primary.t);
    color = color * lichMist.a + lichMist.rgb;
#ifdef HORDE_RT_RECON_GUIDES
    vec3 electricity = staffElectricity(origin, rayDirection, primary.t);
    color += electricity;
    reactive = max(reactive, clamp(max(length(electricity) * 2.0, 1.0 - lichMist.a), 0.0, 1.0));
    vec3 beforeDust = color;
#else
    color += staffElectricity(origin, rayDirection, primary.t);
#endif
    color=composeIndoorDust(color,uv,origin,rayDirection,primary.hit ? primary.t : 10000.0,uprightHeight);
#ifdef HORDE_RT_RECON_GUIDES
    reactive = max(reactive, clamp(length(color - beforeDust) * 2.0, 0.0, 1.0));
#endif

    vec2 centered = uv * 2.0 - 1.0;
    float vignette = 1.0 - smoothstep(0.28, 1.22, length(centered * vec2(0.82, 1.08)));
    color = color * (0.62 + 0.38 * vignette);
    color += vec3(0.46, 0.012, 0.004) * controls.damageFlash * (0.28 + 0.72 * (1.0 - vignette));
#ifdef HORDE_RT_RECON_GUIDES
    writeReconstructionGuides(primary, color, rayDirection, origin, forward, right, up, aspect,
                              presentationTransform, reactive);
#endif
    color = linearToSrgb(toneMapAces(max(color, vec3(0.0)) * controls.outputExposure));
    // The RT storage image is RGBA, while common Android/Windows swapchains are BGRA and receive a raw image copy.
    if ((outputMode & 1u) != 0u)
    {
        color = color.bgr;
    }
    imageStore(outputImage, ivec2(HORDE_RT_PIXEL_ID.xy), vec4(clamp(color, 0.0, 1.0), 1.0));
}

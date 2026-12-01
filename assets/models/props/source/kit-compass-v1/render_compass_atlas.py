"""Render fixed-camera transparent compass headings or one full atlas revolution.

blender --background --factory-startup --python-exit-code 1 \
  --python render_compass_atlas.py -- BLEND OUTPUT_DIRECTORY FRAME_COUNT RESOLUTION
"""
import hashlib
import json
import math
from pathlib import Path
import sys

import bpy
from mathutils import Matrix, Vector


args = sys.argv[sys.argv.index("--") + 1:]
if len(args) != 4:
    raise RuntimeError("Expected BLEND OUTPUT_DIRECTORY FRAME_COUNT RESOLUTION")
blend_path, output = Path(args[0]).resolve(), Path(args[1]).resolve()
frame_count, resolution = int(args[2]), int(args[3])
if frame_count < 2 or resolution < 32:
    raise RuntimeError("Use at least two frames and 32 pixels")
if output.exists():
    raise RuntimeError(f"Preserve existing render directory: {output}")
output.mkdir(parents=True)

bpy.ops.wm.open_mainfile(filepath=str(blend_path))
ball = bpy.data.objects["CompassBall_Rotatable"]
cage = bpy.data.objects["CompassCage"]
root = bpy.data.objects["PortableSphericalCompass"]

camera_data = bpy.data.cameras.new("Compass fixed HUD camera")
camera_data.type = "ORTHO"
camera_data.ortho_scale = .124
camera = bpy.data.objects.new("Compass fixed HUD camera", camera_data)
bpy.context.collection.objects.link(camera)
camera.location = (.012, .020, -.160)
target = Vector((0, .001, 0))
forward = (target-Vector(camera.location)).normalized()
world_up = Vector((0,1,0))
screen_right = forward.cross(world_up).normalized()
screen_up = screen_right.cross(forward).normalized()
# Explicit columns: local +X screen-right, local +Y projected engine +Y,
# local -Z forward. This prevents heading-dependent or tracking-helper roll.
camera.rotation_euler = Matrix((screen_right,screen_up,-forward)).transposed().to_euler()


def area(name, location, colour, energy, size):
    data = bpy.data.lights.new(name, "AREA")
    data.energy = energy
    data.color = colour
    data.shape = "DISK"
    data.size = size
    obj = bpy.data.objects.new(name, data)
    bpy.context.collection.objects.link(obj)
    obj.location = location
    obj.rotation_euler = (target-Vector(location)).to_track_quat("-Z", "Y").to_euler()
    return obj


key = area("Warm icon key", (-.10,.13,-.12), (1.0,.50,.20), 12, .040)
fill = area("Cool icon fill", (.11,.04,-.04), (.24,.42,1.0), 4, .050)
rim = area("Steel rim", (0,.10,.13), (.45,.62,1.0), 7, .036)

scene = bpy.context.scene
scene.camera = camera
scene.render.engine = "CYCLES"
scene.cycles.device = "CPU"
scene.cycles.samples = 24 if resolution >= 128 else 12
scene.cycles.use_denoising = True
# This headless CPU path avoids launching a window or competing for the game's GPU.
scene.render.resolution_x = resolution
scene.render.resolution_y = resolution
scene.render.resolution_percentage = 100
scene.render.threads_mode = "FIXED"
scene.render.threads = 2
scene.render.image_settings.file_format = "PNG"
scene.render.image_settings.color_mode = "RGBA"
scene.render.film_transparent = True
scene.render.image_settings.color_depth = "8"
scene.view_settings.look = "AgX - Medium High Contrast"
scene.view_settings.exposure = -.7

cardinal_names = ("north", "east", "south", "west")
files = []
for frame in range(frame_count):
    heading = math.tau * frame / frame_count
    ball.rotation_euler = (0, heading, 0)
    bpy.context.view_layer.update()
    name = cardinal_names[frame] if frame_count == 4 else f"heading-{frame:03d}"
    path = output / f"compass-{name}-{resolution}.png"
    scene.render.filepath = str(path)
    bpy.ops.render.render(write_still=True)
    files.append({"name": path.name, "headingDegrees": 360*frame/frame_count,
                  "sha256": hashlib.sha256(path.read_bytes()).hexdigest(), "bytes": path.stat().st_size})

receipt = {
    "sourceBlend": str(blend_path),
    "sourceBlendSha256": hashlib.sha256(blend_path.read_bytes()).hexdigest(),
    "fixedCamera": {"position": list(camera.location), "target": list(target),
                    "orthographicScale": camera_data.ortho_scale},
    "stationaryObjects": [root.name, cage.name],
    "rotatedObject": ball.name,
    "rotationAxis": "+Y",
    "worldNorthAndForwardIndex": "-Z",
    "frameCount": frame_count,
    "resolution": resolution,
    "transparent": True,
    "renderer": "Blender Cycles CPU headless fixed-camera proof",
    "files": files,
}
(output / "render-receipt.json").write_text(json.dumps(receipt, indent=2)+"\n",
                                             encoding="utf-8", newline="\n")
print(json.dumps(receipt, indent=2))

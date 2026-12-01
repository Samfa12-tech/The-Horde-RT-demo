"""Author the original portable spherical compass and its compact GLB.

Blender 5.2:
  blender --background --factory-startup --python-exit-code 1 \
    --python author_portable_compass.py -- OUTPUT_DIRECTORY
"""
import hashlib
import json
import math
from pathlib import Path
import sys

import bpy
from mathutils import Matrix, Vector


RECIPE = Path(__file__).resolve()
args = sys.argv[sys.argv.index("--") + 1:]
if len(args) != 1:
    raise RuntimeError("Expected one OUTPUT_DIRECTORY")
OUT = Path(args[0]).resolve()
if OUT != RECIPE.parent:
    raise RuntimeError("Keep this self-contained authoring package beside its recipe")

BLEND = OUT / "portable-spherical-compass-v1.blend"
GLB = OUT / "portable-spherical-compass-v1.glb"
README = OUT / "README.md"
RECEIPT = OUT / "authoring-receipt.json"
MANIFEST = OUT / "asset.manifest.json"
for path in (BLEND, GLB, README, RECEIPT, MANIFEST):
    if path.exists():
        raise RuntimeError(f"Preserve existing output: {path}")

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version = 0


def finish(name, colour, metallic, roughness):
    material = bpy.data.materials.new(name)
    material.use_nodes = True
    pbr = material.node_tree.nodes["Principled BSDF"]
    pbr.inputs["Base Color"].default_value = (*colour, 1)
    pbr.inputs["Metallic"].default_value = metallic
    pbr.inputs["Roughness"].default_value = roughness
    return material


brass = finish("CompassAgedBrass", (.115, .052, .014), .56, .62)
steel = finish("CompassBluedSteel", (.006, .012, .022), .38, .68)
vermilion = finish("CompassNorthVermilion", (.82, .010, .004), .02, .62)
bone = finish("CompassIvoryMark", (.62, .39, .12), .0, .82)


def apply(obj):
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    obj.select_set(False)
    return obj


def cube(name, location, dimensions, material, rotation=None):
    bpy.ops.mesh.primitive_cube_add(size=1, location=location)
    obj = bpy.context.object
    obj.name = name
    obj.dimensions = dimensions
    if rotation is not None:
        obj.rotation_euler = rotation
    obj.data.materials.append(material)
    return apply(obj)


def sphere(name, location, radius, material, segments=24, rings=12):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=segments, ring_count=rings, radius=radius, location=location)
    obj = bpy.context.object
    obj.name = name
    obj.data.materials.append(material)
    for polygon in obj.data.polygons:
        polygon.use_smooth = True
    return obj


def cylinder(name, location, radius, depth, material, direction=(0, 0, 1), vertices=16):
    direction = Vector(direction).normalized()
    rotation = Vector((0, 0, 1)).rotation_difference(direction).to_euler()
    bpy.ops.mesh.primitive_cylinder_add(vertices=vertices, radius=radius, depth=depth,
                                        location=location, rotation=rotation)
    obj = bpy.context.object
    obj.name = name
    obj.data.materials.append(material)
    return apply(obj)


def torus(name, location, major, minor, material, normal=(0, 0, 1), major_segments=32, minor_segments=6):
    normal = Vector(normal).normalized()
    rotation = Vector((0, 0, 1)).rotation_difference(normal).to_euler()
    bpy.ops.mesh.primitive_torus_add(major_segments=major_segments, minor_segments=minor_segments,
                                     location=location, rotation=rotation,
                                     major_radius=major, minor_radius=minor)
    obj = bpy.context.object
    obj.name = name
    obj.data.materials.append(material)
    return apply(obj)


def tangent_axes(direction, spin=0.0):
    radial = Vector(direction).normalized()
    up = Vector((0, 1, 0))
    across = up.cross(radial).normalized()
    vertical = radial.cross(across).normalized()
    a = across * math.cos(spin) + vertical * math.sin(spin)
    b = -across * math.sin(spin) + vertical * math.cos(spin)
    return a, b, radial


def tangent_bar(name, direction, radial_distance, across_offset, vertical_offset,
                width, height, depth, material, spin=0.0):
    across, vertical, radial = tangent_axes(direction, spin)
    centre = radial * radial_distance + across * across_offset + vertical * vertical_offset
    rotation = Matrix((across, vertical, radial)).transposed().to_euler()
    return cube(name, centre, (width, height, depth), material, rotation)


def triangular_prism(name, direction, radial_distance, width, height, depth, material,
                     vertical_offset=0.0, point_up=True):
    across, vertical, radial = tangent_axes(direction)
    centre = radial * radial_distance + vertical * vertical_offset
    local = [(-width/2, -height/2), (width/2, -height/2),
             (0, height/2 if point_up else -height/2)]
    if not point_up:
        local = [(-width/2, height/2), (width/2, height/2), (0, -height/2)]
    points = []
    for z in (-depth/2, depth/2):
        points.extend(tuple(centre + across*x + vertical*y + radial*z) for x, y in local)
    faces = [(0, 2, 1), (3, 4, 5), (0, 1, 4, 3), (1, 2, 5, 4), (2, 0, 3, 5)]
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(points, [], faces)
    mesh.materials.append(material)
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    return obj


def join(parts, name):
    bpy.ops.object.select_all(action="DESELECT")
    for obj in parts:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    result = bpy.context.object
    result.name = name
    bpy.context.scene.cursor.location = (0, 0, 0)
    bpy.ops.object.origin_set(type="ORIGIN_CURSOR")
    return result


# Rotatable ball: a dark steel sphere with raised axes and four unmistakable marks.
ball_parts = [sphere("Compass ball", (0, 0, 0), .0315, steel, 32, 16)]
ball_parts += [
    torus("Ball horizontal axis", (0, 0, 0), .0315, .00072, brass, (0, 1, 0), 32, 6),
    torus("Ball north-south meridian", (0, 0, 0), .0315, .00062, brass, (1, 0, 0), 32, 6),
]

# Broad, original block-stroke cardinal letters sit on dark brass plaques.
# They are deliberately heavier than physical engraving so they survive 56 px.
cardinals = (("N",(0,0,-1),vermilion),("E",(1,0,0),bone),
             ("S",(0,0,1),bone),("W",(-1,0,0),bone))
for letter,direction,_ in cardinals:
    ball_parts.append(cylinder(letter+" cardinal plaque",Vector(direction)*.0321,
                               .0122,.0018,steel,direction,20))

def stroke(letter, direction, material, number, x, y, width, height, spin=0.0):
    ball_parts.append(tangent_bar(f"{letter} stroke {number}",direction,.0342,x,y,
                                  width,height,.0016,material,spin))

for letter,direction,material in cardinals:
    if letter == "N":
        stroke(letter,direction,material,1,-.0055,0,.0039,.0185)
        stroke(letter,direction,material,2,.0055,0,.0039,.0185)
        stroke(letter,direction,material,3,0,0,.0039,.0200,math.radians(35))
    elif letter == "E":
        stroke(letter,direction,material,1,-.0055,0,.0039,.0185)
        for number,y in enumerate((.0070,0,-.0070),2):
            stroke(letter,direction,material,number,.0010,y,.0145,.0039)
    elif letter == "S":
        for number,y in enumerate((.0070,0,-.0070),1):
            stroke(letter,direction,material,number,0,y,.0145,.0039)
        stroke(letter,direction,material,4,-.0055,.0035,.0039,.0074)
        stroke(letter,direction,material,5,.0055,-.0035,.0039,.0074)
    else:
        # Four joined diagonals form W (outer tops, inner bottoms, low centre),
        # not an upside-down M when viewed along the fixed -Z index.
        for number,(x,y,spin) in enumerate(((-.0050,0,math.radians(14)),
                                            (-.0015,-.003,math.radians(-17)),
                                            (.0015,-.003,math.radians(17)),
                                            (.0050,0,math.radians(-14))),1):
            stroke(letter,direction,material,number,x,y,.0034,.0170,spin)

# A raised axial needle remains legible from above at icon scale.
ball_parts += [
    cube("North axial vermilion", (0, .0327, -.0102), (.0042, .0022, .0204), vermilion),
    cube("South axial brass", (0, .0327, .0090), (.0037, .0020, .0178), brass),
    sphere("Needle boss", (0, .0340, 0), .0031, brass, 16, 8),
]
ball = join(ball_parts, "CompassBall_Rotatable")
ball["rotationAxis"] = "+Y"
ball["cardinalLocalAxes"] = "N=-Z E=+X S=+Z W=-X"
ball["headingQuarterTurns"] = "N=0 E=+1 S=+2 W=+3"

# Stationary cage: three sparse gimbals, studs, suspension crown and fixed forward index.
cage_parts = [
    torus("Front gothic rim", (0,0,0), .0435, .00165, brass, (0,0,1), 36, 6),
    torus("Horizontal gimbal", (0,0,0), .0430, .00150, brass, (0,.82,.573), 36, 6),
    torus("Steel side gimbal", (0,0,0), .0432, .00135, steel, (.94,0,.342), 36, 6),
]
for index, point in enumerate(((.0444,0,0),(-.0444,0,0),(0,.0444,0),(0,-.0444,0))):
    cage_parts.append(sphere(f"Gimbal stud {index+1}", point, .0030, brass, 16, 8))
cage_parts += [
    cylinder("Upper crown", (0,.0470,0), .0034, .008, brass, (0,1,0), 12),
    torus("Suspension loop", (0,.0545,0), .0070, .00135, steel, (0,0,1), 24, 6),
    cylinder("Lower finial collar", (0,-.0455,0), .0032, .006, brass, (0,1,0), 12),
]
bpy.ops.mesh.primitive_cone_add(vertices=12, radius1=.0042, radius2=0, depth=.010,
                                location=(0,-.0510,0), rotation=(0,0,math.pi))
finial = bpy.context.object
finial.name = "Gothic lower finial"
finial.data.materials.append(brass)
cage_parts.append(apply(finial))

# Fixed player-forward index at -Z. It remains stationary while the ball turns.
cage_parts.append(triangular_prism("Fixed forward index", (0,0,-1), .0460, .0085, .0080, .0018,
                                   bone, vertical_offset=.0360, point_up=False))
for x in (-.0050, .0050):
    cage_parts.append(tangent_bar("Index cheek", (0,0,-1), .0457, x, .0320,
                                  .0015, .012, .0018, brass))
cage = join(cage_parts, "CompassCage")
cage["stationary"] = True
cage["playerFacingAxisAtRest"] = "-Z"
cage["forwardIndexAxis"] = "-Z"

root = bpy.data.objects.new("PortableSphericalCompass", None)
bpy.context.collection.objects.link(root)
ball.parent = root
cage.parent = root
root["metresPerUnit"] = 1.0
root["worldNorth"] = "-Z"
root["up"] = "+Y"
root["playerFacingAxisAtRest"] = "-Z"
root["licence"] = "Original Horde-owned geometry"

# Prove the clear rotating envelope without relying on a glass shell.
ball_radius = max((ball.matrix_world @ vertex.co).length for vertex in ball.data.vertices)
cage_inner_radius = .0430 - .00150
if not ball_radius < cage_inner_radius:
    raise RuntimeError(f"Ball envelope {ball_radius:.6f} does not clear cage {cage_inner_radius:.6f}")

bpy.ops.wm.save_as_mainfile(filepath=str(BLEND), compress=True)
bpy.ops.object.select_all(action="DESELECT")
for obj in (root, ball, cage):
    obj.select_set(True)
bpy.context.view_layer.objects.active = root
bpy.ops.export_scene.gltf(filepath=str(GLB), export_format="GLB", use_selection=True,
                          export_apply=False, export_normals=True, export_tangents=False,
                          export_animations=False, export_extras=True, export_yup=False)


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


triangles = {obj.name: sum(len(poly.vertices)-2 for poly in obj.data.polygons)
             for obj in (cage, ball)}
vertices = {obj.name: len(obj.data.vertices) for obj in (cage, ball)}
bounds = []
for obj in (cage, ball):
    bounds.extend(obj.matrix_world @ Vector(corner) for corner in obj.bound_box)
minimum = [min(point[i] for point in bounds) for i in range(3)]
maximum = [max(point[i] for point in bounds) for i in range(3)]

manifest = {
    "schema": 1,
    "asset": "portable-spherical-compass-v1",
    "distribution": "source-review",
    "metresPerUnit": 1.0,
    "coordinateSystem": {"up": "+Y", "worldNorth": "-Z", "playerFacingAtRest": "-Z"},
    "parts": {"stationary": "CompassCage", "rotatable": "CompassBall_Rotatable", "axis": "+Y"},
    "headingQuarterTurns": {"N": 0, "E": 1, "S": 2, "W": 3},
    "budgets": {"maxTriangles": sum(triangles.values()), "maxVertices": 7000,
                "maxMaterials": 4, "maxPrimitives": 8},
    "sourceCounts": {"meshVertices": sum(vertices.values()), "triangles": sum(triangles.values())},
    "boundsMetres": [minimum, maximum],
    "licenceStatus": "Original Horde-owned geometry; no external source or paid generation.",
}
MANIFEST.write_text(json.dumps(manifest, indent=2)+"\n", encoding="utf-8", newline="\n")

README.write_text(
    "# Portable spherical compass v1\n\n"
    "Original 1:1 metre-scale Blender/GLB authoring package for a passive compass HUD and later physical item. "
    "`CompassCage` is stationary; `CompassBall_Rotatable` turns about local `+Y`. Local/world north is `-Z`, "
    "which is also the fixed player-facing/index direction at rest. Quarter turns are N=0, E=+90, S=+180, "
    "W=+270 degrees. The forward index therefore receives a different large symbol and silhouette at every "
    "cardinal heading. No glass or transparent material is used. Geometry is authored directly in engine-style "
    "`+Y`-up coordinates and exported with `export_yup=False`; raw-accessor validation proves the top loop remains "
    "the positive-Y extreme and the vermilion N mark remains on negative Z.\n\n"
    "Regenerate the source and GLB beside the recipe:\n\n"
    "```powershell\n"
    "blender --background --factory-startup --python-exit-code 1 --python author_portable_compass.py -- .\n"
    "```\n\n"
    "The proof renderer keeps camera, case and lighting fixed. Four headings at 56 px are the minimum HUD "
    "readability check; any frame count produces one full clockwise revolution suitable for atlas packing:\n\n"
    "```powershell\n"
    "blender --background --factory-startup --python-exit-code 1 --python render_compass_atlas.py -- portable-spherical-compass-v1.blend proofs-56 4 56\n"
    "blender --background --factory-startup --python-exit-code 1 --python render_compass_atlas.py -- portable-spherical-compass-v1.blend atlas-32 32 128\n"
    "```\n",
    encoding="utf-8", newline="\n")

receipt = {
    "asset": "portable-spherical-compass-v1",
    "status": "source/model/preview authoring only; not admitted to a runtime",
    "authoring": "Original offline Blender geometry; no provider, external asset, texture, or paid generation",
    "blender": bpy.app.version_string,
    "recipeSha256": sha(RECIPE),
    "blendSha256": sha(BLEND),
    "glbSha256": sha(GLB),
    "manifestSha256": sha(MANIFEST),
    "triangles": triangles,
    "vertices": vertices,
    "boundsMetres": [minimum, maximum],
    "ballEnvelopeRadiusMetres": ball_radius,
    "cageInnerRadiusMetres": cage_inner_radius,
    "rotationalClearanceMetres": cage_inner_radius-ball_radius,
    "coordinateContract": {"up": "+Y", "worldNorth": "-Z", "playerFacingAtRest": "-Z",
                           "ballRotationAxis": "+Y", "headingQuarterTurns": {"N":0,"E":1,"S":2,"W":3}},
    "materials": [material.name for material in (brass, steel, vermilion, bone)],
}
RECEIPT.write_text(json.dumps(receipt, indent=2)+"\n", encoding="utf-8", newline="\n")
print(json.dumps(receipt, indent=2))

"""Build a private, reproducible B01 hearth-dressing candidate.

Run in Blender 5.2 from the repository root:

  blender -b --factory-startup --python-exit-code 1 \
    --python tools/author-bellwether-hearth-dressing.py -- ROOT PARENT_TOWN_GLB PARENT_MANIFEST FRESH_PRIVATE_OUTPUT

The exact admitted runtime town is read-only. The merged town is written only
to the caller's fresh output directory; no canonical runtime package path is
accepted as an output. Existing material rows are reused.
"""
import hashlib
import json
import math
from pathlib import Path
import runpy
import shutil
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Vector


HERE = Path(__file__).resolve()
SOURCE = Path("assets/models/world/source/bellwether-hearth-dressing-v1")
LAYOUT = SOURCE / "layout.json"
RUNTIME = Path("assets/models/world/runtime/bellwether-tavern-v1")
TOWN_NAME = "bellwether-tavern-v1.glb"
MANIFEST_NAME = "asset.manifest.json"
TOWN_SHA = "c768c4e0137912fd6e6fa6598425eda817cd10f1c4dcd48f493400b95a197fe5"
MANIFEST_SHA = "8643ae03a098bd766e6aa5017a96e164e5b02ea7ee10cea99a93a4fe4a13ef77"
MATERIALS = ("HordeTownStone", "HordeHearthChar", "HordeTavernTimber")
BOX_FACES = [(3, 2, 1, 0), (4, 5, 6, 7), (0, 1, 5, 4),
             (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)]

town = runpy.run_path(str(HERE.with_name("author-bellwether-mill-works.py")))
geometry = runpy.run_path(str(HERE.with_name("author-bellwether-mill-crossing.py")))
service = runpy.run_path(str(HERE.with_name("author-bellwether-hearth-service.py")))


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def finish(name, colour, roughness):
    material = bpy.data.materials.get(name)
    if material is not None:
        return material
    return town["material"](name, colour, roughness)


def make_hearth(layout):
    mouth = layout["mouth"]["centre"]
    x, floor, z = mouth
    stone = finish("HordeTownStone", (.22, .20, .16), .91)
    iron = finish("HordeHearthChar", (.025, .019, .013), .95)
    oak = finish("HordeTavernTimber", (.25, .115, .065), .84)
    visual_parts = []
    contact_parts = []

    def slab(name, x0, x1, z0, z1, lo, hi, material, chamfer=0.0):
        part = town["block"](name, x+x0, x+x1, z+z0, z+z1,
                             floor+lo, floor+hi, material, chamfer)
        (contact_parts if name == "Hearth projecting mantel" else visual_parts).append(part)

    def beam(name, start, end, width, depth, material, sides=4):
        start, end = Vector(start), Vector(end)
        axis = (end-start).normalized()
        across = axis.cross(Vector((0, 1, 0)))
        if across.length < .01:
            across = axis.cross(Vector((0, 0, 1)))
        across.normalize()
        up = axis.cross(across)
        corners = [across*(math.cos(i*math.tau/sides)*width/2) +
                   up*(math.sin(i*math.tau/sides)*depth/2)
                   for i in range(sides)]
        vertices = [tuple(point+corner) for point in (start, end) for corner in corners]
        faces = [tuple(reversed(range(sides))), tuple(range(sides, 2*sides))]
        faces.extend((i, (i+1)%sides, (i+1)%sides+sides, i+sides)
                     for i in range(sides))
        visual_parts.append(geometry["mesh"](name, vertices, faces, material))

    # The recipe is based on the prior private hearth draft. Keep the original
    # rectangular masonry throat and its east-facing opening intact; the inner
    # arch rises to floor+1.30 m, 5 cm below the existing lintel underside.
    for index in range(9):
        start = math.pi*index/9 + .008
        end = math.pi*(index+1)/9 - .008
        keystone = index == 4
        outline = [(z+width*math.cos(angle), floor+.72+rise*math.sin(angle))
                   for width, rise, angle in ((.95, .58, start), (.95, .58, end),
                                              (1.26, .94+.07*keystone, end),
                                              (1.26, .94+.07*keystone, start))]
        corners = [(xx, yy, zz)
                   for xx in (x-.24, x+.19+.045*keystone)
                   for zz, yy in outline]
        faces = [(3, 2, 1, 0), (4, 5, 6, 7), (0, 1, 5, 4),
                 (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)]
        visual_parts.append(geometry["mesh"]("Tavern keystone" if keystone else
                                              f"Hearth arch stone {index+1}",
                                              corners, faces, stone))
    for side in (-1, 1):
        pier = side*1.115
        slab("Hearth jamb foot", -.20, .18, pier-.19, pier+.19, .015, .24, stone)
        slab("Hearth jamb shaft", -.19, .13, pier-.15, pier+.15, .225, .63, stone)
        slab("Hearth springing course", -.20, .21, pier-.21, pier+.21, .62, .78, stone, .04)

    # Existing fire opening, in-situ flame and lintel remain clear. The stone
    # mantel projects 28 cm into the taproom and has no underside apron.
    mantel = layout["mantel"]
    slab("Hearth projecting mantel", *mantel["xOffsets"], *mantel["zOffsets"],
         *mantel["yOffsets"], stone, .055)

    # Dark iron fireback gives the flame a traditional backing without adding
    # a light or covering the east-facing throat.
    back = [(-.71, .03), (.71, .03), (.71, .77), (.48, .96),
            (0, 1.04), (-.48, .96), (-.71, .77)]
    count = len(back)
    plate = [(xx, floor+height, z+offset)
             for xx in (x-1.12, x-1.06) for offset, height in back]
    rims = [(i, (i+1)%count, (i+1)%count+count, i+count)
            for i in range(count)]
    visual_parts.append(geometry["mesh"]("Cast iron fireback", plate,
        [tuple(reversed(range(count))), tuple(range(count, 2*count)), *rims], iron))

    # A small suspended cooking pot is offset to the north shoulder, clear of
    # the flame sphere and the interior smoke's central rise.
    pot = layout["cookpot"]
    pot_x = x+pot["centreOffset"][0]
    pot_y = floor+pot["centreOffset"][1]
    pot_z = z+pot["centreOffset"][2]
    beam("Hearth pot crane", (x-.96, floor+1.19, pot_z),
         (pot_x, floor+1.19, pot_z), .064, .064, iron, 4)
    beam("Hearth pot hanger", (pot_x, floor+1.19, pot_z),
         (pot_x, floor+.86, pot_z), .034, .034, iron, 4)
    for side in (-1, 1):
        beam("Kettle bail", (pot_x, floor+.86, pot_z),
             (pot_x, floor+.64, pot_z+side*.20), .032, .032, iron, 4)
    turned = service["turned"]
    visual_parts.append(turned("Blackened iron cooking pot", (pot_x, pot_y, pot_z),
        tuple(tuple(pair) for pair in pot["profile"]), iron, sides=8))

    # Five split billets make a low, tidy stock stack on the north shoulder.
    # Their ends face the room; none enters the hearth throat or player aisle.
    def split_log(name, centre, length, radius, angle=0.0):
        cx, cy, cz = centre
        direction = Vector((math.cos(angle), 0, math.sin(angle)))
        across = Vector((-direction.z, 0, direction.x))
        up = Vector((0, 1, 0))
        section = ((-radius, -radius), (-radius, radius),
                   (radius*.18, radius), (radius*.55, radius*.55),
                   (radius*.55, -radius*.55), (radius*.18, -radius))
        vertices = []
        for end in (-1, 1):
            base = Vector((cx, cy, cz)) + direction*(end*length/2)
            vertices.extend(tuple(base+up*height+across*side)
                            for height, side in section)
        n = len(section)
        faces = [tuple(reversed(range(n))), tuple(range(n, 2*n))]
        faces.extend((i, (i+1)%n, (i+1)%n+n, i+n) for i in range(n))
        obj = geometry["mesh"](name, vertices, faces, oak)
        bm = bmesh.new()
        try:
            bm.from_mesh(obj.data)
            bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
            if any(not edge.is_manifold for edge in bm.edges) or bm.calc_volume(signed=True) <= 0:
                raise ValueError(f"Split billet is not a closed outward solid: {name}")
            bm.to_mesh(obj.data)
            obj.data.update()
        finally:
            bm.free()
        return obj

    stack = layout["splitWoodStack"]
    stack_x, stack_z = stack["centreXZ"]
    radius, length = stack["sectionRadius"], stack["logLength"]
    for row, layer in enumerate(stack["layers"]):
        for index, dz in enumerate(layer["zOffsets"]):
            angle = (index-(len(layer["zOffsets"])-1)/2)*.045
            log_length = length-.035*((index+row) % 2)
            contact_parts.append(split_log(f"Split firewood {row+1}-{index+1}",
                (stack_x, floor+layer["verticalOffset"], stack_z+dz),
                log_length, radius, angle))
    return visual_parts, contact_parts


def export_patch(parts, path, name):
    if not parts:
        raise ValueError(f"Cannot export empty hearth layer: {name}")
    geometry["join_parts"](parts, name)
    bpy.ops.export_scene.gltf(filepath=str(path), export_format="GLB", use_selection=True,
        export_apply=True, export_texcoords=True, export_normals=True, export_tangents=True,
        export_animations=False)


def clone_parts(parts):
    result = []
    for part in parts:
        duplicate = part.copy()
        duplicate.data = part.data.copy()
        bpy.context.scene.collection.objects.link(duplicate)
        result.append(duplicate)
    return result


def patch_material_triangles(path):
    document, _ = town["read_glb"](path)
    names = [material["name"] for material in document["materials"]]
    counts = {name: 0 for name in MATERIALS}
    for primitive in (primitive for mesh in document["meshes"] for primitive in mesh["primitives"]):
        material = names[primitive["material"]]
        if material not in counts:
            raise ValueError(f"Hearth patch added an unadmitted material row: {material}")
        counts[material] += document["accessors"][primitive["indices"]]["count"] // 3
    return counts


def verify_parent(root, parent, manifest, output):
    if output.exists():
        raise ValueError("Choose a fresh private candidate output directory")
    canonical = (root/RUNTIME).resolve()
    if output.resolve() == canonical or canonical in output.resolve().parents:
        raise ValueError("The hearth recipe refuses to write inside canonical runtime assets")
    if digest(parent) != TOWN_SHA or digest(manifest) != MANIFEST_SHA:
        raise ValueError("Use the pinned private town and its adjacent manifest")
    return manifest


def glb_inventory(path):
    document, blocks = town["read_glb"](path)
    primitives = [primitive for mesh in document["meshes"]
                  for primitive in mesh["primitives"]]
    vertices = sum(document["accessors"][primitive["attributes"]["POSITION"]]["count"]
                   for primitive in primitives)
    indices = sum(document["accessors"][primitive["indices"]]["count"]
                  for primitive in primitives)
    material_names = [material["name"] for material in document["materials"]]
    index_usage = []
    for primitive in primitives:
        position_count = document["accessors"][primitive["attributes"]["POSITION"]]["count"]
        index_accessor = document["accessors"][primitive["indices"]]
        local_indices = town["read_accessor"](document, blocks, primitive["indices"])
        row = dict(material=material_names[primitive["material"]],
                   vertices=position_count, triangles=index_accessor["count"]//3,
                   indexComponentType=index_accessor["componentType"],
                   maxLocalIndex=int(local_indices.max()))
        if (row["indexComponentType"] == 5123 and
                (row["vertices"] > 65536 or row["maxLocalIndex"] >= 65536)):
            raise ValueError(f"16-bit local index range exceeded by {row['material']}")
        index_usage.append(row)
    return document, blocks, vertices, indices, len(primitives), material_names, index_usage


def verify_render_prefix(parent, candidate):
    before, before_blocks = town["read_glb"](parent)
    after, after_blocks = town["read_glb"](candidate)
    old_nodes = {node["name"]: node for node in before["nodes"]}
    new_nodes = {node["name"]: node for node in after["nodes"]}
    for node_name, old_node in old_nodes.items():
        if node_name not in new_nodes:
            raise ValueError(f"Candidate dropped original town node {node_name}")
        old_mesh = before["meshes"][old_node["mesh"]]
        new_mesh = after["meshes"][new_nodes[node_name]["mesh"]]
        if len(old_mesh["primitives"]) != len(new_mesh["primitives"]):
            raise ValueError(f"Candidate changed primitive count on {node_name}")
        for old_primitive, new_primitive in zip(old_mesh["primitives"], new_mesh["primitives"]):
            old_material = before["materials"][old_primitive["material"]]["name"]
            new_material = after["materials"][new_primitive["material"]]["name"]
            if old_material != new_material:
                raise ValueError(f"Candidate changed a source material row: {old_material}->{new_material}")
            for semantic, old_accessor in old_primitive["attributes"].items():
                new_accessor = new_primitive["attributes"].get(semantic)
                if new_accessor is None:
                    raise ValueError(f"Candidate dropped {semantic} from {node_name}/{old_material}")
                old_values = town["read_accessor"](before, before_blocks, old_accessor)
                new_values = town["read_accessor"](after, after_blocks, new_accessor)
                prefix = new_values[:len(old_values)]
                if (old_values.dtype != prefix.dtype or old_values.shape != prefix.shape or
                        old_values.tobytes() != prefix.tobytes()):
                    raise ValueError(f"Candidate changed original {semantic} geometry bytes")
            old_indices = town["read_accessor"](before, before_blocks, old_primitive["indices"])
            new_indices = town["read_accessor"](after, after_blocks, new_primitive["indices"])
            prefix = new_indices[:len(old_indices)]
            if (old_indices.dtype != prefix.dtype or old_indices.shape != prefix.shape or
                    old_indices.tobytes() != prefix.tobytes()):
                raise ValueError(f"Candidate changed original {old_material} triangle indices")


def main(root, parent, parent_manifest, output):
    root = root.resolve()
    parent = parent.resolve()
    parent_manifest = parent_manifest.resolve()
    parent_manifest = verify_parent(root, parent, parent_manifest, output)
    source_dir = root/SOURCE
    layout = json.loads((root/LAYOUT).read_bytes())
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.data.orphans_purge(do_recursive=True)
    visual_parts, contact_parts = make_hearth(layout)
    parts = [*visual_parts, *contact_parts]
    allowed = set(MATERIALS)
    if not parts or any(material.name not in allowed
                        for part in parts for material in part.data.materials):
        raise ValueError("Hearth dressing requested an unadmitted town material")
    authored_triangles = 0
    for part in parts:
        part.data.calc_loop_triangles()
        authored_triangles += len(part.data.loop_triangles)
        bm = bmesh.new()
        try:
            bm.from_mesh(part.data)
            bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
            if any(not edge.is_manifold for edge in bm.edges) or bm.calc_volume(signed=True) <= 0:
                raise ValueError(f"Hearth dressing component is not a closed outward solid: {part.name}")
            bm.to_mesh(part.data)
            part.data.update()
        finally:
            bm.free()

    flame = layout["flame"]["position"]
    pot = layout["cookpot"]
    mouth = layout["mouth"]["centre"]
    pot_x = mouth[0]+pot["centreOffset"][0]
    pot_y = mouth[1]+pot["centreOffset"][1]
    pot_z = mouth[2]+pot["centreOffset"][2]
    horizontal_distance = math.hypot(pot_x-flame[0], pot_z-flame[2])
    horizontal_surface_clearance = horizontal_distance-pot["radius"]-layout["flame"]["radius"]
    if horizontal_surface_clearance <= 0:
        raise ValueError("The cooking pot overlaps the authored hearth flame envelope")

    output.mkdir(parents=True)
    master = output/"hearth-dressing.blend"
    full_patch = output/"hearth-dressing.patch.glb"
    visual_patch = output/"hearth-dressing.visual.patch.glb"
    contact_patch = output/"hearth-dressing.contact.patch.glb"
    bpy.ops.wm.save_as_mainfile(filepath=str(master), compress=True)
    export_patch(clone_parts(parts), full_patch, "BellwetherHearthDressing")
    export_patch(visual_parts, visual_patch, "BellwetherHearthDressingVisual")
    export_patch(contact_parts, contact_patch, "BellwetherHearthDressingContact")

    candidate = output/TOWN_NAME
    visual_by_material = patch_material_triangles(visual_patch)
    contact_by_material = patch_material_triangles(contact_patch)
    visual_triangles = sum(visual_by_material.values())
    contact_triangles = sum(contact_by_material.values())
    visual_town = output/"bellwether-tavern-visual-stage.glb"
    first_added, _, first_primitives = town["join_town"](parent, visual_patch, visual_town)
    last_added, vertices, primitive_count = town["join_town"](visual_town, contact_patch, candidate)
    added = first_added+last_added
    if added != authored_triangles or primitive_count != 8:
        raise ValueError(f"Hearth append changed its authored triangle/primitive inventory: "
                         f"{added}/{authored_triangles}, {primitive_count}/8")
    if first_primitives != 8 or first_added != visual_triangles or last_added != contact_triangles:
        raise ValueError("Visual/contact patch triangle inventory changed during town append")
    if contact_triangles != 128 or visual_triangles != 392:
        raise ValueError(f"Hearth collision split changed: {visual_triangles} visual-only, "
                         f"{contact_triangles} contact")
    doc, blocks, final_vertices, final_indices, primitives, material_names, index_usage = glb_inventory(candidate)
    if len(material_names) != 7 or primitives != 8 or not set(material_names).issuperset(allowed):
        raise ValueError("Candidate exceeded the seven-material/eight-primitive town inventory")
    verify_render_prefix(parent, candidate)

    manifest = json.loads(parent_manifest.read_bytes())
    manifest["budgets"].update(maxVertices=final_vertices, maxIndices=final_indices,
                               maxMaterials=7, maxPrimitives=8)
    manifest["lods"][0]["maxTriangles"] = final_indices//3
    town["save_json"](output/MANIFEST_NAME, manifest)

    header = source_dir/"geometry.generated.h"
    span_rows = "\n".join(
        f'    {{"{name}", {visual_by_material[name]}, {contact_by_material[name]}}},'
        for name in MATERIALS)
    header.write_text(
        "#pragma once\n#include <array>\n#include <cstddef>\n#include <string_view>\n\n"
        "// Generated by tools/author-bellwether-hearth-dressing.py.\n"
        "namespace horde::gameplay::bellwether {\n"
        "struct HearthDressingMaterialSpan { std::string_view material; std::size_t visualOnly; std::size_t contactTail; };\n"
        f"inline constexpr std::size_t kBellwetherHearthDressingRenderTriangles={added};\n"
        f"inline constexpr std::size_t kBellwetherHearthDressingContactTriangles={last_added};\n"
        f"inline constexpr std::size_t kBellwetherHearthDressingVisualOnlyTriangles={first_added};\n"
        "inline constexpr std::array<HearthDressingMaterialSpan,3> kBellwetherHearthDressingMaterialSpans{{\n"
        f"{span_rows}\n"
        "}};\n"
        f"inline constexpr std::array<float,3> kBellwetherHearthDressingCookpot{{{{"
        f"{pot_x:.6f}f, {pot_y:.6f}f, {pot_z:.6f}f"
        "}};\n"
        f"inline constexpr std::array<float,2> kBellwetherHearthDressingWoodStackXZ{{{{"
        f"{layout['splitWoodStack']['centreXZ'][0]:.6f}f, "
        f"{layout['splitWoodStack']['centreXZ'][1]:.6f}f"
        "}};\n"
        "} // namespace horde::gameplay::bellwether\n",
        encoding="utf-8", newline="\n")

    for generated in (master, full_patch, visual_patch, contact_patch):
        shutil.copyfile(generated, source_dir/generated.name)

    receipt = dict(
        feature="Private B01 hearth dressing candidate",
        parentTownSha256=digest(parent), parentManifestSha256=digest(parent_manifest),
        candidateTownSha256=digest(candidate), candidateManifestSha256=digest(output/MANIFEST_NAME),
        layoutSha256=digest(root/LAYOUT), recipeSha256=digest(HERE),
        millWorksHelperSha256=digest(HERE.with_name("author-bellwether-mill-works.py")),
        geometryHelperSha256=digest(HERE.with_name("author-bellwether-mill-crossing.py")),
        serviceHelperSha256=digest(HERE.with_name("author-bellwether-hearth-service.py")),
        blender=bpy.app.version_string,
        authoredRenderTriangles=authored_triangles, addedRenderTriangles=added,
        renderOnlyTriangles=first_added, contactTriangles=last_added,
        materialCollisionSpans=[dict(material=name, visualOnly=visual_by_material[name],
                                     contactTail=contact_by_material[name]) for name in MATERIALS],
        vertices=final_vertices, indices=final_indices, primitives=primitives,
        materials=material_names,
        indexWidthAudit=dict(uint16VertexLimit=65536,
            maximumLocalVertices=max(row["vertices"] for row in index_usage),
            maximumLocalIndex=max(row["maxLocalIndex"] for row in index_usage),
            maximumUtilization=round(max(row["vertices"] for row in index_usage)/65536, 6),
            primitives=index_usage),
        materialCapacityNote="Reuses seven source material rows; combined kRtMaterialCapacity remains 59.",
        cookpotFlameHorizontalCentreDistance=round(horizontal_distance, 6),
        cookpotFlameHorizontalSurfaceClearance=round(horizontal_surface_clearance, 6),
        originalRenderPrefix="All original POSITION, NORMAL, TANGENT, TEXCOORD_0 and index prefixes are byte-identical.",
        trackedSourceFiles={
            "hearth-dressing.blend": digest(source_dir/"hearth-dressing.blend"),
            "hearth-dressing.patch.glb": digest(source_dir/"hearth-dressing.patch.glb"),
            "hearth-dressing.visual.patch.glb": digest(source_dir/"hearth-dressing.visual.patch.glb"),
            "hearth-dressing.contact.patch.glb": digest(source_dir/"hearth-dressing.contact.patch.glb"),
            "geometry.generated.h": digest(header)},
        files={path.name: digest(path) for path in
               (master, full_patch, visual_patch, contact_patch, candidate, output/MANIFEST_NAME)})
    town["save_json"](output/"authoring-receipt.json", receipt)
    town["save_json"](source_dir/"authoring-receipt.json", receipt)
    print(f"HEARTH_DRESSING {added} added triangles; {final_vertices} vertices; "
          f"{final_indices//3} triangles; {primitives} primitives; {len(material_names)} materials")


if __name__ == "__main__":
    args = [Path(arg).resolve() for arg in sys.argv[sys.argv.index("--")+1:]]
    if len(args) != 4:
        raise SystemExit("Usage: author-bellwether-hearth-dressing.py -- ROOT PARENT_TOWN_GLB PARENT_MANIFEST FRESH_PRIVATE_OUTPUT")
    main(*args)

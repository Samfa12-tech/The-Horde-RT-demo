"""Author the two mapped Bellwether market-stall awnings and merchant fixture.

Blender 5.2 --background --factory-startup --python-exit-code 1
  --python tools/author-bellwether-market-stalls.py -- ROOT PINNED_TOWN NEW_OUTPUT

The working-square layer already supplies the stall roofs, counters, produce,
pottery and market route.  This recipe adds only the fabric weather covers,
their pegged/rope edges, and one readable produce-weighing fixture.  It keeps
the existing five world finishes and adds the already-admitted opaque
HordePrivyLinen row for a genuine pale cloth surface; clay supplies the
contrasting russet bands.
"""
import json
import math
from pathlib import Path
import runpy
import sys

import bpy
import numpy as np
from mathutils import Vector


HERE = Path(__file__).resolve()
town = runpy.run_path(str(HERE.with_name("author-bellwether-mill-works.py")))
geometry = runpy.run_path(str(HERE.with_name("author-bellwether-mill-crossing.py")))

PARENT_TOWN = "45059b475fc36ca7ecb92dbe3170beec1dc4d4a68ab5607eaed639e1744c90dd"
PARENT_MANIFEST = "727f44a521dbb02e845d6d3b1b46d5dbcabe669b09716643b7031852e0ebe6b6"
TOWN_PACKAGE = Path("assets/models/world/runtime/bellwether-tavern-v1")

LAYOUT = {
    "coordinateSystem": "Horde world metres; X east, Y up, Z south (survey north is decreasing Z)",
    "parentTown": "bellwether-tavern-v1",
    "stalls": [
        {"id": "vegetable", "centre": [71.0, 136.55], "width": 2.75,
         "front": 135.83, "back": 137.29, "awningMaterial": "HordePrivyLinen",
         "trimMaterial": "HordeTownRoofClay", "silhouette": "scalloped-three-seam"},
        {"id": "travelling-supply", "centre": [76.15, 136.95], "width": 2.40,
         "front": 136.23, "back": 137.69, "awningMaterial": "HordePrivyLinen",
         "trimMaterial": "HordeTownRoofClay", "silhouette": "short-tied-broad-trim"},
    ],
    "fixture": {"id": "vegetable-balance-scale", "counterProbe": [71.0, 136.55],
                "pivot": [70.84, 136.25], "panOffset": 0.30,
                "description": "single oak pivot post, free beam, iron suspension chains, clay pans, weighed roots and a small counterweight"},
}


def closed_volume(points, faces):
    """Return the absolute signed volume after triangulating each polygon fan."""
    total = 0.0
    for face in faces:
        for index in range(1, len(face) - 1):
            a, b, c = (Vector(points[face[0]]), Vector(points[face[index]]),
                       Vector(points[face[index + 1]]))
            total += a.dot(b.cross(c)) / 6.0
    return abs(total)


def closed_sheet(name, top, thickness, finish):
    """Make a thin closed sheet from a rectangular grid in engine coordinates."""
    rows, cols = len(top), len(top[0])
    bottom = [(x, y - thickness, z) for row in top for x, y, z in row]
    points = [point for row in top for point in row] + bottom
    faces = []
    for row in range(rows - 1):
        for col in range(cols - 1):
            a = row * cols + col
            b = a + 1
            c = a + cols + 1
            d = a + cols
            faces.extend(((a, b, c, d), (a + rows * cols, d + rows * cols,
                                          c + rows * cols, b + rows * cols)))
    for col in range(cols - 1):
        faces.append((col, col + rows * cols, col + 1 + rows * cols, col + 1))
        base = (rows - 1) * cols + col
        faces.append((base, base + 1, base + 1 + rows * cols, base + rows * cols))
    for row in range(rows - 1):
        a = row * cols
        b = (row + 1) * cols
        faces.append((a, b, b + rows * cols, a + rows * cols))
        a = row * cols + cols - 1
        b = (row + 1) * cols + cols - 1
        faces.append((a + rows * cols, b + rows * cols, b, a))
    edges = {}
    for face in faces:
        for a, b in zip(face, face[1:] + face[:1]):
            key = tuple(sorted((a, b)))
            edges[key] = edges.get(key, 0) + 1
    if any(count != 2 for count in edges.values()) or closed_volume(points, faces) <= 1.0e-7:
        raise ValueError(f"{name} is not a positive closed volume")
    return geometry["mesh"](name, points, faces, finish)


def beam(name, start, end, width, depth, finish):
    start, end = Vector(start), Vector(end)
    direction = (end - start).normalized()
    guide = Vector((0, 1, 0)) if abs(direction.y) < .9 else Vector((0, 0, 1))
    across = direction.cross(guide).normalized()
    up = across.cross(direction)
    corners = [across * (a * width / 2) + up * (b * depth / 2)
               for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    return geometry["mesh"](name,
                             [tuple(point + offset) for point in (start, end)
                              for offset in corners],
                             [(0, 1, 2, 3), (4, 7, 6, 5), (0, 4, 5, 1),
                              (1, 5, 6, 2), (2, 6, 7, 3), (3, 7, 4, 0)], finish)


def turned(name, centre, profile, sides, finish):
    x, y, z = centre
    points = []
    for height, radius in profile:
        for index in range(sides):
            angle = math.tau * index / sides
            points.append((x + radius * math.cos(angle), y + height,
                           z + radius * math.sin(angle)))
    faces = []
    for level in range(len(profile) - 1):
        following = level + 1
        for index in range(sides):
            a = level * sides + index
            b = level * sides + (index + 1) % sides
            faces.append((a, following * sides + index,
                          following * sides + (index + 1) % sides, b))
    faces.extend((tuple(range(sides)), tuple(reversed(range(len(points) - sides, len(points))))))
    return geometry["mesh"](name, points, faces, finish)


def awning(stall, floor, linen, trim, timber, iron):
    x, front, width = stall["centre"][0], stall["front"], stall["width"]
    post_half = width * .49 - .05
    post_left, post_right = x - post_half, x + post_half
    x0, x1 = post_left - .12, post_right + .12
    cols = 7
    # The upper edge is tucked below the existing clay/tile cover.  The three
    # rows fall toward the customer side; the shallow centre sag reads as
    # fabric rather than a second rigid roof, without dropping into the opening.
    rows = []
    short = stall["id"] == "travelling-supply"
    # The public cloth edge stays behind Z=135.6 at the vegetable pitch;
    # the supplier's shorter cover already clears the second approach.
    depth_end = .48 if short else .20
    rows = []
    # Keep the header at the existing front rafter/eave and keep the lowest
    # hem above the player capsule across the sloping public apron.
    row_heights = (2.34, 2.30, 2.26)
    for row, (depth, height) in enumerate(((0.00, row_heights[0]),
                                           (depth_end * .47, row_heights[1]),
                                           (depth_end, row_heights[2]))):
        points = []
        for col in range(cols):
            px = x0 + (x1 - x0) * col / (cols - 1)
            sag = .055 * (1.0 - ((px - x) / (x1 - x0) * 2.0) ** 2)
            points.append((px, floor + height - max(0.0, sag), front - .015 - depth))
        rows.append(points)
    parts = [closed_sheet(f"{stall['id']} linen awning", rows, .026, linen)]

    if not short:
        # The vegetable stall gets three narrow sewn bands and a full scalloped
        # edge, echoing the produce trays without becoming a second roof.
        for band_index, px in enumerate((x0 + .34, x, x1 - .34), 1):
            strip = []
            half = .055
            for depth, height in ((0.00, row_heights[0]), (depth_end * .47, row_heights[1]),
                                  (depth_end, row_heights[2])):
                sag = .055 * (1.0 - ((px - x) / (x1 - x0) * 2.0) ** 2)
                strip.append([(px - half, floor + height - max(0.0, sag) + .004,
                               front - .02 - depth),
                              (px + half, floor + height - max(0.0, sag) + .004,
                               front - .02 - depth)])
            parts.append(closed_sheet(f"{stall['id']} awning sewn band {band_index}", strip, .012, trim))
    else:
        # Pottery is a travelling supplier's compact cover: one broad dark
        # russet trim at the short edge, with no repeated stripe rhythm.
        a, b = rows[-1][0], rows[-1][-1]
        trim_quad = [(a[0], a[1] + .004, a[2]), (b[0], b[1] + .004, b[2]),
                     (b[0], b[1] - .08, b[2] - .008),
                     (a[0], a[1] - .08, a[2] - .008)]
        parts.append(closed_sheet(f"{stall['id']} broad tied awning trim",
                                  [[trim_quad[0], trim_quad[1]], [trim_quad[3], trim_quad[2]]], .012, trim))

    # The front edge has a restrained scalloped valance and two dark tie ropes.
    for index in range(cols - 1):
        a, b = rows[-1][index], rows[-1][index + 1]
        sag = .055 * (1.0 - (((a[0] + b[0]) * .5 - x) / (x1 - x0) * 2.0) ** 2)
        valance = [(a[0], a[1], a[2]), (b[0], b[1], b[2]),
                   (b[0], b[1] - .08 - sag, b[2] - .008),
                   (a[0], a[1] - .08 - sag, a[2] - .008)]
        material = trim if index % 2 else linen
        parts.append(closed_sheet(f"{stall['id']} awning valance {index + 1}",
                                  [valance[:2], [valance[3], valance[2]]], .012, material))
    for side, px in (("left", x0), ("right", x1)):
        # Each projected corner is tied back to the existing front post, so the
        # canvas is carried by the stall frame rather than floating in space.
        post_x = post_left if side == "left" else post_right
        parts.append(beam(f"{stall['id']} awning {side} post cord",
                          (post_x, floor + 2.23, front - .02),
                          (px, floor + 2.18, front - depth_end),
                          .028, .028, iron))
    # A real header rail sits between the front rafters/posts; canvas starts
    # under this member at the roof eave instead of attaching to empty air.
    parts.append(beam(f"{stall['id']} awning rafter header",
                      (post_left, floor + 2.24, front - .22),
                      (post_right, floor + 2.24, front - .22), .075, .075, timber))
    return parts


def produce_scale(floor, timber, iron, clay, stone):
    """A compact, open balance scale sits above the vegetable counter."""
    parts = []
    x, z = LAYOUT["fixture"]["pivot"]
    pan_offset = LAYOUT["fixture"]["panOffset"]
    base = floor + .875
    # One broad foot and one central post leave the beam ends free to move.
    parts.append(town["block"]("Produce scale broad pivot foot", x - .16, x + .16,
                                z - .16, z + .16, base, base + .075, timber, .025))
    parts.append(town["block"]("Produce scale central pivot post", x - .045, x + .045,
                                z - .045, z + .045, base + .065, floor + 1.50, timber, .012))
    parts.append(beam("Produce scale oak beam", (x - .42, floor + 1.48, z),
                      (x + .42, floor + 1.48, z), .085, .075, timber))
    parts.append(beam("Produce scale pivot axle", (x, floor + 1.42, z - .11),
                      (x, floor + 1.42, z + .11), .044, .044, iron))
    for side in (-1, 1):
        px = x + side * pan_offset
        for pz in (z - .09, z + .09):
            parts.append(beam("Produce scale suspension chain", (px, floor + 1.45, pz),
                              (px, floor + 1.12, pz), .018, .018, iron))
        parts.append(beam("Produce scale pan crossbar", (px, floor + 1.12, z - .10),
                          (px, floor + 1.12, z + .10), .022, .022, iron))
        parts.append(turned("Produce scale clay pan", (px, floor + 1.08, z),
                            ((0, .19), (.035, .22), (.065, .16), (.075, .09)), 10, clay))
    # Two low-poly root vegetables make the action legible without new
    # textures or a collision-heavy pile of produce.
    parts.append(turned("Scale weighed turnip", (x - pan_offset, floor + 1.155, z),
                        ((0, .045), (.07, .105), (.16, .06), (.19, .012)), 8, stone))
    parts.append(turned("Scale weighed onion", (x - pan_offset, floor + 1.155, z + .07),
                        ((0, .035), (.065, .09), (.13, .048), (.16, .008)), 8, clay))
    parts.append(turned("Scale small counterweight", (x + pan_offset, floor + 1.155, z),
                        ((0, .045), (.07, .095), (.14, .055), (.17, .012)), 8, iron))
    return parts


def build():
    global COUNTER_FLOOR_Y, AWNING_MIN_CLEARANCE
    # A small local ground probe is sufficient here: the existing layout pins
    # both stalls to the same level market apron, but using the actual terrain
    # keeps the hanging fixture on the counter if the slope is revised.
    ground = town["terrain_probe"](ROOT / town["TERRAIN"])
    # terrain_probe imports a temporary mesh to sample the actual chapter
    # grade.  Remove both objects and orphaned datablocks before saving the
    # editable market master; the terrain is an input, not part of this source.
    bpy.data.orphans_purge(do_recursive=True)
    linen = town["material"]("HordePrivyLinen", (.82, .74, .58), .94)
    clay = town["material"]("HordeTownRoofClay", (.30, .14, .075), .90)
    timber = town["material"]("HordeTavernTimber", (.25, .13, .065), .87)
    iron = town["material"]("HordeHearthChar", (.06, .05, .04), .80)
    stone = town["material"]("HordeTownStone", (.34, .30, .22), .94)
    parts = []
    for stall in LAYOUT["stalls"]:
        floor = ground(*stall["centre"])
        parts.extend(awning(stall, floor, linen, clay, timber, iron))
    floor = ground(*LAYOUT["fixture"]["counterProbe"])
    COUNTER_FLOOR_Y = floor
    parts.extend(produce_scale(floor, timber, iron, clay, stone))
    bpy.context.view_layer.update()
    clearances = []
    for obj in parts:
        if "awning" not in obj.name.lower():
            continue
        for vertex in obj.data.vertices:
            point = obj.matrix_world @ vertex.co
            clearances.append(float(point.z - ground(point.x, -point.y)))
    if not clearances:
        raise ValueError("No awning vertices available for public-apron clearance sampling")
    AWNING_MIN_CLEARANCE = min(clearances)
    return parts


ROOT = Path.cwd()
COUNTER_FLOOR_Y = None
AWNING_MIN_CLEARANCE = None


def append_town_with_new_materials(parent_path, patch_path, output_path):
    """Append patch geometry, admitting the one bounded opaque linen row."""
    parent, blocks = town["read_glb"](parent_path)
    patch, patch_blocks = town["read_glb"](patch_path)
    target_node = next(node for node in parent["nodes"] if node["name"] == "BellwetherSolid")
    target_mesh = parent["meshes"][target_node["mesh"]]
    patch_mesh = patch["meshes"][0]
    names = {material["name"]: index for index, material in enumerate(parent["materials"])}
    patch_to_parent = []
    for material in patch["materials"]:
        name = material["name"]
        if name not in names:
            if name != "HordePrivyLinen":
                raise ValueError(f"Unexpected new market material: {name}")
            names[name] = len(parent["materials"])
            parent["materials"].append(material)
        patch_to_parent.append(names[name])
    added = 0
    for addition in patch_mesh["primitives"]:
        material_index = patch_to_parent[addition["material"]]
        target = next((primitive for primitive in target_mesh["primitives"]
                       if primitive["material"] == material_index), None)
        if target is None:
            target = {key: value for key, value in addition.items() if key not in {"attributes", "indices", "material"}}
            target["material"] = material_index
            target["attributes"] = {}
            for semantic, accessor in addition["attributes"].items():
                old = len(parent["accessors"])
                source_record = patch["accessors"][accessor]
                source_view = patch["bufferViews"][source_record["bufferView"]]
                data = town["read_accessor"](patch, patch_blocks, accessor)
                view = dict(source_view)
                view["byteOffset"] = 0
                view["byteLength"] = data.nbytes
                parent["bufferViews"].append(view)
                parent["accessors"].append(dict(source_record, bufferView=len(parent["bufferViews"]) - 1,
                                                 byteOffset=0))
                blocks.append(data.tobytes())
                target["attributes"][semantic] = old
            index_data = town["read_accessor"](patch, patch_blocks, addition["indices"])
            view = dict(patch["bufferViews"][patch["accessors"][addition["indices"]]["bufferView"]])
            view["byteOffset"] = 0
            view["byteLength"] = index_data.nbytes
            parent["bufferViews"].append(view)
            parent["accessors"].append(dict(patch["accessors"][addition["indices"]],
                                             bufferView=len(parent["bufferViews"]) - 1, byteOffset=0))
            blocks.append(index_data.tobytes())
            target["indices"] = len(parent["accessors"]) - 1
            target_mesh["primitives"].append(target)
            added += len(index_data) // 3
            continue
        old_vertices = parent["accessors"][target["attributes"]["POSITION"]]["count"]
        for semantic, accessor in target["attributes"].items():
            old_values = town["read_accessor"](parent, blocks, accessor)
            new_values = town["read_accessor"](patch, patch_blocks, addition["attributes"][semantic])
            town["write_accessor"](parent, blocks, accessor, np.concatenate((old_values, new_values)))
        old_indices = town["read_accessor"](parent, blocks, target["indices"])
        new_indices = town["read_accessor"](patch, patch_blocks, addition["indices"])
        town["write_accessor"](parent, blocks, target["indices"],
                                np.concatenate((old_indices, new_indices.astype(old_indices.dtype) + old_vertices)))
        added += len(new_indices) // 3
    town["save_glb"](output_path, parent, blocks)
    vertices = sum(parent["accessors"][primitive["attributes"]["POSITION"]]["count"]
                   for mesh in parent["meshes"] for primitive in mesh["primitives"])
    primitives = sum(len(mesh["primitives"]) for mesh in parent["meshes"])
    return added, vertices, primitives


def main(root, parent, output):
    global ROOT
    ROOT = root
    parent = Path(parent)
    output = Path(output)
    if output.exists() or town["sha"](parent) != PARENT_TOWN:
        raise ValueError("Use the current house-frontages town and a fresh output directory")
    manifest_path = parent.parent / "asset.manifest.json"
    if town["sha"](manifest_path) != PARENT_MANIFEST:
        raise ValueError("The parent manifest is not the current five-material town manifest")
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.data.orphans_purge(do_recursive=True)
    parts = build()
    output.mkdir(parents=True)
    master = output / "market-stalls.blend"
    bpy.ops.wm.save_as_mainfile(filepath=str(master), compress=True)
    geometry["join_parts"] (parts, "BellwetherMarketStalls")
    patch = output / "market-stalls.glb"
    bpy.ops.export_scene.gltf(filepath=str(patch), export_format="GLB", use_selection=True,
                              export_apply=True, export_normals=True, export_tangents=True,
                              export_animations=False)
    merged = output / parent.name
    added, vertices, primitives = append_town_with_new_materials(parent, patch, merged)
    source_doc, _ = town["read_glb"](parent)
    source_triangles = sum(source_doc["accessors"][p["indices"]]["count"] // 3
                           for mesh in source_doc["meshes"] for p in mesh["primitives"])
    manifest = json.loads(manifest_path.read_bytes())
    if not 0 < added <= 1200 or primitives != 7 or vertices > 120000:
        raise ValueError(f"Market stall layer exceeds budget: {added} triangles, {vertices} vertices, {primitives} primitives")
    manifest["budgets"].update(maxVertices=vertices, maxIndices=(source_triangles + added) * 3,
                                maxPrimitives=primitives, maxMaterials=6)
    manifest["lods"][0]["maxTriangles"] = source_triangles + added
    town["save_json"](output / "asset.manifest.json", manifest)
    header = output / "geometry.generated.h"
    header.write_text(
        "#pragma once\n#include <cstddef>\n\n"
        "// Generated by tools/author-bellwether-market-stalls.py.\n"
        "namespace horde::gameplay::bellwether {\n"
        f"inline constexpr std::size_t kMarketStallsSolidTriangles={added};\n"
        f"inline constexpr std::size_t kMarketStallsTownTriangles={source_triangles + added};\n"
        "} // namespace horde::gameplay::bellwether\n",
        encoding="utf-8", newline="\n")
    town["save_json"](output / "layout.json", LAYOUT)
    town["save_json"](output / "authoring-receipt.json", {
        "feature": "Two Bellwether market-stall fabric awnings and vegetable balance scale",
        "originalTownSha256": PARENT_TOWN,
        "originalManifestSha256": PARENT_MANIFEST,
        "recipeSha256": town["sha"](HERE),
        "blender": bpy.app.version_string,
        "addedSolidTriangles": added,
        "townVertices": vertices,
        "townTriangles": source_triangles + added,
        "counterProbeXZ": LAYOUT["fixture"]["counterProbe"],
        "counterFloorWorldY": COUNTER_FLOOR_Y,
        "counterTopWorldY": COUNTER_FLOOR_Y + .875,
        "minimumPublicHemClearanceAboveSampledTerrain": AWNING_MIN_CLEARANCE,
        "materialHandling": "Uses the five admitted town materials plus the already-admitted opaque HordePrivyLinen row for the awning bodies; HordeTownRoofClay supplies russet sewn bands, while iron/timber/clay/stone serve the closed ropes and produce scale.",
        "collisionNote": "Awnings and scale are closed opaque solids for the existing RT/collision intake; no walkable geometry or route faces are added.",
        "files": {p.name: town["sha"](p) for p in
                  (master, merged, output / "asset.manifest.json", header, output / "layout.json")},
    })
    print(f"Market stalls add {added} solid triangles; town total is {source_triangles + added} triangles.")


if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1:]
    if len(args) != 3:
        raise ValueError("Expected repository ROOT, pinned town GLB and fresh output directory")
    main(*(Path(arg).resolve() for arg in args))

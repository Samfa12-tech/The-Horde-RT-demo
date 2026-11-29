"""Rebuild Bellwether's worn lanes and open a passage in the market wall.

Blender 5.2 --background --factory-startup --python-exit-code 1
  --python tools/author-bellwether-route-joins.py -- ROOT PINNED_TOWN_DIR NEW_OUTPUT
"""

import json
import math
from pathlib import Path
import runpy
import sys

import bpy
import numpy as np


RECIPE = Path(__file__).resolve()
paths = runpy.run_path(str(RECIPE.with_name("author-bellwether-paths.py")))
town = paths["town_tools"]
mesh = paths["mesh_tools"]
SOURCE = Path("assets/models/world/source")
TOWN = "bellwether-tavern-v1.glb"
MANIFEST = "asset.manifest.json"
PINS = {
    TOWN: "0460b6372a3c56d73cdc91351493e0dbe5a54ae7c542fa1aee386e01ceed0d46",
    MANIFEST: "caa96d8746c4af9fe5fa5e8e86f7e416202ba418c453660d5eeafe638513a502",
}
PATH_MASTER = "bellwether-paths-v1/bellwether-paths.blend"
MARKET_MASTER = "bellwether-working-square-v1/working-square.blend"
MASTER_PINS = {
    PATH_MASTER: "265bbe349e2ce13e3934bb344094358d2225eae11880207f0fd49c9bc15feb61",
    MARKET_MASTER: "679df23e6aed3f15e8601e4e3d6aaf94bc3f06ea77a2840060024db9027a1ee9",
}


def load_objects(master, names):
    with bpy.data.libraries.load(str(master), link=False) as (source, selected):
        if not set(names).issubset(source.objects):
            raise ValueError(f"Expected named source objects in {master.name}")
        selected.objects = names
    return selected.objects


def object_points(obj):
    return [(v.co.x, v.co.z, -v.co.y) for v in obj.data.vertices]


def triangle_key(corners):
    return tuple(sorted(tuple(point) for point in corners))


def old_path_triangles(root):
    source = root / SOURCE / "bellwether-paths-v1/layout.json"
    names = [r["name"] for r in json.loads(source.read_bytes())["routes"]]
    faces = set()
    for obj in load_objects(root / SOURCE / PATH_MASTER, names):
        points = object_points(obj)
        obj.data.calc_loop_triangles()
        faces.update(triangle_key(points[i] for i in face.vertices) for face in obj.data.loop_triangles)
    if len(faces) != 704:
        raise ValueError("The original lane triangle roster changed.")
    return faces


def remove_old_surfaces(root, parent, output, removed_stones):
    doc, blocks = town["read_glb"](parent)
    read = town["read_accessor"]
    old_faces = old_path_triangles(root)
    old_stones = load_objects(root / SOURCE / MARKET_MASTER,
                              [f"Square market retaining edge stone {name}" for name in removed_stones])
    counts = {}
    for role in ("BellwetherSolid", "BellwetherWalkable"):
        node, = (entry for entry in doc["nodes"] if entry["name"] == role)
        primitive, = (p for p in doc["meshes"][node["mesh"]]["primitives"]
                      if doc["materials"][p["material"]]["name"] == "HordeTownStone")
        positions = read(doc, blocks, primitive["attributes"]["POSITION"])
        faces = read(doc, blocks, primitive["indices"]).reshape(-1, 3)
        if role == "BellwetherWalkable":
            removed = np.array([triangle_key(triangle) in old_faces for triangle in positions[faces]])
            if np.count_nonzero(removed) != len(old_faces):
                raise ValueError("The pinned town no longer contains all source lane faces.")
        else:
            removed = np.zeros(len(faces), dtype=bool)
            for stone in old_stones:
                points = set(object_points(stone))
                matches = np.array([tuple(point) in points for point in positions])[faces].all(axis=1)
                if np.count_nonzero(matches) != 12 or (matches & removed).any():
                    raise ValueError(f"The complete pinned stone could not be isolated: {stone.name}")
                removed |= matches
        counts[role] = int(np.count_nonzero(removed))
        kept = faces[~removed]
        # Keep only the remaining vertices for each role. New geometry reuses
        # the very same primitives, surface textures and collision roles.
        live, remap = np.unique(kept, return_inverse=True)
        for accessor in primitive["attributes"].values():
            town["write_accessor"](doc, blocks, accessor, read(doc, blocks, accessor)[live])
        town["write_accessor"](doc, blocks, primitive["indices"], remap.astype(faces.dtype).reshape(-1, 1))
    town["save_glb"](output, doc, blocks)
    return counts


def rounded_route(route):
    stations = [np.array(station) for station in route["stations"]]
    sections = [stations[0]]
    for a, b, c in zip(stations, stations[1:], stations[2:]):
        # Round only the immediate corner. Survey anchors such as the forest
        # opening and ramp remain on the same alignment on either side.
        before = min(.22, 1.6 / math.dist(a[:2], b[:2]))
        after = min(.22, 1.6 / math.dist(b[:2], c[:2]))
        start, end = b + before * (a - b), b + after * (c - b)
        sections.extend([start, (start + 2*b + end) / 4, end])
    sections.append(stations[-1])
    # Preserve the irregular shoulder at a finer scale than the original
    # ribbons. The same terrain clipping supplies the physical surface.
    worn = []
    for a, b in zip(sections, sections[1:]):
        count = math.ceil(math.dist(a[:2], b[:2]) / 2.05)
        worn.extend(a + (b - a) * i / count for i in range(count))
    worn.append(sections[-1])
    return dict(route, stations=worn)


def main(root, parent, output):
    sha = town["sha"]
    terrain = root / town["TERRAIN"]
    if (output.exists() or sha(terrain) != town["TERRAIN_HASH"] or
        any(sha(parent / name) != digest for name, digest in PINS.items()) or
        any(sha(root / SOURCE / name) != digest for name, digest in MASTER_PINS.items())):
        raise ValueError("Use the pinned town, terrain, source masters and a fresh output folder.")
    layout_file = root / SOURCE / "bellwether-route-joins-v1/layout.json"
    layout = json.loads(layout_file.read_bytes())
    output.mkdir(parents=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    trimmed = output / "town-without-old-lanes.glb"
    removed = remove_old_surfaces(root, parent / TOWN, trimmed, layout["removedMarketStones"])
    bpy.ops.wm.read_factory_settings(use_empty=True)
    routes = [rounded_route(route) for route in layout["routes"]]
    # Existing branches such as the store and house approaches were fitted at
    # 18 mm. Keep the shared grade and separate overlap at their stone seams.
    fitted = paths["fit_routes"](terrain, routes)
    stone = town["material"]("HordeTownStone", (.30, .27, .23), .9)
    parts = [paths["make_part"](route["name"],
             ([(x, y + .001, z) for x, y, z in triangle] for triangle in triangles), stone)
             for route, triangles in zip(routes, fitted, strict=True)]
    # The authored stations are the editable source of the fitted mesh.
    patch = output / "route-joins.glb"
    mesh["join_parts"](parts, "BellwetherFootpaths")
    bpy.ops.export_scene.gltf(filepath=str(patch), export_format="GLB", use_selection=True,
                             export_apply=True, export_normals=True, export_tangents=True, export_animations=False)
    paths["write_planar_tangents"](patch)
    runtime = output / TOWN
    added, vertices, primitives = town["join_town"](trimmed, patch, runtime, node_name="BellwetherWalkable")
    ground_delta = added - removed["BellwetherWalkable"]
    solid_removed = removed["BellwetherSolid"]
    if not 0 < ground_delta < 1500 or primitives != 6:
        raise ValueError(f"Unexpected route geometry inventory: {ground_delta}, {primitives}")
    manifest = json.loads((parent / MANIFEST).read_bytes())
    delta = ground_delta - solid_removed
    manifest["budgets"].update(maxVertices=vertices,
                               maxIndices=manifest["budgets"]["maxIndices"] + delta * 3)
    manifest["lods"][0]["maxTriangles"] += delta
    town["save_json"](output / MANIFEST, manifest)
    header = output / "geometry.generated.h"
    header.write_text("#pragma once\n#include <cstddef>\n\n"
                      "// Generated by tools/author-bellwether-route-joins.py.\n"
                      "namespace horde::gameplay::bellwether {\n"
                      f"inline constexpr std::size_t kRouteJoinsSolidRemoved={solid_removed};\n"
                      f"inline constexpr std::size_t kRouteJoinsGroundAdded={ground_delta};\n"
                      "}\n", encoding="utf-8", newline="\n")
    town["save_json"](output / "authoring-receipt.json", dict(
        parentSha256=PINS, terrainSha256=sha(terrain), sourceSha256=MASTER_PINS,
        recipeSha256=sha(RECIPE), layoutSha256=sha(layout_file), blender=bpy.app.version_string,
        removedTriangles=removed, replacementPathTriangles=added, townVertices=vertices,
        files={file.name: sha(file) for file in (header, runtime, output / MANIFEST)}))


if __name__ == "__main__":
    main(*(Path(argument).resolve() for argument in sys.argv[sys.argv.index("--") + 1:]))

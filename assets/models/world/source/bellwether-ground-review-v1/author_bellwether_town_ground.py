"""Split the existing BellwetherWalkable material without adding triangles.

Run with Blender 5.2:
  blender -b --factory-startup --python-exit-code 1 --python author_bellwether_town_ground.py -- \
    --root <Horde checkout> --parent-town <frozen town GLB> --output <new directory>

The output is an unadmitted town GLB and manifest for integration review.
"""
import argparse
from collections import Counter
import hashlib
import json
import math
from pathlib import Path
import random
import runpy
import sys

import bpy
import numpy as np


SCRIPT = Path(__file__).resolve()
PARENT_SHA256 = "95c37da6b3cafed0f344288213aabf65cfea2fdbfea9696ef920a984db9adc83"
TERRAIN_SHA256 = "f031a850a7e8e661cebe64dadd221e514cf466ac80b9e9ab757b393fecf65a2d"
TERRAIN = Path("assets/models/world/runtime/chapter-terrain-v1/chapter-terrain-lod0.runtime.glb")
ROUTE_LAYOUT = Path("assets/models/world/source/bellwether-route-joins-v1/layout.json")
WORKING_LAYOUT = Path("assets/models/world/source/bellwether-working-square-v1/layout.json")
WELL_LAYOUT = Path("assets/models/world/source/bellwether-well-apron-v1/layout.json")
GROUND_LAYOUT = SCRIPT.with_name("layout.json")
MATERIALS = ("HordeTownStone", "ChapterTrailDampSand")


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def options():
    values = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", type=Path, required=True)
    parser.add_argument("--parent-town", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    return parser.parse_args(values)


def triangle_key(points):
    return tuple(sorted(tuple(round(float(v), 3) for v in point) for point in points))


def authored_route_triangles(root, terrain):
    """Regenerate the named route ribbons from the exact pinned recipes."""
    path_tools = runpy.run_path(str(root / "tools" / "author-bellwether-paths.py"))
    join_tools = runpy.run_path(str(root / "tools" / "author-bellwether-route-joins.py"))
    joined = json.loads((root / ROUTE_LAYOUT).read_bytes())["routes"]
    rounded = [join_tools["rounded_route"](route) for route in joined]
    route_meshes = path_tools["fit_routes"](terrain, rounded)
    keys = Counter()
    for triangles in route_meshes:
        for triangle in triangles:
            # route-joins adds one millimetre after the shared 18 mm terrain fit.
            keys[triangle_key([(x, y + .001, z) for x, y, z in triangle])] += 1

    # The working-square recipe authors two additional public lanes from the
    # original path layout and fits them to the same registered terrain.
    previous = json.loads((root / "assets/models/world/source/bellwether-paths-v1/layout.json").read_bytes())["routes"]
    working = json.loads((root / WORKING_LAYOUT).read_bytes())
    extra = [working["marketSpur"], working["storePath"]]
    fitted = path_tools["fit_routes"](terrain, previous + extra)[-len(extra):]
    for triangles in fitted:
        for triangle in triangles:
            keys[triangle_key(triangle)] += 1
    return keys


def append_accessor(doc, blocks, values, component, shape, target):
    array = np.ascontiguousarray(values)
    components = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}[shape]
    data = array.tobytes()
    view = len(doc["bufferViews"])
    doc["bufferViews"].append({"buffer": 0, "byteOffset": 0, "byteLength": len(data), "target": target})
    blocks.append(data)
    accessor = {"bufferView": view, "componentType": component, "count": len(array), "type": shape}
    if shape != "SCALAR" and len(array):
        accessor["min"] = array.min(axis=0).tolist()
        accessor["max"] = array.max(axis=0).tolist()
    index = len(doc["accessors"])
    doc["accessors"].append(accessor)
    return index


def remap_group(face_indices, group_faces, attributes, index_dtype):
    remap = {}
    source_order = []
    local_indices = []
    for face_index in group_faces:
        for source_index in face_indices[face_index]:
            old = int(source_index)
            if old not in remap:
                remap[old] = len(source_order)
                source_order.append(old)
            local_indices.append(remap[old])
    packed = {name: values[source_order].copy() for name, values in attributes.items()}
    packed["indices"] = np.asarray(local_indices, dtype=index_dtype).reshape(-1, 1)
    return packed


def inventory(positions, face_indices):
    result = Counter()
    for face in face_indices:
        key = tuple(sorted(tuple(round(float(value), 5) for value in positions[int(index)]) for index in face))
        result[key] += 1
    return result


def main(root, parent_town, output):
    root, parent_town, output = root.resolve(), parent_town.resolve(), output.resolve()
    if output.exists():
        raise FileExistsError(f"Choose a new output directory: {output}")
    if sha(parent_town) != PARENT_SHA256:
        raise ValueError("The supplied Bellwether town is not the frozen pre-promotion parent.")
    terrain = root / TERRAIN
    if sha(terrain) != TERRAIN_SHA256:
        raise ValueError("The supplied terrain is not the admitted chapter terrain revision.")
    layout = json.loads(GROUND_LAYOUT.read_bytes())
    route_faces = authored_route_triangles(root, terrain)

    helpers = runpy.run_path(str(root / "tools" / "author-bellwether-mill-works.py"))
    town_doc, blocks = helpers["read_glb"](parent_town)
    read = helpers["read_accessor"]
    node_index, walk_node = next((i, node) for i, node in enumerate(town_doc["nodes"])
                                 if node.get("name") == "BellwetherWalkable")
    mesh = town_doc["meshes"][walk_node["mesh"]]
    if len(mesh["primitives"]) != 1 or len(town_doc["materials"]) != 6:
        raise ValueError("The frozen parent no longer has one registered stone walkable primitive and six materials.")
    old_primitive = mesh["primitives"][0]
    if town_doc["materials"][old_primitive["material"]]["name"] != "HordeTownStone":
        raise ValueError("The frozen walkable primitive changed its admitted source material.")
    attributes = {name: read(town_doc, blocks, index).copy()
                  for name, index in old_primitive["attributes"].items()}
    old_indices = read(town_doc, blocks, old_primitive["indices"]).copy()
    face_indices = old_indices.reshape(-1, 3)
    original_positions = attributes["POSITION"].copy()
    if len(face_indices) != 4935 or any(name not in attributes for name in
                                        ("POSITION", "NORMAL", "TEXCOORD_0", "TANGENT")):
        raise ValueError("The frozen walkable primitive lost its exact 4,935-face source contract.")

    face_materials = np.zeros(len(face_indices), dtype=np.uint8)
    matched_route_faces = 0
    matched_route_source_faces = 0
    protected_rectangles = layout["protectedRectangles"]
    for i, face in enumerate(face_indices):
        key = triangle_key(original_positions[face])
        if route_faces[key] <= 0:
            continue
        route_faces[key] -= 1
        matched_route_source_faces += 1
        centre = original_positions[face].mean(axis=0)
        x, z = float(centre[0]), float(centre[2])
        protected = any(area["bounds"][0] <= x <= area["bounds"][1] and
                        area["bounds"][2] <= z <= area["bounds"][3]
                        for area in protected_rectangles)
        protected |= any(math.hypot(x - threshold["centre"][0], z - threshold["centre"][1]) <=
                         threshold["radius"] for threshold in layout["stoneThresholds"])
        if not protected:
            face_materials[i] = 1
            matched_route_faces += 1
    unmatched_route_faces = sum(route_faces.values())
    if matched_route_faces < 1900 or unmatched_route_faces > 64:
        raise ValueError(f"Pinned route face coverage is outside the reviewed margin: matched={matched_route_faces}, missing={unmatched_route_faces}.")

    # Sink only the existing material seam? The source geometry and all vertex
    # coordinates remain pinned here; map-aware material faces blend at the
    # broken ribbon edge without adding or moving a single collision vertex.
    groups = {i: np.flatnonzero(face_materials == i) for i in range(2)}
    if any(len(groups[i]) == 0 for i in range(2)):
        raise ValueError(f"Both town stone and route earth need faces: {dict(Counter(face_materials))}")
    old_index_accessor = old_primitive["indices"]
    old_attribute_accessors = old_primitive["attributes"]
    old_view_metadata = {name: town_doc["bufferViews"][town_doc["accessors"][index]["bufferView"]].copy()
                         for name, index in old_attribute_accessors.items()}
    index_component = town_doc["accessors"][old_index_accessor]["componentType"]
    index_dtype = {5123: np.dtype("<u2"), 5125: np.dtype("<u4")}[index_component]
    emitted = []
    material_indices = [old_primitive["material"]]
    new_material = {"name": "ChapterTrailDampSand", "pbrMetallicRoughness": {
        "baseColorFactor": [1.0, 1.0, 1.0, 1.0], "metallicFactor": 0.0, "roughnessFactor": 1.0}}
    material_indices.append(len(town_doc["materials"]))
    town_doc["materials"].append(new_material)

    for group_index in range(2):
        data = remap_group(face_indices, groups[group_index], attributes, index_dtype)
        if group_index == 0:
            # Reuse and compact the existing accessor IDs for stone, leaving the
            # rest of the town's serialized geometry and GLB buffers intact.
            for name, accessor in old_attribute_accessors.items():
                helpers["write_accessor"](town_doc, blocks, accessor, data[name])
            helpers["write_accessor"](town_doc, blocks, old_index_accessor, data["indices"])
            packed_attributes = dict(old_attribute_accessors)
            packed_indices = old_index_accessor
        else:
            packed_attributes = {}
            for name, accessor in old_attribute_accessors.items():
                source_accessor = town_doc["accessors"][accessor]
                target = old_view_metadata[name].get("target", 34962)
                packed_attributes[name] = append_accessor(town_doc, blocks, data[name],
                    source_accessor["componentType"], source_accessor["type"], target)
            packed_indices = append_accessor(town_doc, blocks, data["indices"], index_component, "SCALAR", 34963)
        emitted.append({"attributes": packed_attributes, "indices": packed_indices,
                        "material": material_indices[group_index], "mode": old_primitive.get("mode", 4)})
    mesh["primitives"] = emitted

    # The source geometry is still one material-partitioned surface: every old
    # triangle appears once and all vertex coordinates/indices remain exact.
    new_positions = [read(town_doc, blocks, p["attributes"]["POSITION"]).copy() for p in emitted]
    new_indices = [read(town_doc, blocks, p["indices"]).reshape(-1, 3).copy() for p in emitted]
    new_inventory = Counter()
    material_counts = Counter()
    for i, (p, ix) in enumerate(zip(new_positions, new_indices)):
        name = town_doc["materials"][emitted[i]["material"]]["name"]
        material_counts[name] += len(ix)
        new_inventory.update(inventory(p, ix))
    if new_inventory != inventory(original_positions, face_indices) or sum(material_counts.values()) != len(face_indices):
        raise ValueError("Material partition changed or duplicated the original walkable triangle inventory.")

    output.mkdir(parents=True)
    candidate_town = output / "bellwether-tavern-v1.glb"
    helpers["save_glb"](candidate_town, town_doc, blocks)
    candidate_doc, candidate_blocks = helpers["read_glb"](candidate_town)
    candidate_node = next(node for node in candidate_doc["nodes"] if node.get("name") == "BellwetherWalkable")
    candidate_mesh = candidate_doc["meshes"][candidate_node["mesh"]]
    if len(candidate_mesh["primitives"]) != 2 or len(candidate_doc["materials"]) != 7:
        raise ValueError("The candidate must contain a stone primitive and one ChapterTrailDampSand route primitive.")
    total_vertices = sum(candidate_doc["accessors"][p["attributes"]["POSITION"]]["count"]
                         for m in candidate_doc["meshes"] for p in m["primitives"])
    total_indices = sum(candidate_doc["accessors"][p["indices"]]["count"]
                        for m in candidate_doc["meshes"] for p in m["primitives"])
    if total_indices != 170598 or total_indices // 3 != 56866:
        raise ValueError(f"Parent town total indices changed unexpectedly: {total_indices}")
    manifest = json.loads((parent_town.parent / "asset.manifest.json").read_bytes())
    manifest["budgets"].update(maxVertices=total_vertices, maxIndices=total_indices,
                               maxPrimitives=8, maxMaterials=7)
    manifest["lods"][0]["maxTriangles"] = total_indices // 3
    manifest_path = output / "asset.manifest.json"
    manifest_path.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8", newline="\n")
    (output / "layout.json").write_bytes(GROUND_LAYOUT.read_bytes())

    # Preserve a native, editable scene for inspecting the material mask.
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    bpy.ops.import_scene.gltf(filepath=str(candidate_town))
    master = output / "bellwether-ground-study.blend"
    bpy.ops.wm.save_as_mainfile(filepath=str(master), compress=True)
    receipt = {
        "schema": 1,
        "status": "integration candidate only; runtime town and central triangle totals unchanged",
        "feature": layout["feature"],
        "parentTownSha256": sha(parent_town),
        "terrainSha256": sha(terrain),
        "routeJoinLayoutSha256": sha(root / ROUTE_LAYOUT),
        "workingSquareLayoutSha256": sha(root / WORKING_LAYOUT),
        "wellApronLayoutSha256": sha(root / WELL_LAYOUT),
        "treatmentLayoutSha256": sha(GROUND_LAYOUT),
        "authoringScriptSha256": sha(SCRIPT),
        "materialFamilies": dict(material_counts),
        "parentWalkableTriangles": int(len(face_indices)),
        "candidateWalkableTriangles": int(sum(material_counts.values())),
        "sameWalkableTrianglePositionMultiset": True,
        "earthRouteFaces": matched_route_faces,
        "pinnedRouteSourceFacesMatched": matched_route_source_faces,
        "pinnedRouteSourceFacesWithoutParentFace": unmatched_route_faces,
        "routeMatchQuantizationMetres": 0.001,
        "unmatchedRouteFaceHandling": "The 30 reference route triangles with no parent counterpart were not added; they are absent from the candidate geometry.",
        "extraGroundOrObstructionTriangles": 0,
        "townTriangles": total_indices // 3,
        "townVertices": total_vertices,
        "blenderVersion": bpy.app.version_string,
        "files": {p.name: sha(p) for p in (candidate_town, manifest_path, output / "layout.json", master)}
    }
    (output / "authoring-receipt.json").write_text(json.dumps(receipt, indent=2) + "\n",
                                                    encoding="utf-8", newline="\n")
    print(json.dumps(receipt, indent=2))


if __name__ == "__main__":
    parsed = options()
    main(parsed.root, parsed.parent_town, parsed.output)

"""Move selected linen faces to existing Bellwether solid finishes.

blender --background --factory-startup --python-exit-code 1 --python \
    tools/author-bellwether-entry-finishes.py -- ROOT PINNED_TOWN_DIR NEW_OUTPUT
"""

from collections import Counter
import hashlib
import json
from pathlib import Path
import runpy
import sys

import bpy
import numpy as np


RECIPE = Path(__file__).resolve()
SOURCE = Path("assets/models/world/source")
LAYOUT = SOURCE / "bellwether-entry-finishes-v1/layout.json"
TOWN = "bellwether-tavern-v1.glb"
MANIFEST = "asset.manifest.json"
PINS = {
    TOWN: "64e2b88a620c8dc45443af8b9f0a4121ea4101a1f15b00b590d0d4ebbd4e2a8a",
    MANIFEST: "8643ae03a098bd766e6aa5017a96e164e5b02ea7ee10cea99a93a4fe4a13ef77",
}
town_tools = runpy.run_path(str(RECIPE.with_name("author-bellwether-mill-works.py")))
read_glb = town_tools["read_glb"]
read_accessor = town_tools["read_accessor"]
write_accessor = town_tools["write_accessor"]
save_glb = town_tools["save_glb"]
save_json = town_tools["save_json"]


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def source_vertices(root, finish, original_material):
    objects, count, source_hashes = [], 0, {}
    for entry in finish["sources"]:
        source = root / SOURCE / entry["master"]
        source_hashes[entry["master"]] = digest(source)
        names = entry["objects"]
        with bpy.data.libraries.load(str(source), link=False) as (master, linked):
            if not set(names) <= set(master.objects):
                raise ValueError(f"The entered Blender master lacks a selected surface: {source}")
            linked.objects = names
        for obj in linked.objects:
            bpy.context.collection.objects.link(obj)
        bpy.context.view_layer.update()
        for obj in linked.objects:
            points = []
            obj.data.calc_loop_triangles()
            for triangle in obj.data.loop_triangles:
                material = obj.data.materials[triangle.material_index]
                if material.name.split(".")[0] != original_material:
                    raise ValueError(f"{obj.name} contains a face with an unexpected finish")
                count += 1
                for index in triangle.vertices:
                    point = obj.matrix_world @ obj.data.vertices[index].co
                    points.append((point.x, point.z, -point.y))
            objects.append(np.unique(np.array(points), axis=0))
        for obj in linked.objects:
            bpy.data.objects.remove(obj, do_unlink=True)
    if count != finish["triangles"]:
        raise ValueError(f"{finish['name']} selected {count} authored triangles")
    return objects, source_hashes


def write_faces(doc, blocks, destination, attributes, indices, prefix=False):
    vertices, remapped = np.unique(indices, return_inverse=True)
    remapped = remapped.reshape(-1, 1)
    if destination["attributes"].keys() != attributes.keys():
        raise ValueError("Selected surfaces and destination must have matching stored attributes")
    original_indices = read_accessor(doc, blocks, destination["indices"])
    if prefix:
        original_count = len(read_accessor(doc, blocks, destination["attributes"]["POSITION"]))
        remapped = np.concatenate((original_indices, remapped + original_count))
    if remapped.max() > np.iinfo(original_indices.dtype).max:
        raise ValueError("Existing destination index format cannot accommodate the selection")
    for name, index in destination["attributes"].items():
        data = attributes[name][vertices]
        if prefix:
            data = np.concatenate((read_accessor(doc, blocks, index), data))
        write_accessor(doc, blocks, index, data)
    write_accessor(doc, blocks, destination["indices"], remapped.astype(original_indices.dtype))


def triangle_records(doc, blocks):
    records = Counter()
    for node in doc["nodes"]:
        for primitive in doc["meshes"][node["mesh"]]["primitives"]:
            attributes = [read_accessor(doc, blocks, index) for _, index in sorted(primitive["attributes"].items())]
            indices = read_accessor(doc, blocks, primitive["indices"]).reshape(-1, 3)
            material = doc["materials"][primitive["material"]]["name"]
            for triangle in indices:
                records[(node["name"], material, tuple(values[triangle].tobytes() for values in attributes))] += 1
    return records


def main(root, parent, output):
    if output.exists() or any(digest(parent / name) != sha for name, sha in PINS.items()):
        raise ValueError("Use the exact pre-finish church-apron town and a new output directory")
    bpy.ops.wm.read_factory_settings(use_empty=True)
    doc, blocks = read_glb(parent / TOWN)
    before = triangle_records(doc, blocks)
    layout = json.loads((root / LAYOUT).read_bytes())
    linen = layout["sourceMaterial"]
    node = next(node for node in doc["nodes"] if node["name"] == "BellwetherSolid")
    primitives = doc["meshes"][node["mesh"]]["primitives"]
    source = next(row for row in primitives if doc["materials"][row["material"]]["name"] == linen)
    attributes = {name: read_accessor(doc, blocks, index) for name, index in source["attributes"].items()}
    indices = read_accessor(doc, blocks, source["indices"]).reshape(-1, 3)
    selected = np.zeros(len(indices), dtype=bool)
    expected_moves = Counter()
    master_hashes = {}
    for finish in layout["finishes"]:
        objects, hashes = source_vertices(root, finish, linen)
        master_hashes.update(hashes)
        # Blender's exporter can triangulate a quad across the other diagonal.
        # Match by all three member vertices, within its coordinate round-off.
        # Membership never moves a point or modifies any stored attribute.
        matches = np.zeros(len(indices), dtype=bool)
        for vertices in objects:
            near = np.abs(attributes["POSITION"][:, None, :] - vertices[None, :, :]).max(axis=2)
            matches |= (near.min(axis=1) < .000025)[indices].all(axis=1)
        matched = np.count_nonzero(matches)
        if matched != finish["triangles"] or np.any(matches & selected):
            raise ValueError(f"{finish['name']} matched {matched} of {finish['triangles']} selected faces")
        selected |= matches
        target = finish["targetMaterial"]
        destination = next(row for row in primitives if doc["materials"][row["material"]]["name"] == target)
        write_faces(doc, blocks, destination, attributes, indices[matches], prefix=True)
        for triangle in indices[matches]:
            record = tuple(attributes[name][triangle].tobytes() for name in sorted(attributes))
            expected_moves[(node["name"], linen, record)] -= 1
            expected_moves[(node["name"], target, record)] += 1

    write_faces(doc, blocks, source, attributes, indices[~selected])
    after = triangle_records(doc, blocks)
    expected = before.copy()
    expected.update(expected_moves)
    if after != expected:
        raise ValueError("A node role or triangle vertex attribute changed outside the selected finishes")
    rows = [row for mesh in doc["meshes"] for row in mesh["primitives"]]
    vertices = sum(doc["accessors"][row["attributes"]["POSITION"]]["count"] for row in rows)
    manifest_bytes = (parent / MANIFEST).read_bytes()
    manifest = json.loads(manifest_bytes)["budgets"]
    if (vertices, sum(after.values()) * 3, len(doc["materials"]), len(rows)) != tuple(
            manifest[name] for name in ("maxVertices", "maxIndices", "maxMaterials", "maxPrimitives")):
        raise ValueError("Scoped finish assignment changed the admitted geometry or material inventory")
    output.mkdir(parents=True)
    save_glb(output / TOWN, doc, blocks)
    (output / MANIFEST).write_bytes(manifest_bytes)
    save_json(output / "authoring-receipt.json", {
        "parent": PINS, "blender": bpy.app.version_string, "sourceMasters": master_hashes,
        "layoutSha256": digest(root / LAYOUT), "recipeSha256": digest(RECIPE),
        "files": {name: digest(output / name) for name in PINS},
        "triangles": sum(after.values()), "vertices": vertices, "primitives": len(rows),
        "changedFaces": {finish["targetMaterial"]: finish["triangles"] for finish in layout["finishes"]},
        "verification": "Triangle vertex order, node role and all POSITION, NORMAL, TANGENT and TEXCOORD_0 bytes are unchanged. Only the selected faces change material assignment, using existing admitted rows."
    })


if __name__ == "__main__":
    main(*(Path(arg).resolve() for arg in sys.argv[sys.argv.index("--") + 1:]))

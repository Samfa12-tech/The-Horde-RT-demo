"""Build and preview candidate middle-distance crowns with the existing GLB contracts.

Invoke with Blender in background mode. The output directory must be new.
The original trunk, roots, contacts, materials, texture payloads and
triangle counts are retained exactly.
"""
import argparse
import importlib.util
import json
import math
import struct
import sys
from pathlib import Path

RECIPE = Path(__file__).resolve().parent.parent / "forest-surroundings-v1/author.py"
SPEC = importlib.util.spec_from_file_location("woodland_recipe", RECIPE)
woodland = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(woodland)
add, sub, mul = woodland.add, woodland.sub, woodland.mul


def accessor_bytes(document, binary, index):
    accessor = document["accessors"][index]
    view = document["bufferViews"][accessor["bufferView"]]
    offset = view.get("byteOffset", 0)
    return binary[offset:offset + view["byteLength"]]


def component_center(points):
    return tuple(sum(p[i] for p in points) / len(points) for i in range(3))


def build_crown(wood, pine):
    # The existing three five-vertex rings define the unchanged trunk. New
    # grouped boughs reuse the original branch mesh sizes and attach to it.
    branch_count, fan_count = (20, 7) if pine else (14, 10)
    branch_mesh = woodland.Mesh()
    foliage = woodland.Mesh()
    trunk = [component_center(wood[i:i+5]) for i in (0, 5, 10)]
    height = trunk[-1][1]
    layers = [(3,.28,3.12),(3,.38,2.90),(3,.48,2.56),(3,.59,2.22),(3,.69,1.72),(3,.79,1.32),
              (1,.87,.96),(1,.94,.69)] if pine else [(3,.41,2.03),(4,.50,2.49),(4,.63,2.28),(3,.80,1.38)]
    branches = []
    for tier, (count, elevation, radius) in enumerate(layers):
        for limb in range(count):
            angle = tier * 2.39996 + limb * math.tau / count + .17 * math.sin(limb * 2.5 + tier)
            y = height * elevation + .32 * math.sin(tier * 2.3 + limb * 2.1)
            low, high = next((a, b) for a, b in zip(trunk, trunk[1:]) if a[1] <= y <= b[1])
            base = add(low, mul(sub(high, low), (y - low[1]) / (high[1] - low[1])))
            length = radius * (1 + .12 * math.sin(limb * 2.51 + tier * 1.5))
            dy = (.43 + .29 * math.sin(limb + tier)) if pine else (1.8 + .41 * math.sin(limb * 2.28 + tier))
            tip = add(base, (length * math.cos(angle), dy, length * math.sin(angle)))
            middle = add(base, (.54 * (tip[0] - base[0]), -.12 + dy * .34, .50 * (tip[2] - base[2])))
            branch_mesh.tube((base, middle, tip), (.072 if pine else .083, .038, .008), 3)
            branches.append((base, middle, tip))
    assert len(branches) == branch_count
    for level, (base, middle, tip) in enumerate(branches):
        direction = woodland.unit(sub(tip, base))
        across = woodland.unit(woodland.cross(direction, (0, 1, 0)))
        progress = level / branch_count
        for fan in range(fan_count):
            t = .16 + .77 * fan / (fan_count - 1)
            f = t * 2
            anchor = add(base, mul(sub(middle, base), f)) if t < .5 else add(middle, mul(sub(tip, middle), f - 1))
            side = (-1, 1, 0)[fan % 3]
            sweep = (.49 - progress * .16) if pine else .68
            axis = woodland.unit(add(add(direction, mul(across, side * sweep)),
                                     (0, -.15 + .08 * (fan % 4), 0)))
            # The rear half of each lens stays embedded in its branch. Vary
            # height, roll and width across the skirt to keep an uneven edge.
            length = (1.14 + .47 * math.sin(t * math.pi)) if pine else (1.03 + .34 * math.sin(t * math.pi))
            if fan == fan_count - 1:
                length *= .74
            width = (.48 + .28 * math.sin(t * math.pi)) if pine else (.52 + .24 * math.sin(t * math.pi))
            length *= 1 - .20 * progress
            width *= 1 - .12 * progress
            center = add(anchor, mul(axis, length * .14))
            thickness = (.23 + .36 * math.sin(t * math.pi)) if pine else (.29 + .22 * math.sin(t * math.pi))
            roll = .53 * math.sin(level * 1.77 + fan * 2.43)
            foliage.lens(center, axis, length, width, thickness, roll)
    return branch_mesh, foliage


def candidate(species, original):
    document, binary = woodland.unpack(original)
    bark, foliage = document["meshes"][0]["primitives"]
    wood = list(struct.iter_unpack("<fff", accessor_bytes(document, binary, bark["attributes"]["POSITION"])))
    branches, crown = build_crown(wood, species == "pine")
    payload = bytearray(binary)
    trunk_vertices = len(wood) - len(branches.positions)
    prefix_sizes = {}

    def replace_tail(index, replacement):
        accessor = document["accessors"][index]
        view = document["bufferViews"][accessor["bufferView"]]
        original = accessor_bytes(document, binary, index)
        assert len(replacement) <= len(original)
        prefix_size = len(original) - len(replacement)
        prefix_sizes[index] = prefix_size
        data = original[:prefix_size] + replacement
        offset = view.get("byteOffset", 0)
        payload[offset:offset + len(data)] = data
        if accessor["type"] == "VEC3":
            rows = list(struct.iter_unpack("<fff", data))
            accessor["min"] = [min(row[i] for row in rows) for i in range(3)]
            accessor["max"] = [max(row[i] for row in rows) for i in range(3)]

    for primitive, mesh, first_vertex in ((bark, branches, trunk_vertices), (foliage, crown, 0)):
        for name, values in mesh.arrays().items():
            index = primitive["attributes"][name]
            assert document["accessors"][index]["count"] == first_vertex + len(values)
            replace_tail(index, b"".join(struct.pack("<" + "f" * len(row), *row) for row in values))
        replace_tail(primitive["indices"], b"".join(
            struct.pack("<III", *(first_vertex + index for index in face)) for face in mesh.faces))
    for index in (*bark["attributes"].values(), bark["indices"]):
        count = prefix_sizes[index]
        assert accessor_bytes(document, payload, index)[:count] == accessor_bytes(document, binary, index)[:count]
    for image in document["images"]:
        view = document["bufferViews"][image["bufferView"]]
        start = view.get("byteOffset", 0)
        assert payload[start:start + view["byteLength"]] == binary[start:start + view["byteLength"]]
    data = json.dumps(document, separators=(",", ":"), allow_nan=False).encode()
    data += b" " * (-len(data) % 4)
    result = struct.pack("<III", 0x46546c67, 2, 28 + len(data) + len(payload))
    result += struct.pack("<II", len(data), 0x4e4f534a) + data
    result += struct.pack("<II", len(payload), 0x004e4942) + payload
    return result, {
        "sourceSha256": woodland.sha(original),
        "candidateSha256": woodland.sha(result),
        "vertices": len(wood) + len(crown.positions),
        "triangles": document["accessors"][bark["indices"]]["count"] // 3 + len(crown.faces),
        "primitives": 2,
        "unchangedTrunkRootsAndTextureBytes": True,
        "preservedTrunkRootVertices": trunk_vertices,
        "branches": branches.components,
        "closedAttachedSprays": crown.components,
    }


def preview(output, assets):
    import bpy
    from mathutils import Vector

    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    for position, path in zip((-15, -5, 5, 15), assets):
        before = set(scene.objects)
        bpy.ops.import_scene.gltf(filepath=str(path))
        objects = [obj for obj in scene.objects if obj not in before]
        for obj in objects:
            if not obj.parent:
                obj.location.x += position
        meshes = [obj.data for obj in objects if obj.type == "MESH"]
        assert meshes and sum(len(mesh.polygons) for mesh in meshes) in (1390, 1474)
    scene.world = bpy.data.worlds.new("Comparison lighting")
    scene.world.use_nodes = True
    background = scene.world.node_tree.nodes.get("Background")
    background.inputs["Color"].default_value = (.40,.46,.50,1)
    background.inputs["Strength"].default_value = .7
    bpy.ops.object.light_add(type="SUN", rotation=(.40, -.55, -.30))
    bpy.context.object.data.energy = 2.4
    bpy.ops.object.camera_add()
    camera = bpy.context.object
    scene.camera = camera
    camera.data.type = "ORTHO"
    camera.data.ortho_scale = 44
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 12
    scene.cycles.use_denoising = True
    scene.render.resolution_x = 1080
    scene.render.resolution_y = 430
    scene.render.resolution_percentage = 100
    for name, position in (("front", (0, -40, 12)), ("back", (0, 40, 11))):
        camera.location = position
        camera.rotation_euler = (Vector((0, 0, 6.1)) - camera.location).to_track_quat("-Z", "Y").to_euler()
        scene.render.filepath = str(output / f"middle-crowns-{name}.png")
        bpy.ops.render.render(write_still=True)


def main():
    import bpy

    parser = argparse.ArgumentParser()
    parser.add_argument("output", type=Path)
    arguments = parser.parse_args(sys.argv[sys.argv.index("--") + 1:])
    output = arguments.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    controls = output / "control"
    controls.mkdir()
    results = {}
    assets = []
    for species in ("pine", "alder"):
        name = f"{species}-middle.glb"
        original, _ = woodland.asset(species, "middle")
        repaired, results[species] = candidate(species, original)
        (controls / name).write_bytes(original)
        (output / name).write_bytes(repaired)
        assets.extend((controls / name, output / name))
    preview(output, assets)
    (output / "crown-receipt.json").write_text(json.dumps({
        "blender": bpy.app.version_string, "masters": results, "providerCredits": 0,
        "provenance": "Existing owned woodland masters and embedded project materials",
        "viewportEvidence": "Matched Blender control/candidate source previews",
    }, indent=2) + "\n")


if __name__ == "__main__":
    main()

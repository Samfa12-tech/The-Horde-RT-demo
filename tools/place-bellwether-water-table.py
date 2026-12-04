"""Turn the fetching table along the west side of the well, clear of the public aisle.

Run with Blender 5.2. Arguments after -- are the checkout, input town directory
and a fresh output directory. The source masters supply the render/contact
ownership of the table. Other objects can occupy the same bounding box.
"""
from collections import Counter
from pathlib import Path
import json
import runpy
import shutil
import sys

import bpy
import numpy as np


TOOLS = Path(__file__).resolve().parent
town = runpy.run_path(str(TOOLS / "author-bellwether-mill-works.py"))
TOWN_FILE = "bellwether-tavern-v1.glb"
PROXY_FILE = "town-prop-contact-proxies.glb"
OLD_CENTRE = (77.75, 128.15)
NEW_CENTRE = (76.00, 126.50)
COARSE_NAMES = {
    *(f"Water bench foot {i}" for i in range(4)),
    *(f"Worn seat board {i}" for i in range(3)),
    "Bench stretcher", "Bench stretcher.001", "Open coopered pail",
    "Pail bail", "Pail bail.001", "Bail grip", "Open earthenware water jar",
}


def point_key(x, y, z):
    return tuple(round(float(v) * 100000) for v in (x, y, z))


def read_table(master, select, object_count):
    with bpy.data.libraries.load(str(master)) as (library, loaded):
        loaded.objects = [name for name in library.objects if select(name)]
    if len(loaded.objects) != object_count:
        raise ValueError(f"Unexpected table part inventory in {master.name}")
    owners = {}
    expected = Counter()
    for obj in loaded.objects:
        obj.data.calc_loop_triangles()
        for tri in obj.data.loop_triangles:
            mat = obj.data.materials[tri.material_index].name.split(".")[0]
            key = (obj.name, mat)
            points = owners.setdefault(key, set())
            for i in tri.vertices:
                v = obj.data.vertices[i].co
                points.add(point_key(v.x, v.z, -v.y))
            expected[key] += 1
    return owners, expected


def place_parts(source, destination, owners, elevation, ground):
    doc, blocks = town["read_glb"](source)
    found = Counter()
    feet = {}
    for mesh in doc["meshes"]:
        for primitive in mesh["primitives"]:
            material = doc["materials"][primitive["material"]]["name"]
            parts = [(key, points) for key, points in owners.items() if key[1] == material]
            if not parts:
                continue
            attr = primitive["attributes"]
            positions = town["read_accessor"](doc, blocks, attr["POSITION"]).copy()
            faces = town["read_accessor"](doc, blocks, primitive["indices"]).reshape(-1, 3)
            if not np.all(np.isfinite(positions)):
                raise ValueError("Invalid vertex positions in the source mesh")
            # Index just the table vicinity, then establish each face's actual
            # source-object ownership before changing any vertices.
            nearby = (np.abs(positions[:,0]-OLD_CENTRE[0]) < 1.5) & (np.abs(positions[:,2]-OLD_CENTRE[1]) < 1.0)
            lookup = {}
            for index in np.flatnonzero(nearby):
                lookup.setdefault(point_key(*positions[index]), []).append(index)
            moved = np.zeros(len(faces), dtype=bool)
            sole_indices = {}
            for key, points in parts:
                vertices = np.zeros(len(positions), dtype=bool)
                for p in points:
                    vertices[lookup.get(p, [])] = True
                owned = vertices[faces].all(axis=1)
                if (moved & owned).any():
                    raise ValueError(f"Shared table face in {key}")
                found[key] += int(owned.sum())
                moved |= owned
                if owned.any() and key[0].startswith("Water table | splayed foot"):
                    part_indices = np.unique(faces[owned])
                    heights = positions[part_indices,1]
                    sole_indices[key[0]] = part_indices[heights == heights.min()]
            if not moved.any():
                continue
            indices = np.unique(faces[moved])
            if np.intersect1d(indices, faces[~moved]).size:
                raise ValueError("A table vertex is also used by an unrelated face")
            x, z = positions[indices,0].copy(), positions[indices,2].copy()
            positions[indices,0] = NEW_CENTRE[0] + (z - OLD_CENTRE[1])
            positions[indices,2] = NEW_CENTRE[1] - (x - OLD_CENTRE[0])
            positions[indices,1] += elevation
            for name, sole in sole_indices.items():
                # Keep the upper joints and level top. Extend the flat bottom
                # of each foot just into the surveyed ground on the new grade.
                heights = [ground(float(p[0]),float(p[2])) for p in positions[sole]]
                base = min(float(positions[sole,1].min()), min(heights)-.012)
                positions[sole,1] = base
                feet[name] = round(min(heights)-base, 5)
            town["write_accessor"](doc, blocks, attr["POSITION"], positions)
            for name in ("NORMAL", "TANGENT"):
                if name in attr:
                    vector = town["read_accessor"](doc, blocks, attr[name]).copy()
                    vector[indices,0], vector[indices,2] = vector[indices,2].copy(), -vector[indices,0].copy()
                    town["write_accessor"](doc, blocks, attr[name], vector)
    town["save_glb"](destination, doc, blocks)
    return +found, feet


def main(root, source, output):
    output.mkdir()
    bpy.ops.wm.read_factory_settings(use_empty=True)
    ground = town["terrain_probe"](root / town["TERRAIN"])
    source_dir = root / "assets/models/world/source"
    visible, visible_counts = read_table(source_dir/"bellwether-town-prop-details-v1/town-prop-details.blend",
                                         lambda name: name.startswith("Water table |"), 31)
    coarse, coarse_counts = read_table(source_dir/"bellwether-square-frontage-v1/square-frontage.blend",
                                       COARSE_NAMES.__contains__, 14)
    elevation = ground(*NEW_CENTRE) - ground(*OLD_CENTRE)
    penetration = {}
    for name,owners,expected in ((TOWN_FILE,visible,visible_counts),(PROXY_FILE,coarse,coarse_counts)):
        found, feet = place_parts(source/name, output/name, owners, elevation, ground)
        if found != expected:
            raise ValueError(f"{name} disagrees with its editable master: missing {expected-found}, extra {found-expected}")
        penetration.update(feet)
    if len(penetration)!=4 or min(penetration.values())<.0119:
        raise ValueError("Each of the four table feet must reach the ground")
    for manifest in ("asset.manifest.json", "town-prop-contact-proxies.manifest.json"):
        shutil.copy2(source/manifest,output/manifest)
    receipt = {
        "recipeSha256": town["sha"](Path(__file__)),
        "sourceTownSha256": town["sha"](source/TOWN_FILE), "townSha256": town["sha"](output/TOWN_FILE),
        "sourceProxySha256": town["sha"](source/PROXY_FILE), "proxySha256": town["sha"](output/PROXY_FILE),
        "oldCentreXZ": OLD_CENTRE, "newCentreXZ": NEW_CENTRE, "verticalDisplacement": elevation,
        "visualTriangles": visible_counts.total(), "contactTriangles": coarse_counts.total(),
        "rotation": "positive 90 degrees about world Y",
        "minimumFootBurialMetres": penetration,
    }
    (output/"placement.json").write_text(json.dumps(receipt,indent=2)+"\n",encoding="utf-8",newline="\n")
    print(receipt)


if __name__ == "__main__":
    main(*(Path(arg).resolve() for arg in sys.argv[sys.argv.index("--")+1:]))

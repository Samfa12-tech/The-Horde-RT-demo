"""Move only the old water-table pail iron from render to contact support.

Run with Blender 5.2 from the repository root:
  blender --background --factory-startup --python-exit-code 1 \
    --python tools/repair-bellwether-pail-remnants.py -- ROOT PARENT_TOWN_DIRECTORY NEW_OUTPUT

The recipe is pinned to the Bellwether town/proxy pair from 0e23e16f. It writes
reviewable candidates into a new output directory; it never edits runtime files.
"""
import hashlib
import json
from pathlib import Path
import runpy
import sys

import bpy
import numpy as np


TOWN = "assets/models/world/runtime/bellwether-tavern-v1/bellwether-tavern-v1.glb"
PROXY = "assets/models/world/runtime/bellwether-tavern-v1/town-prop-contact-proxies.glb"
TOWN_MANIFEST = "assets/models/world/runtime/bellwether-tavern-v1/asset.manifest.json"
PROXY_MANIFEST = "assets/models/world/runtime/bellwether-tavern-v1/town-prop-contact-proxies.manifest.json"
TEMPLATE = "assets/models/world/source/bellwether-square-frontage-v1/square-frontage.blend"
DETAILS = "assets/models/world/source/bellwether-town-prop-details-v1"
HERE = Path(__file__).resolve()
OWNERS = ("Pail bail.001", "Pail bail", "Open coopered pail")
EXPECTED_BY_OWNER = {"Pail bail.001": 12, "Pail bail": 12, "Open coopered pail": 48}
EXPECTED_TOWN_SHA256 = "B987CC7175F1F2D91D5415E80AAAE34759882B20ACB687286542764D252CE09B"
EXPECTED_PROXY_SHA256 = "7A2B60F3447405AB183D8E891CBBBAD7AA6985E6BF223D9384A6FD703132BA34"
EXPECTED_TEMPLATE_SHA256 = "F46C5B5680A23BB7A6C606475F32AE1CBEB38093E542E96F93795F060C37DF2C"


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest().upper()


def main(root, parent, output):
    town_path, proxy_path = parent / Path(TOWN).name, parent / Path(PROXY).name
    if output.exists():
        raise ValueError("Choose a fresh output directory")
    if sha(town_path) != EXPECTED_TOWN_SHA256 or sha(proxy_path) != EXPECTED_PROXY_SHA256:
        raise ValueError("Use the exact Bellwether town/proxy candidate from 0e23e16f")
    if sha(root / TEMPLATE) != EXPECTED_TEMPLATE_SHA256:
        raise ValueError("Original square-frontage owner template changed")

    work = runpy.run_path(str(root / "tools/author-bellwether-mill-works.py"))
    town, town_blocks = work["read_glb"](town_path)
    proxy, proxy_blocks = work["read_glb"](proxy_path)
    town_materials = {row["name"]: index for index, row in enumerate(town["materials"])}
    proxy_materials = {row["name"]: index for index, row in enumerate(proxy["materials"])}
    town_mesh = town["meshes"][next(node["mesh"] for node in town["nodes"]
                                     if node["name"] == "BellwetherSolid")]
    proxy_mesh = proxy["meshes"][next(node["mesh"] for node in proxy["nodes"]
                                       if node["name"] == "BellwetherContactOnly")]
    preexisting_contact_triangles = sum(
        proxy["accessors"][primitive["indices"]]["count"] // 3
        for mesh in proxy["meshes"] for primitive in mesh["primitives"])
    town_iron, = [primitive for primitive in town_mesh["primitives"]
                  if primitive["material"] == town_materials["HordeHearthChar"]]
    proxy_iron, = [primitive for primitive in proxy_mesh["primitives"]
                   if primitive["material"] == proxy_materials["HordeHearthChar"]]

    with bpy.data.libraries.load(str(root / TEMPLATE), link=False) as (source, target):
        if not set(OWNERS).issubset(source.objects):
            raise ValueError("Original square-frontage pail owner meshes are missing")
        target.objects = [name for name in OWNERS]
    owners = {obj.name: obj for obj in bpy.data.objects if obj.name in OWNERS}
    if set(owners) != set(OWNERS):
        raise ValueError("Could not load all original pail owner meshes")
    owner_points = {}
    for name, obj in owners.items():
        if "HordeHearthChar" not in {slot.name.split(".")[0] for slot in obj.data.materials}:
            raise ValueError(f"Original owner {name} has no HordeHearthChar finish")
        owner_points[name] = {
            (float(vertex.co.x), float(vertex.co.z), float(-vertex.co.y))
            for vertex in obj.data.vertices
        }

    def indices(doc, blocks, primitive):
        return work["read_accessor"](doc, blocks, primitive["indices"]).reshape(-1, 3)

    town_positions = work["read_accessor"](town, town_blocks, town_iron["attributes"]["POSITION"])
    town_indices = indices(town, town_blocks, town_iron)
    original_town_indices = town_indices.copy()
    triangles = town_positions[town_indices]
    owner_hits = {
        name: np.fromiter((all(tuple(point) in points for point in triangle)
                           for triangle in triangles), dtype=bool, count=len(triangles))
        for name, points in owner_points.items()
    }
    counts = {name: int(mask.sum()) for name, mask in owner_hits.items()}
    if counts != EXPECTED_BY_OWNER:
        raise ValueError(f"Old pail iron face ownership changed: {counts}")
    selected = np.logical_or.reduce(tuple(owner_hits.values()))
    if int(selected.sum()) != 72:
        raise ValueError(f"Expected exactly 72 old pail iron triangles, found {int(selected.sum())}")

    proxy_positions = work["read_accessor"](proxy, proxy_blocks, proxy_iron["attributes"]["POSITION"])
    proxy_indices = indices(proxy, proxy_blocks, proxy_iron)
    if int(proxy_indices.max()) + 1 != len(proxy_positions):
        raise ValueError("Iron proxy index span is not a tightly packed vertex range")
    proxy_triangles = proxy_positions[proxy_indices]
    if any(all(tuple(point) in points for point in triangle)
           for triangle in proxy_triangles for points in owner_points.values()):
        raise ValueError("A target pail iron triangle is already in the contact proxy")

    # Preserve source face and corner order. All original proxy vertices and
    # indices stay as an unchanged prefix; the 72 source faces append at tail.
    selected_indices = town_indices[selected]
    selected_corner_indices = selected_indices.reshape(-1)
    old_proxy_attributes = {}
    for semantic, proxy_accessor in proxy_iron["attributes"].items():
        source_accessor = town_iron["attributes"].get(semantic)
        if source_accessor is None:
            raise ValueError(f"Source pail geometry is missing proxy attribute {semantic}")
        target_data = work["read_accessor"](proxy, proxy_blocks, proxy_accessor)
        source_data = work["read_accessor"](town, town_blocks, source_accessor)
        if target_data.dtype != source_data.dtype or target_data.shape[1] != source_data.shape[1]:
            raise ValueError(f"Pail proxy attribute {semantic} has an incompatible format")
        old_proxy_attributes[semantic] = target_data.copy()
        appended = source_data[selected_corner_indices]
        work["write_accessor"](proxy, proxy_blocks, proxy_accessor,
                                np.concatenate((target_data, appended)))
    proxy_index_data = work["read_accessor"](proxy, proxy_blocks, proxy_iron["indices"])
    proxy_vertex_count = len(proxy_positions)
    appended_indices = np.arange(proxy_vertex_count, proxy_vertex_count + len(selected_corner_indices),
                                 dtype=proxy_index_data.dtype).reshape(-1, 1)
    if int(appended_indices.max(initial=0)) > np.iinfo(proxy_index_data.dtype).max:
        raise ValueError("Pail contact addition exceeds the proxy index format")
    work["write_accessor"](proxy, proxy_blocks, proxy_iron["indices"],
        np.concatenate((proxy_index_data, appended_indices)))

    retained = town_indices[~selected]
    work["write_accessor"](town, town_blocks, town_iron["indices"], retained.reshape(-1, 1))
    repaired_town_indices = indices(town, town_blocks, town_iron)
    if not np.array_equal(repaired_town_indices, original_town_indices[~selected]):
        raise ValueError("Render source index order changed outside the 72 selected faces")
    if any(all(tuple(point) in points for point in triangle)
           for triangle in town_positions[repaired_town_indices] for points in owner_points.values()):
        raise ValueError("An old pail iron face remains in the rendered town")
    repaired_proxy_indices = work["read_accessor"](proxy, proxy_blocks, proxy_iron["indices"])
    if not np.array_equal(repaired_proxy_indices[:len(proxy_index_data)].reshape(-1, 3), proxy_indices):
        raise ValueError("Existing contact proxy triangle order changed")
    for semantic, before in old_proxy_attributes.items():
        after = work["read_accessor"](proxy, proxy_blocks, proxy_iron["attributes"][semantic])
        if not np.array_equal(after[:len(before)], before):
            raise ValueError(f"Existing contact proxy {semantic} rows changed")
    output.mkdir(parents=True)
    candidate_town, candidate_proxy = output / Path(TOWN).name, output / Path(PROXY).name
    work["save_glb"](candidate_town, town, town_blocks)
    work["save_glb"](candidate_proxy, proxy, proxy_blocks)

    town_manifest = json.loads((parent / Path(TOWN_MANIFEST).name).read_text(encoding="utf-8"))
    proxy_manifest = json.loads((parent / Path(PROXY_MANIFEST).name).read_text(encoding="utf-8"))
    town_manifest["budgets"]["maxIndices"] -= 72 * 3
    town_manifest["lods"][0]["maxTriangles"] -= 72
    proxy_manifest["budgets"]["maxVertices"] += 72 * 3
    proxy_manifest["budgets"]["maxIndices"] += 72 * 3
    proxy_manifest["lods"][0]["maxTriangles"] += 72
    if town_manifest["lods"][0]["maxTriangles"] != 70836 or proxy_manifest["lods"][0]["maxTriangles"] != 4164:
        raise ValueError("Candidate manifest totals do not match the pail repair")
    saved_town, _ = work["read_glb"](candidate_town)
    saved_proxy, _ = work["read_glb"](candidate_proxy)
    saved_town_triangle_count = sum(saved_town["accessors"][primitive["indices"]]["count"] // 3
                                    for mesh in saved_town["meshes"] for primitive in mesh["primitives"])
    saved_proxy_triangle_count = sum(saved_proxy["accessors"][primitive["indices"]]["count"] // 3
                                     for mesh in saved_proxy["meshes"] for primitive in mesh["primitives"])
    if saved_town_triangle_count != town_manifest["lods"][0]["maxTriangles"] or \
       saved_proxy_triangle_count != proxy_manifest["lods"][0]["maxTriangles"]:
        raise ValueError("Saved GLB triangle counts do not match their manifests")
    saved_town_doc, saved_town_blocks = work["read_glb"](candidate_town)
    saved_proxy_doc, saved_proxy_blocks = work["read_glb"](candidate_proxy)
    saved_town_mesh = saved_town_doc["meshes"][next(node["mesh"] for node in saved_town_doc["nodes"]
                                                     if node["name"] == "BellwetherSolid")]
    saved_proxy_mesh = saved_proxy_doc["meshes"][next(node["mesh"] for node in saved_proxy_doc["nodes"]
                                                       if node["name"] == "BellwetherContactOnly")]
    saved_town_iron, = [primitive for primitive in saved_town_mesh["primitives"]
                        if primitive["material"] == town_materials["HordeHearthChar"]]
    saved_proxy_iron, = [primitive for primitive in saved_proxy_mesh["primitives"]
                         if primitive["material"] == proxy_materials["HordeHearthChar"]]
    saved_town_pail_faces = work["read_accessor"](saved_town_doc, saved_town_blocks,
        saved_town_iron["attributes"]["POSITION"])[indices(saved_town_doc, saved_town_blocks, saved_town_iron)]
    saved_proxy_pail_faces = work["read_accessor"](saved_proxy_doc, saved_proxy_blocks,
        saved_proxy_iron["attributes"]["POSITION"])[indices(saved_proxy_doc, saved_proxy_blocks, saved_proxy_iron)]
    if any(all(tuple(point) in points for point in triangle)
           for triangle in saved_town_pail_faces for points in owner_points.values()) or \
       sum(all(tuple(point) in points for point in triangle)
           for triangle in saved_proxy_pail_faces for points in owner_points.values()) != 72:
        raise ValueError("Saved town/proxy does not contain the exact rendered-zero/support-72 ownership split")
    (output / Path(TOWN_MANIFEST).name).write_text(json.dumps(town_manifest, indent=2) + "\n", encoding="utf-8", newline="\n")
    (output / Path(PROXY_MANIFEST).name).write_text(json.dumps(proxy_manifest, indent=2) + "\n", encoding="utf-8", newline="\n")

    geometry_header = root / DETAILS / "geometry.generated.h"
    header = geometry_header.read_text(encoding="utf-8")
    old_total = "kBellwetherTownPropContactProxyTriangles=4092;"
    old_iron = '{"HordeHearthChar", 356}'
    header = header.replace(old_total, "kBellwetherTownPropContactProxyTriangles=4164;")
    header = header.replace(old_iron, '{"HordeHearthChar", 428}')
    if header.count("kBellwetherTownPropContactProxyTriangles=4164;") != 1 or header.count('{"HordeHearthChar", 428}') != 1:
        raise ValueError("Unexpected native material inventory for the repaired proxy")
    (output / "geometry.generated.h").write_text(header, encoding="utf-8", newline="\n")

    receipt = {
        "candidate": "Bellwether pail remnants support transfer",
        "townCandidate": "0e23e16f",
        "recipeSha256": sha(HERE),
        "liveTownInputSha256": EXPECTED_TOWN_SHA256,
        "liveContactProxyInputSha256": EXPECTED_PROXY_SHA256,
        "ownerTemplate": TEMPLATE,
        "ownerTemplateSha256": EXPECTED_TEMPLATE_SHA256,
        "owners": counts,
        "transferredMaterial": "HordeHearthChar",
        "transferredTriangles": int(selected.sum()),
        "renderedOwnerTrianglesAfterRepair": 0,
        "preexistingContactTrianglesPreservedAsPrefix": preexisting_contact_triangles,
        "contactProxyTriangleCountAfterRepair": saved_proxy_triangle_count,
        "townTriangleCountAfterRepair": saved_town_triangle_count,
        "geometry": "The remaining render index stream preserves source order; proxy indices and attribute rows retain their old prefix and append the source pail face corners in source order.",
        "files": {
            candidate_town.name: sha(candidate_town),
            candidate_proxy.name: sha(candidate_proxy),
            Path(TOWN_MANIFEST).name: sha(output / Path(TOWN_MANIFEST).name),
            Path(PROXY_MANIFEST).name: sha(output / Path(PROXY_MANIFEST).name),
            "geometry.generated.h": sha(output / "geometry.generated.h"),
        },
    }
    (output / "pail-remnants-repair-receipt.json").write_text(
        json.dumps(receipt, indent=2) + "\n", encoding="utf-8", newline="\n")
    print(json.dumps(receipt, indent=2))


if __name__ == "__main__":
    arguments = [Path(value).resolve() for value in sys.argv[sys.argv.index("--") + 1:]]
    if len(arguments) != 3:
        raise ValueError("Expected repository root, parent town directory and fresh output directory")
    main(*arguments)

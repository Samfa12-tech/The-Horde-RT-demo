"""Static validation of the authored GLB, coordinate contract, and proof PNGs."""
import hashlib
import json
from pathlib import Path
import struct


ROOT = Path(__file__).resolve().parent
GLB = ROOT / "portable-spherical-compass-v1.glb"
MANIFEST = ROOT / "asset.manifest.json"
RECEIPT = ROOT / "authoring-receipt.json"
OUT = ROOT / "validation" / "coordinate-validation.json"


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


data = GLB.read_bytes()
magic, version, length, json_size, kind = struct.unpack_from("<4sIII4s", data)
assert magic == b"glTF" and version == 2 and length == len(data) and kind == b"JSON"
end = 20 + json_size
bin_size, bin_kind = struct.unpack_from("<I4s", data, end)
assert bin_kind == b"BIN\0" and bin_size == len(data)-end-8
doc = json.loads(data[20:end])
payload = data[end+8:]


def positions(accessor_index):
    accessor = doc["accessors"][accessor_index]
    assert accessor["componentType"] == 5126 and accessor["type"] == "VEC3"
    view = doc["bufferViews"][accessor["bufferView"]]
    stride = view.get("byteStride", 12)
    offset = view.get("byteOffset", 0) + accessor.get("byteOffset", 0)
    return [struct.unpack_from("<3f", payload, offset+i*stride) for i in range(accessor["count"])]


nodes = {node.get("name"): node for node in doc["nodes"]}
assert {"PortableSphericalCompass", "CompassCage", "CompassBall_Rotatable"} <= set(nodes)
ball_node, cage_node = nodes["CompassBall_Rotatable"], nodes["CompassCage"]
assert "mesh" in ball_node and "mesh" in cage_node and ball_node["mesh"] != cage_node["mesh"]
assert ball_node.get("extras", {}).get("rotationAxis") == "+Y"
assert cage_node.get("extras", {}).get("playerFacingAxisAtRest") == "-Z"

material_names = [material["name"] for material in doc["materials"]]
assert set(material_names) == {"CompassBluedSteel", "CompassAgedBrass", "CompassNorthVermilion", "CompassIvoryMark"}
assert "images" not in doc and "textures" not in doc

all_points, vermilion = [], []
triangle_total = vertex_total = 0
for node in (ball_node, cage_node):
    mesh = doc["meshes"][node["mesh"]]
    for primitive in mesh["primitives"]:
        points = positions(primitive["attributes"]["POSITION"])
        all_points.extend(points)
        vertex_total += len(points)
        triangle_total += doc["accessors"][primitive["indices"]]["count"] // 3
        if material_names[primitive["material"]] == "CompassNorthVermilion":
            vermilion.extend(points)

minimum = [min(point[axis] for point in all_points) for axis in range(3)]
maximum = [max(point[axis] for point in all_points) for axis in range(3)]
vermilion_centroid = [sum(point[axis] for point in vermilion)/len(vermilion) for axis in range(3)]

# Raw-accessor proof: +Y owns the suspension-loop extreme and red N lies at -Z.
assert maximum[1] > .060 and maximum[1] > maximum[2] + .015
assert minimum[2] < -.045
assert min(point[2] for point in vermilion) < -.033 and vermilion_centroid[2] < -.008
assert triangle_total <= 6000 and vertex_total <= 12000

manifest = json.loads(MANIFEST.read_text())
receipt = json.loads(RECEIPT.read_text())
assert manifest["coordinateSystem"] == {"up": "+Y", "worldNorth": "-Z", "playerFacingAtRest": "-Z"}
assert manifest["parts"]["stationary"] == "CompassCage"
assert manifest["parts"]["rotatable"] == "CompassBall_Rotatable"
assert receipt["glbSha256"] == sha(GLB)

proofs = {}
for resolution in (56, 80):
    rows = []
    for heading in ("north", "east", "south", "west"):
        path = ROOT / f"proofs-{resolution}" / f"compass-{heading}-{resolution}.png"
        png = path.read_bytes()
        assert png[:8] == b"\x89PNG\r\n\x1a\n" and png[25] == 6
        rows.append({"heading": heading, "sha256": sha(path), "bytes": len(png)})
    assert len({row["sha256"] for row in rows}) == 4
    proofs[str(resolution)] = rows

result = {
    "valid": True,
    "glbSha256": sha(GLB),
    "nodes": ["PortableSphericalCompass", "CompassCage", "CompassBall_Rotatable"],
    "rawBounds": [minimum, maximum],
    "rawTopLoopMaxY": maximum[1],
    "rawMaxZ": maximum[2],
    "vermilionNorthMinZ": min(point[2] for point in vermilion),
    "vermilionCentroid": vermilion_centroid,
    "triangles": triangle_total,
    "uploadedVertices": vertex_total,
    "materials": material_names,
    "proofs": proofs,
}
OUT.parent.mkdir(exist_ok=True)
OUT.write_text(json.dumps(result, indent=2)+"\n", encoding="utf-8", newline="\n")
print(json.dumps(result, indent=2))

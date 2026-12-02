"""Add low-cost backed wall panels to the B03 and B04 Bellwether facades.

Blender 5.2 integration API: ``author(root, ground)`` returns closed mesh
objects in Horde engine coordinates.  The existing shell, wall apertures and
interior stay owned by their current source assets.
"""
import hashlib
import json
import math
from pathlib import Path
import runpy

import bpy
import bmesh


HERE = Path(__file__).resolve()
SOURCE = Path("assets/models/world/source/bellwether-house-wall-variation-v1")
SHELL_RECEIPT = Path("assets/models/world/source/bellwether-shell-v2/authoring-receipt.json")
FRONTAGE_SOURCE = Path("assets/models/world/source/bellwether-house-frontages-v1")
MAP = Path("docs/references/horde-1.7/d37f1638/docs/design/world/connected/shared-coordinate-layout.json")
town = runpy.run_path(str(HERE.with_name("author-bellwether-mill-works.py")))
geometry = runpy.run_path(str(HERE.with_name("author-bellwether-mill-crossing.py")))


def _sha(path):
    with Path(path).open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def _finish(name, rgb, roughness):
    return bpy.data.materials.get(name) or town["material"](name, rgb, roughness)


def _orient_outward(obj):
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    if bm.calc_volume(signed=True) < 0.0:
        bmesh.ops.reverse_faces(bm, faces=bm.faces)
        bm.normal_update()
        bm.to_mesh(obj.data)
    if any(not edge.is_manifold for edge in bm.edges):
        bm.free()
        raise ValueError(f"Wall panel is not a closed supported volume: {obj.name}")
    bm.free()
    return obj


def _panel(name, side, plane, u0, u1, y0, y1, depth_back, depth_front,
           frame_width, infill, timber, stone, alternate=None):
    if u1 <= u0 or y1 <= y0 or frame_width*2 >= min(u1-u0, y1-y0):
        raise ValueError(f"Bad dimensions for {name}")

    def world(u, y, d):
        return (plane+d, y, u) if side == "east" else (u, y, plane-d)

    outer = ((u0,y0),(u1,y0),(u1,y1),(u0,y1))
    inner = ((u0+frame_width,y0+frame_width),
             (u1-frame_width,y0+frame_width),
             (u1-frame_width,y1-frame_width),
             (u0+frame_width,y1-frame_width))
    points = ([world(u,y,depth_back) for u,y in outer] +
              [world(u,y,depth_front) for u,y in outer] +
              [world(u,y,depth_front) for u,y in inner])
    faces = [(0,3,2,1),
             (0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7),
             (4,5,9,8),(5,6,10,9),(6,7,11,10),(7,4,8,11),
             (8,9,10,11)]
    surfaces = [1,0,0,0,0,0,0,0,0,2]
    if alternate is not None:
        # Lay three braced bays into the inset. Each pair gives the foot and
        # head of a boundary as a fraction of the width between the posts.
        cuts = [(0.,0.), (.06,.258), (.095,.293), (.32,.32), (.354,.354),
                (.593,.391), (.628,.426), (.652,.652), (.686,.686),
                (.722,.923), (.757,.958), (1.,1.)]
        foot,head=[8],[11]
        left,right=inner[0][0],inner[1][0]
        for lower,upper in cuts[1:-1]:
            foot.append(len(points))
            points.append(world(left+(right-left)*lower,inner[0][1],depth_front))
            head.append(len(points))
            points.append(world(left+(right-left)*upper,inner[2][1],depth_front))
        foot.append(9)
        head.append(10)
        faces[5]=(4,5,*reversed(foot))
        faces[7]=(6,7,*head)
        faces.pop()
        surfaces.pop()
        # The shopkeeper has limewashed the centre bay. The adjoining bays
        # expose clay daub, bounded by posts and opposite-slope braces.
        fills=(2,0,2,0,3,0,3,0,2,0,2)
        for i,finish_index in enumerate(fills):
            faces.append((foot[i],foot[i+1],head[i+1],head[i]))
            surfaces.append(finish_index)
    obj = geometry["mesh"](name, points, faces, timber)
    obj.data.materials.append(stone)
    obj.data.materials.append(infill)
    if alternate is not None:
        obj.data.materials.append(alternate)
    for face,material_index in zip(obj.data.polygons,surfaces,strict=True):
        face.material_index=material_index
    return _orient_outward(obj)


def _beam(name, x0, x1, z0, z1, y0, y1, timber):
    return town["block"](name, x0, x1, z0, z1, y0, y1, timber)


def _validate_fit(root, layout, sites):
    facades = json.loads((root/FRONTAGE_SOURCE/"layout.json").read_bytes())["facades"]
    by_building = {key:[] for key in ("B03","B04")}
    for facade in facades:
        if facade["building"] in by_building:
            by_building[facade["building"]].append(facade)
    if len(by_building["B04"]) != 2 or len(by_building["B03"]) != 1:
        raise ValueError("The pinned B03/B04 facade roster changed")
    apertures = {}
    for key, entries in by_building.items():
        apertures[key] = [(w["centre"]-w["width"]/2,w["centre"]+w["width"]/2,
                           w["sill"],w["head"])
                          for entry in entries for w in entry["windows"]]
    for panel in layout["panels"]:
        site = sites[panel["building"]]
        u0,u1 = panel["u"]
        y0,y1 = (site["actualFloorY"]+v for v in panel["yAboveFloor"])
        for a,b,sill,head in apertures[panel["building"]]:
            u_overlap = min(u1,b)-max(u0,a) > .001
            if panel["building"] == "B04" and u_overlap:
                raise ValueError(f"{panel['name']} overlaps a B04 aperture in X")
            if panel["building"] == "B03" and u_overlap and y1 >= site["actualFloorY"]+sill-.14:
                raise ValueError(f"{panel['name']} overlaps a B03 sill or opening")
    b03 = sites["B03"]
    door_z = b03["engineZ"]
    for panel in (p for p in layout["panels"] if p["building"] == "B03"):
        u0,u1=panel["u"]
        if max(u0,door_z-1.56) < min(u1,door_z+1.56):
            raise ValueError(f"{panel['name']} overlaps the B03 door and jamb clearance")


def geometry_counts(parts):
    """Return exported triangle counts grouped by the existing material names."""
    counts = {}
    for obj in parts:
        for face in obj.data.polygons:
            material = obj.data.materials[face.material_index].name
            counts[material] = counts.get(material, 0) + max(0, len(face.vertices)-2)
    return dict(sorted(counts.items()))


def author(root, ground):
    """Return three backed framed panels and one upper wall tie."""
    root = Path(root).resolve()
    source_dir = root / SOURCE
    layout = json.loads((source_dir/"layout.json").read_bytes())
    pins = layout["sourcePins"]
    paths = {
        "bellwether-shell-v2/authoring-receipt.json": root/SHELL_RECEIPT,
        "bellwether-house-frontages-v1/layout.json": root/FRONTAGE_SOURCE/"layout.json",
        "bellwether-house-frontages-v1/authoring-receipt.json": root/FRONTAGE_SOURCE/"authoring-receipt.json",
        "bellwether-house-frontages-v1/house-frontages.blend": root/FRONTAGE_SOURCE/"house-frontages.blend",
        "shared-coordinate-layout.json": root/MAP,
    }
    for name, path in paths.items():
        if _sha(path) != pins[name]:
            raise ValueError(f"Wall fit input changed: {name}")
    survey = json.loads(paths["bellwether-shell-v2/authoring-receipt.json"].read_bytes())
    sites = {entry["id"]:entry for entry in survey["buildings"] if entry["id"] in ("B03","B04")}
    if len(sites) != 2:
        raise ValueError("The surveyed B03/B04 buildings are missing")
    _validate_fit(root,layout,sites)

    # Validate the pinned wall planes and spans from their actual editable mesh
    # masters; authoring remains tied to the face geometry the runtime uses.
    requested = {"B04 north provisions wall","B03 east household wall"}
    preexisting_objects = {obj.name for obj in bpy.data.objects}
    with bpy.data.libraries.load(str(paths["bellwether-house-frontages-v1/house-frontages.blend"]),
                                 link=False) as (source, selected):
        if not requested <= set(source.objects):
            raise ValueError("The pinned house-frontage wall masters changed")
        selected.objects = sorted(requested)
    wall_bounds = {}
    transient = []
    for obj in selected.objects:
        transient.append(obj)
        coords = [(v.co.x,v.co.z,-v.co.y) for v in obj.data.vertices]
        if obj.name.startswith("B04"):
            outer = min(z for _,_,z in coords)
            if abs(outer-(sites["B04"]["engineZ"]-sites["B04"]["depth"]/2)) > .001:
                raise ValueError("B04 north wall no longer matches its surveyed plane")
            wall_bounds["B04"]=(min(x for x,_,_ in coords),max(x for x,_,_ in coords),outer)
        else:
            outer = max(x for x,_,_ in coords)
            if abs(outer-(sites["B03"]["engineX"]+sites["B03"]["width"]/2)) > .001:
                raise ValueError("B03 east wall no longer matches its surveyed plane")
            wall_bounds["B03"]=(min(z for _,_,z in coords),max(z for _,_,z in coords),outer)

    timber = _finish("HordeTavernTimber",(.27,.16,.085),.88)
    stone = _finish("HordeTownStone",(.35,.30,.22),.92)
    clay = _finish("HordeTownRoofClay",(.34,.22,.12),.93)
    linen = _finish("HordePrivyLinen",(.82,.74,.58),.94)
    parts=[]
    for panel in layout["panels"]:
        site=sites[panel["building"]]
        plane=wall_bounds[panel["building"]][2]
        u0,u1=panel["u"]
        y0=site["actualFloorY"]+panel["yAboveFloor"][0]
        y1=site["actualFloorY"]+panel["yAboveFloor"][1]
        depth_back,depth_front=panel["backOffset"],panel["frontOffset"]
        infill=linen if panel["infill"]=="HordePrivyLinen" else clay
        parts.append(_panel(panel["name"],panel["side"],plane,u0,u1,y0,y1,
                            depth_back,depth_front,panel["frameWidth"],infill,timber,stone,linen if panel.get("bracedBays") else None))

    b03=sites["B03"]
    z0,z1=layout["ties"][0]["u"]
    xplane=wall_bounds["B03"][2]
    y0=b03["actualFloorY"]+layout["ties"][0]["yAboveFloor"][0]
    y1=b03["actualFloorY"]+layout["ties"][0]["yAboveFloor"][1]
    front0,front1=layout["ties"][0]["frontOffset"]
    parts.append(_beam(layout["ties"][0]["name"],xplane+front0,xplane+front1,z0,z1,y0,y1,timber))

    # Terrain is supplied by the integrating author, but the panels are placed
    # from the registered wall/floor datum, not draped over ground triangles.
    for key in ("B03","B04"):
        site=sites[key]
        x,z=(site["engineX"],site["engineZ"])
        sample=ground(x,z)
        if sample is not None and not math.isfinite(sample):
            raise ValueError(f"Terrain probe returned a non-finite value at {key}")
    if geometry_counts(parts) != layout["geometryBudget"]["perMaterialTriangles"]:
        raise ValueError(f"Unexpected per-material wall geometry: {geometry_counts(parts)}")
    total=sum(geometry_counts(parts).values())
    if total != layout["geometryBudget"]["solidTriangles"]:
        raise ValueError(f"Unexpected wall triangle total: {total}")
    # Loaded wall masters are inspection-only and are removed before returning.
    for obj in transient:
        if obj.name not in preexisting_objects and obj.name in bpy.data.objects:
            mesh_data=obj.data
            bpy.data.objects.remove(obj,do_unlink=True)
            if mesh_data.users==0:
                bpy.data.meshes.remove(mesh_data)
    return parts

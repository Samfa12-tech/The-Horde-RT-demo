"""Open and furnish B03 House A without changing its exterior service anchors.

Blender 5.2:
  --background --factory-startup --python-exit-code 1
  --python tools/author-bellwether-garden-interior.py -- ROOT PARENT_TOWN NEW_OUTPUT

This is an additive final layer for a composed Bellwether town. It removes only
the exact B03 east wall panel and closed leaf/hardware faces claimed by the
named source meshes. Existing posts, step, windows, wash work and services stay
in the parent. The replacement facade retains both measured windows and cuts a
walk-through east doorway. Furniture has compact contact proxies; detail stock
is render-only.
"""
import json
import math
from pathlib import Path
import runpy
import sys

import bpy
import numpy as np


RECIPE = Path(__file__).resolve()
town = runpy.run_path(str(RECIPE.with_name("author-bellwether-mill-works.py")))
geometry = runpy.run_path(str(RECIPE.with_name("author-bellwether-mill-crossing.py")))
paths = runpy.run_path(str(RECIPE.with_name("author-bellwether-paths.py")))
SOURCES = Path("assets/models/world/source")
FRONTAGE = SOURCES / "bellwether-house-frontages-v1/house-frontages.blend"
GARDEN = SOURCES / "bellwether-garden-house-v1/garden-house.blend"
HOUSE_B = SOURCES / "bellwether-house-b-v1/house-b.blend"
PINNED_PARENT = "00af0dfcc7b0dd2ffabcb35d79a16e9948adc0445b3df370c53280c478a329b3"
INPUT_PINS = {
    FRONTAGE: "3a0b8beb44506d753f9d557cf8bd6a7208be2e5fb45eec32d0b48a7d924c6ae5",
    SOURCES / "bellwether-house-frontages-v1/authoring-receipt.json": "",
    GARDEN: "238caea9f451efae2b17fac98071bb3f6057f10bbafd9f7bea0945c398284765",
    HOUSE_B: "441ccc01e39f21476d6b328086bf05ab7c316f2503bd938c65a5a3ada55cace5",
}
MAT_COLORS = {
    "HordeTownStone": (.35, .30, .22),
    "HordeTavernTimber": (.29, .18, .094),
    "HordeTownRoofClay": (.24, .125, .072),
    "HordeHearthChar": (.06, .05, .04),
}


def load_named(path, names):
    with bpy.data.libraries.load(str(path.resolve()), link=False) as (src, dst):
        missing = set(names) - set(src.objects)
        if missing:
            raise ValueError(f"Missing {path.name} source objects: {sorted(missing)}")
        dst.objects = list(names)
    return [obj for obj in dst.objects if obj is not None]


def owned_source_faces(doc, blocks, objects):
    """Return unambiguous material/vertex-exact source triangle ownership."""
    node = next(n for n in doc["nodes"] if n["name"] == "BellwetherSolid")
    owners = {}
    claimed = set()
    positions_by_material = {}
    indices_by_material = {}
    for primitive in doc["meshes"][node["mesh"]]["primitives"]:
        name = doc["materials"][primitive["material"]]["name"]
        positions_by_material[name] = town["read_accessor"](doc, blocks, primitive["attributes"]["POSITION"])
        indices_by_material[name] = town["read_accessor"](doc, blocks, primitive["indices"]).reshape(-1, 3)
    for obj in objects:
        if obj.type != "MESH" or not obj.data.vertices:
            raise ValueError(f"Expected mesh source: {obj.name}")
        material = obj.data.materials[0].name.split(".")[0]
        if material not in positions_by_material:
            raise ValueError(f"No runtime material primitive for {obj.name}: {material}")
        points = {(float(v.co.x), float(v.co.z), float(-v.co.y)) for v in obj.data.vertices}
        positions, triangles = positions_by_material[material], indices_by_material[material]
        member = np.fromiter((tuple(map(float, p)) in points for p in positions),
                             dtype=bool, count=len(positions))
        mask = member[triangles].all(axis=1)
        obj.data.calc_loop_triangles()
        if int(mask.sum()) != len(obj.data.loop_triangles):
            raise ValueError(f"Source ownership mismatch for {obj.name}: {mask.sum()} vs {len(obj.data.loop_triangles)}")
        identity = (material, tuple(np.flatnonzero(mask).tolist()))
        if identity in claimed:
            raise ValueError(f"Duplicate source triangle owner: {obj.name}")
        claimed.add(identity)
        owners[obj.name] = (material, mask)
    return owners, positions_by_material, indices_by_material


def strip_sources(parent, output, objects):
    doc, blocks = town["read_glb"](parent)
    owners, _, _ = owned_source_faces(doc, blocks, objects)
    removed = {}
    node = next(n for n in doc["nodes"] if n["name"] == "BellwetherSolid")
    for primitive in doc["meshes"][node["mesh"]]["primitives"]:
        material = doc["materials"][primitive["material"]]["name"]
        triangles = town["read_accessor"](doc, blocks, primitive["indices"]).reshape(-1, 3)
        remove = np.zeros(len(triangles), dtype=bool)
        for name, (mat, mask) in owners.items():
            if mat == material:
                if (remove & mask).any():
                    raise ValueError(f"Overlapping B03 source faces at {name}")
                remove |= mask
                removed[name] = int(mask.sum())
        if remove.any():
            town["write_accessor"](doc, blocks, primitive["indices"], triangles[~remove].reshape(-1, 1))
    if len(removed) != len(objects):
        raise ValueError(f"A B03 source object was not isolated: {set(o.name for o in objects)-set(removed)}")
    town["save_glb"](output, doc, blocks)
    return removed


def make_facade(site, stone):
    """Rebuild the two existing recessed windows and cut a flush doorway."""
    floor = site["actualFloorY"]
    east = site["engineX"] + site["width"] / 2
    north = site["engineZ"] - site["depth"] / 2
    south = site["engineZ"] + site["depth"] / 2
    wall_back = -.53
    windows = [
        (114.60-.66, 114.60+.66, floor+1.44, floor+2.70),
        (121.79-.78, 121.79+.78, floor+1.36, floor+2.57),
    ]
    door = (117.32, 119.08, floor, floor+2.39)
    openings = sorted([*windows, door])
    vertices, faces = [], []

    def quad(points, flip=False):
        start = len(vertices)
        vertices.extend(points)
        row = (start, start+1, start+2, start+3)
        faces.append(row[::-1] if flip else row)

    def world(u, y, depth):
        return east+depth, y, u

    def sheet(u0, u1, y0, y1, depth=0., outward=True):
        quad([world(u0,y0,depth),world(u1,y0,depth),world(u1,y1,depth),world(u0,y1,depth)], outward)

    # Same exterior plane tessellation pattern as the original frontage.
    cursor = north
    for u0,u1,y0,y1 in openings:
        if not north < u0 < u1 < south or not floor <= y0 < y1 < floor+site["wallHeight"]:
            raise ValueError("Surveyed B03 opening escaped its east wall")
        sheet(cursor,u0,floor,floor+site["wallHeight"])
        if y0 > floor+.001:
            sheet(u0,u1,floor,y0)
        sheet(u0,u1,y1,floor+site["wallHeight"])
        cursor = u1
    sheet(cursor,south,floor,floor+site["wallHeight"])

    # Four-sided reveals and recessed opaque backs preserve the original
    # kitchen and wash-window construction. The doorway receives no back.
    for u0,u1,y0,y1 in windows:
        near = ((u0,y0,0.),(u1,y0,0.),(u1,y1,0.),(u0,y1,0.))
        far = tuple((u,y,wall_back) for u,y,_ in near)
        for i in range(4):
            j=(i+1)%4
            quad((world(*near[i]),world(*near[j]),world(*far[j]),world(*far[i])))
        sheet(u0,u1,y0,y1,wall_back,False)
    u0,u1,y0,y1=door
    near=((u0,y0,0.),(u1,y0,0.),(u1,y1,0.),(u0,y1,0.))
    far=tuple((u,y,wall_back) for u,y,_ in near)
    for i in range(4):
        j=(i+1)%4
        if i == 0:  # Floor-height opening has no zero-area sill face.
            continue
        quad((world(*near[i]),world(*near[j]),world(*far[j]),world(*far[i])))
    panel = geometry["mesh"]("B03 east household wall with open door",vertices,faces,stone)
    engine_normals=[(p.normal.x,p.normal.z,-p.normal.y) for p in panel.data.polygons]
    # East facade has outward +X; window reveals are intentionally inward.
    if not any(n[0] > .99 for n in engine_normals):
        raise ValueError("Replacement facade winding lost its east exterior")
    return panel, (east,north,south,door)


def add_open_leaf(objects, solid, east, floor, door):
    """Reuse the closed source joinery, swinging it inward on its north hinge."""
    ex = east-.02
    hinge_z = door[0]
    for src in objects:
        obj=src.copy()
        obj.data=src.data.copy()
        bpy.context.collection.objects.link(obj)
        for v in obj.data.vertices:
            x,y,z=v.co.x,v.co.z,-v.co.y
            dx,dz=x-ex,z-hinge_z
            # -90 degrees around engine +Y: the door's +Z edge swings west.
            nx=ex-dz
            nz=hinge_z+dx
            v.co=(nx,-nz,y)
        obj.data.update()
        obj.name="B03 open inward "+src.name
        solid.append(obj)


def reuse_stock(root, target, delta, label, detail):
    parts=load_named(root/HOUSE_B,[target])
    src=parts[0]
    obj=src.copy();obj.data=src.data.copy();bpy.context.collection.objects.link(obj)
    for v in obj.data.vertices:
        v.co.x+=delta[0]
        v.co.y-=delta[2]
        v.co.z+=delta[1]
    for i,material in enumerate(src.data.materials):
        obj.data.materials[i]=bpy.data.materials[material.name.split(".")[0]]
    obj.name="B03 "+label
    detail.append(obj)
    return obj


def author_furniture(root, site, solid, detail):
    floor=site["actualFloorY"]
    stone=bpy.data.materials.get("HordeTownStone") or town["material"]("HordeTownStone",MAT_COLORS["HordeTownStone"],.92)
    oak=bpy.data.materials.get("HordeTavernTimber") or town["material"]("HordeTavernTimber",MAT_COLORS["HordeTavernTimber"],.84)
    clay=bpy.data.materials.get("HordeTownRoofClay") or town["material"]("HordeTownRoofClay",MAT_COLORS["HordeTownRoofClay"],.9)
    iron=bpy.data.materials.get("HordeHearthChar") or town["material"]("HordeHearthChar",MAT_COLORS["HordeHearthChar"],.81)

    def contact(name,x0,x1,z0,z1,y0,y1,mat=oak,chamfer=0.):
        solid.append(town["block"](name,x0,x1,z0,z1,y0,y1,mat,chamfer))
    def prop(name,x0,x1,z0,z1,y0,y1,mat,chamfer=0.):
        detail.append(town["block"](name,x0,x1,z0,z1,y0,y1,mat,chamfer))
    def solid_mesh(name,points,faces,mat):
        solid.append(geometry["mesh"](name,points,faces,mat))
    def detail_mesh(name,points,faces,mat):
        detail.append(geometry["mesh"](name,points,faces,mat))

    # Bed against the west gable. The two contact levels make the frame and
    # mattress continuous for the floor motor without claiming decor contacts.
    for x in (29.20,33.16):
        for z in (113.22,116.08):
            contact("B03 bed leg contact",x-.12,x+.12,z-.12,z+.12,floor,floor+.51,oak,.025)
    contact("B03 bed north rail contact",29.14,33.27,113.10,113.34,floor+.25,floor+.54)
    contact("B03 bed south rail contact",29.14,33.27,115.96,116.20,floor+.25,floor+.54)
    contact("B03 bed end rail contact",29.05,29.31,113.22,116.08,floor+.25,floor+.54)
    contact("B03 bed end rail contact",33.10,33.36,113.22,116.08,floor+.25,floor+.54)
    contact("B03 mattress contact",29.20,33.28,113.18,116.12,floor+.38,floor+.59)
    # Open timber chest shell: five contact faces retain the box body while
    # leaving the storage cavity visible beneath the raised lid.
    cx0,cx1,cz0,cz1=33.70,35.25,113.28,114.62
    y0,y1=floor+.06,floor+.69
    solid_mesh("B03 open cedar chest contact",
        [(cx0,y0,cz0),(cx0,y0,cz1),(cx1,y0,cz1),(cx1,y0,cz0),
         (cx0,y1,cz0),(cx0,y1,cz1),(cx1,y1,cz1),(cx1,y1,cz0)],
        [(0,1,2,3),(0,4,5,1),(1,5,6,2),(2,6,7,3),(3,7,4,0)],oak)
    # Table, stool and low shelf are separate small props with real contact.
    contact("B03 table top contact",35.28,37.40,120.78,121.64,floor+.80,floor+.89)
    contact("B03 stool contact",37.80,38.42,120.88,121.50,floor,floor+.47)
    contact("B03 wall shelf contact",39.62,41.54,122.86,123.20,floor+1.32,floor+1.42)

    # Bedding, turned-down cover and pillow use existing town finishes.
    prop("B03 linen mattress cover",29.34,33.08,113.36,115.97,floor+.585,floor+.632,clay,.055)
    prop("B03 turned-down bed blanket",29.34,33.08,114.78,115.97,floor+.633,floor+.686,iron,.045)
    prop("B03 bed pillow",29.48,30.30,114.10,115.16,floor+.636,floor+.704,clay,.11)
    # A framed headboard and pegged edge rails make the bed read as furniture,
    # not a rectangular platform. All are render detail over the real contacts.
    prop("B03 headboard plank",28.98,29.12,113.15,116.15,floor+.42,floor+1.06,oak,.025)
    prop("B03 headboard cap",28.90,29.20,113.06,116.24,floor+1.03,floor+1.13,oak,.028)
    for z in (113.35,115.85):
        prop("B03 bed side rail facing",29.22,33.14,z-.05,z+.05,floor+.39,floor+.58,oak,.018)
    # Quilt panels and narrow stitched seams sit above the rust-colored linen.
    for index,(za,zb) in enumerate(((113.48,114.08),(114.10,114.70))):
        for col,(xa,xb) in enumerate(((30.42,31.05),(31.08,31.71),(31.74,32.37),(32.40,33.00))):
            prop(f"B03 quilted square {index}-{col}",xa,xb,za,zb,floor+.635,floor+.655,
                 clay if (index+col)%2==0 else oak,.035)
    for x in (30.38,31.03,31.70,32.36,33.02):
        prop("B03 quilt seam",x-.012,x+.012,113.43,114.74,floor+.656,floor+.663,iron)
    # Turned chest lid: its far edge hinges at the south rim and lifts toward
    # the north, exposing the dark cavity and making the storage affordance clear.
    hinge_z=cz1-.025; hinge_y=floor+.69; lid_length=1.34; angle=math.radians(38.)
    lid_points=[]
    for x in (cx0-.05,cx1+.05):
        for s in (0.,lid_length):
            for thick in (0.,.075):
                lid_points.append((x,hinge_y+s*math.sin(angle)+thick*math.cos(angle),
                                   hinge_z-s*math.cos(angle)+thick*math.sin(angle)))
    detail_mesh("B03 cedar chest raised lid",lid_points,
        [(0,1,5,4),(2,6,7,3),(0,4,6,2),(1,3,7,5),(0,2,3,1),(4,5,7,6)],oak)
    prop("B03 chest cavity shadow",cx0+.10,cx1-.10,cz0+.10,cz1-.10,floor+.64,floor+.655,iron)
    for x in (33.93,35.02):
        prop("B03 chest iron band",x-.025,x+.025,113.22,114.74,floor+.12,floor+.68,iron)
    prop("B03 chest front latch",34.38,34.57,114.66,114.72,floor+.42,floor+.57,iron,.012)
    for x in (33.91,35.03):
        prop("B03 chest lid hinge",x-.07,x+.07,114.56,114.70,floor+.64,floor+.76,iron,.018)
    # Reuse the established House B sorting table boards and legs. The compact
    # proxy above supplies the walk motor's tabletop surface.
    src_floor=-6.769609375
    src_cx,src_cz=35.75,99.5315
    dst_cx,dst_cz=36.34,121.21
    delta=(dst_cx-src_cx, floor-src_floor, dst_cz-src_cz)
    names=("Sorting table leg","Sorting table leg.001","Sorting table leg.002","Sorting table leg.003",
           "Sorting table trestle","Sorting table trestle.001","Sorting table board",
           "Sorting table board.001","Sorting table board.002","Sorting table board.003")
    source=load_named(root/HOUSE_B,names)
    for part in source:
        obj=part.copy();obj.data=part.data.copy();bpy.context.collection.objects.link(obj)
        for v in obj.data.vertices:
            v.co.x+=delta[0];v.co.y-=delta[2];v.co.z+=delta[1]
        for i,mat in enumerate(part.data.materials):
            obj.data.materials[i]=bpy.data.materials[mat.name.split(".")[0]]
        obj.name="B03 household table "+part.name
        detail.append(obj)
    # Three ceramic household jars from the same stock master, placed together
    # against the existing table surface. They add visual detail only.
    jars=(("Storage jar 1",36.12,121.05),("Storage jar 2",36.62,121.17),
          ("Storage jar 3",36.95,121.40))
    for name,x,z in jars:
        obj=load_named(root/HOUSE_B,[name])[0]
        delta=(x-33.40,floor+.90+6.42,z-91.09)
        clone=obj.copy();clone.data=obj.data.copy();bpy.context.collection.objects.link(clone)
        for v in clone.data.vertices:
            v.co.x+=delta[0];v.co.y-=delta[2];v.co.z+=delta[1]
        for i,mat in enumerate(obj.data.materials):
            clone.data.materials[i]=bpy.data.materials[mat.name.split(".")[0]]
        clone.name="B03 kitchen storage "+name
        detail.append(clone)
    # Stool seat and four pegged legs, kept above the clean central approach.
    stool_x,stool_z=38.11,121.19
    prop("B03 stool seat",stool_x-.32,stool_x+.32,stool_z-.32,stool_z+.32,floor+.43,floor+.50,oak)
    for x in (stool_x-.23,stool_x+.23):
        for z in (stool_z-.23,stool_z+.23):
            prop("B03 stool leg",x-.045,x+.045,z-.045,z+.045,floor,floor+.44,oak)
    # Oil cup is a small belonging, not a new emitter. The existing B03 window
    # flame/light anchors remain the room's local service and are not moved.
    reuse_stock(root,"Earthenware oil cup",(36.95-36.36,floor+.90+5.756,121.16-99.64),
                "unlit oil cup",detail)
    prop("B03 oil-cup spill tray",36.72,37.18,120.91,121.39,floor+.901,floor+.928,iron)
    # A narrow display shelf holds one more reused jar near the daylight wash.
    reuse_stock(root,"Storage jar 2",(40.15-34.0,floor+1.42+6.42,123.00-91.09),
                "wash-side keepsake jar",detail)


def export(objects, layer, output):
    geometry["join_parts"](objects,layer)
    bpy.ops.export_scene.gltf(filepath=str(output),export_format="GLB",use_selection=True,
                              export_apply=True,export_tangents=True,export_normals=True,
                              export_animations=False)


def author(root, parent, output):
    if output.exists():
        raise ValueError("Use a fresh output directory")
    if town["sha"](parent)!=PINNED_PARENT:
        raise ValueError("Parent runtime town does not match the B07+V5 checkpoint")
    for path,expected in INPUT_PINS.items():
        if expected and town["sha"](root/path)!=expected:
            raise ValueError(f"Source changed from its pin: {path}")
    output.mkdir(parents=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    layout=json.loads((root/(SOURCES/"bellwether-house-frontages-v1/layout.json")).read_bytes())
    if not any(e["name"]=="B03 east household wall" for e in layout["facades"]):
        raise ValueError("B03 east facade is missing from the frontage layout")
    survey=json.loads((root/(SOURCES/"bellwether-shell-v4/authoring-receipt.json")).read_bytes())
    site=next(b for b in survey["buildings"] if b["id"]=="B03")
    ground=town["terrain_probe"](root/town["TERRAIN"])
    wall=load_named(root/FRONTAGE,["B03 east household wall"])
    closed_names=["Closed oak door plank" if i==0 else f"Closed oak door plank.{i:03d}" for i in range(7)]
    door_names=closed_names+["Forged strap","Forged strap.001","Hinge knuckle","Hinge knuckle.001",
                             "Latch plate","Thumb latch"]
    old_door=load_named(root/GARDEN,door_names)
    old_steps=load_named(root/GARDEN,["B03_front_step","Dressed stoop tread","Dressed stoop tread.001"])
    # Ensure work masters and measured materials share the same names.
    all_old=wall+old_door+old_steps
    cleared=output/"b03-openings.glb"
    removed=strip_sources(parent,cleared,all_old)
    solid=[];detail=[];walk=[]
    finishes={name:(bpy.data.materials.get(name) or town["material"](name,color,.88))
              for name,color in MAT_COLORS.items()}
    facade,anchors=make_facade(site,finishes["HordeTownStone"])
    solid.append(facade)
    east,north,south,door=anchors
    # The door is parked flat against the inside jamb, so retain its full
    # existing joinery as render-only detail while keeping the swept path open.
    add_open_leaf(old_door,detail,east,site["actualFloorY"],door)
    author_furniture(root,site,solid,detail)
    floor=site["actualFloorY"]
    # Main room floor stops at the east wall's inner plane. A separate doorway
    # strip crosses only the open aperture to meet the original exterior step.
    x0=site["engineX"]-site["width"]/2+.32
    x1=east-.53
    z0=north+.32;z1=south-.32
    floor_mesh=geometry["mesh"]("B03 interior walkable floor",[(x0,floor,z0),(x0,floor,z1),
        (x1,floor,z1),(x1,floor,z0)],[(0,1,2,3)],finishes["HordeTownStone"])
    walk.append(floor_mesh)
    threshold=geometry["mesh"]("B03 open-door threshold walkable",[
        (x1,floor,door[0]),(x1,floor,door[1]),
        (east+.02,floor,door[1]),(east+.02,floor,door[0])],[(0,1,2,3)],finishes["HordeTownStone"])
    walk.append(threshold)
    # Replace the old vertical tread faces with one continuous terrain-fitted
    # walk surface. The original Household doorstep triangles remain below it
    # as a preserved ground witness; the toe begins on that route's outer edge.
    toe_x=46.22
    centre=site["engineZ"]
    ramp_z0,ramp_z1=centre-2.65,centre+2.65
    toe_y0=ground(toe_x,ramp_z0)+paths["SURFACE_LIFT"]
    toe_y1=ground(toe_x,ramp_z1)+paths["SURFACE_LIFT"]
    # Reach floor height before the capsule touches the foundation. The two
    # shoulders feather into the wash path so it can also be crossed sideways.
    stations=(east+.02,east+.80,toe_x)
    widths=(ramp_z0,centre-.96,centre+.96,ramp_z1)
    ramp_points=[]
    for x in stations:
        for z in widths:
            y=floor if x<toe_x and z in widths[1:3] else ground(x,z)+paths["SURFACE_LIFT"]
            ramp_points.append((x,y,z))
    ramp_quads=[(i,i+1,i+5,i+4) for i in (0,1,2,4,5,6)]
    ramp=geometry["mesh"]("B03 terrain-fitted doorstep ramp",ramp_points,ramp_quads,finishes["HordeTownStone"])
    walk.append(ramp)
    # Export editable source first; split collision, detail and floor layers.
    bpy.data.orphans_purge(do_recursive=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(output/"garden-interior.blend"),compress=True)
    structure=output/"b03-structure.glb"; stock=output/"b03-domestic-details.glb"; floor_layer=output/"b03-floor.glb"
    export(solid,"B03GardenInteriorStructure",structure)
    export(detail,"B03GardenInteriorDetails",stock)
    export(walk,"B03GardenInteriorFloor",floor_layer)
    paths["write_planar_tangents"](floor_layer)
    opened=output/"opened-town.glb"
    added,_,_=town["join_town"](cleared,structure,opened)
    # Preserve the parent's protected visual-only collision suffix. New
    # structural indices go before the parent indices; B03 detail is appended
    # only after this reorder, where the generated detail count can exclude it.
    base_doc,_=town["read_glb"](cleared)
    doc,blocks=town["read_glb"](opened)
    solid_node=next(n for n in doc["nodes"] if n["name"]=="BellwetherSolid")
    for primitive in doc["meshes"][solid_node["mesh"]]["primitives"]:
        key=primitive["indices"]
        if key >= len(base_doc["accessors"]):
            raise ValueError("B03 structural primitive introduced an unbudgeted material slot")
        parent_count=base_doc["accessors"][key]["count"]
        stream=town["read_accessor"](doc,blocks,key)
        if len(stream)>parent_count:
            town["write_accessor"](doc,blocks,key,np.concatenate((stream[parent_count:],stream[:parent_count])))
    town["save_glb"](opened,doc,blocks)
    furnished=output/"furnished-town.glb"
    visual_added,_,_=town["join_town"](opened,stock,furnished)
    runtime=output/parent.name
    walk_added,vertices,primitives=town["join_town"](furnished,floor_layer,runtime,node_name="BellwetherWalkable")
    if walk_added != 16 or primitives > 10:
        raise ValueError(f"Unexpected walkable layer: {walk_added} triangles, {primitives} primitives")
    doc,_=town["read_glb"](runtime)
    indices=sum(doc["accessors"][p["indices"]]["count"] for n in doc["meshes"] for p in n["primitives"])
    visual_doc,_=town["read_glb"](stock)
    visual_by_material={visual_doc["materials"][p["material"]]["name"]:
                        visual_doc["accessors"][p["indices"]]["count"]//3
                        for n in visual_doc["meshes"] for p in n["primitives"]}
    manifest=json.loads((parent.parent/"asset.manifest.json").read_bytes())
    manifest["budgets"].update(maxVertices=vertices,maxIndices=indices)
    manifest["lods"][0]["maxTriangles"]=indices//3
    town["save_json"](output/"asset.manifest.json",manifest)
    net_solid=added-sum(removed.values())
    header=output/"geometry.generated.h"
    rows=",".join(f'{{"{mat}",{count}u}}' for mat,count in sorted(visual_by_material.items()))
    header.write_text("#pragma once\n#include <array>\n#include <cstddef>\n#include <string_view>\n#include <utility>\n"
        "namespace horde::gameplay::bellwether {\n"
        f"inline constexpr std::size_t kGardenInteriorRemovedNetContacts={max(0,-net_solid)}, "
        f"kGardenInteriorAddedNetContacts={max(0,net_solid)}, kGardenInteriorFloor={walk_added}, "
        f"kGardenInteriorDetailTriangles={visual_added};\n"
        f"inline constexpr std::array<std::pair<std::string_view,std::size_t>,{len(visual_by_material)}> "
        "kGardenInteriorDetailByMaterial{{"+rows+"}};\n"
        "inline constexpr std::array<float,3> kGardenInteriorThreshold{{43.3f,-10.4085254f,118.2f}};\n"
        "inline constexpr std::array<float,3> kGardenInteriorExistingWindowFlame{{39.7799992f,-9.1585254f,123.64f}};\n"
        "inline constexpr std::array<float,3> kGardenInteriorExistingWindowLight{{39.7549992f,-9.0685254f,123.675f}};\n"
        "}\n",encoding="utf-8",newline="\n")
    receipt=dict(parentTownSha256=town["sha"](parent),runtimeTownSha256=town["sha"](runtime),
        parentManifestSha256=town["sha"](parent.parent/"asset.manifest.json"),
        manifestSha256=town["sha"](output/"asset.manifest.json"),recipeSha256=town["sha"](RECIPE),
        removed=removed,removedSolidTriangles=sum(removed.values()),addedSolidTriangles=added,
        netSolidTriangles=net_solid,addedWalkableTriangles=walk_added,renderOnlyTriangles=visual_added,
        renderOnlyByMaterial=visual_by_material,materialNames=sorted(MAT_COLORS),
        dimensionsEngine=[site["width"],site["depth"]],floorY=floor,eastWallX=east,
        exteriorWindowsKept=[[113.94,115.26,114.60],[121.01,122.57,121.79]],
        eastDoorOpening=[door[0],door[1],door[2],door[3]],
        interiorFloorXZ=[x0,x1,z0,z1],existingFlame=[39.7799992,-9.1585254,123.64],
        existingLight=[39.7549992,-9.0685254,123.675],vertices=vertices,indices=indices,
        doorstepRampXZ=[toe_x,east+.02,ramp_z0,ramp_z1],
        doorstepRampToeY=[toe_y0,toe_y1],doorFloorY=floor,
        retainedHouseholdDoorstepTriangles=20,
        forwardWalkWitnesses=[[47.,120.05],[44.6,118.2],[43.0,118.2],[40.2,118.2],[37.0,118.2],[34.0,118.2]],
        backwardWalkWitnesses=[[34.0,118.2],[37.0,118.2],[40.2,118.2],[43.0,118.2],[44.6,118.2],[47.,120.05]],
        primitiveCount=primitives,blender=bpy.app.version_string,
        masters={str(p):town["sha"](root/p) for p in INPUT_PINS if INPUT_PINS[p]})
    town["save_json"](output/"authoring-receipt.json",receipt)
    print(f"B03 interior: removed {sum(removed.values())}, added solid {added}, net {net_solid}; "
          f"floor +{walk_added}, visual {visual_added}, town {indices//3} triangles")


if __name__=="__main__":
    author(*(Path(arg).resolve() for arg in sys.argv[sys.argv.index("--")+1:]))

"""Open B06's west wall and furnish the Bellwether smithy.

Blender 5.2:
  --python tools/author-bellwether-smith-interior.py -- ROOT PARENT_TOWN NEW_OUTPUT

The input town is explicit so church, smith and mill layers can be composed in
order. The recipe removes only the registered upper west-wall pair, inserts
the physical frame/furniture before original material tails, then adds small
render-only tools after those tails. The old B06 yard is retained.
"""
import hashlib
import json
import math
from collections import Counter
from pathlib import Path
import runpy
import sys

import bpy
import numpy as np
from mathutils import Vector


HERE = Path(__file__).resolve()
SOURCE = Path("assets/models/world/source/bellwether-smith-interior-v1")
work = runpy.run_path(str(HERE.with_name("author-bellwether-mill-works.py")))
crossing = runpy.run_path(str(HERE.with_name("author-bellwether-mill-crossing.py")))
WALL_X = 98.3
WALL_Z = (148.2, 162.2)
WALL_BOTTOM = -12.993
WALL_TOP = -8.993
FLOOR_Y = -12.973
DOOR_Z = (154.2, 156.2)
DOOR_HEAD = -10.65
ROOM = (98.32, 116.0, 148.4, 162.0)
OUTSIDE_APRON = (96.65, 98.3, 154.2, 156.2)
MATERIAL_COLOURS = {
    "HordeTownStone": (.23, .20, .18),
    "HordeTavernTimber": (.22, .105, .064),
    "HordeHearthChar": (.084, .075, .067),
    "HordeTownRoofClay": (.22, .12, .084),
}


def finish(name):
    return bpy.data.materials.get(name) or work["material"](
        name, MATERIAL_COLOURS[name], .91)


def box(name, x0, x1, z0, z1, y0, y1, material, bevel=0.):
    return work["block"](name, x0, x1, z0, z1, y0, y1, material, bevel)


def mesh(name, points, faces, material):
    return crossing["mesh"](name, points, faces, material)


def beam(name, start, end, width, depth, material):
    start, end = Vector(start), Vector(end)
    axis = (end-start).normalized()
    guide = Vector((0,1,0)) if abs(axis.y)<.9 else Vector((0,0,1))
    across = axis.cross(guide).normalized()
    up = across.cross(axis)
    corners = [across*(a*width/2)+up*(b*depth/2)
               for a,b in ((-1,-1),(1,-1),(1,1),(-1,1))]
    return mesh(name,[tuple(p+offset) for p in (start,end) for offset in corners],
        [(0,1,2,3),(4,7,6,5),(0,4,5,1),(1,5,6,2),
         (2,6,7,3),(3,7,4,0)],material)


def wall_panel(name, z0, z1, y0, y1, stone):
    # Engine-space order faces west, like the removed B06 exterior wall.
    points=[(WALL_X,y0,z0),(WALL_X,y0,z1),(WALL_X,y1,z1),(WALL_X,y1,z0)]
    return mesh(name,points,[(0,1,2,3)],stone)


def contact_perimeter(name, x0, x1, z0, z1, y0, y1, material):
    """Four wall quads, with no caps; this compact footprint is the contact proxy."""
    parts=[]
    parts.append(mesh(name+" west contact",[(x0,y0,z0),(x0,y0,z1),(x0,y1,z1),(x0,y1,z0)],[(0,1,2,3)],material))
    parts.append(mesh(name+" east contact",[(x1,y0,z1),(x1,y0,z0),(x1,y1,z0),(x1,y1,z1)],[(0,1,2,3)],material))
    parts.append(mesh(name+" north contact",[(x1,y0,z0),(x0,y0,z0),(x0,y1,z0),(x1,y1,z0)],[(0,1,2,3)],material))
    parts.append(mesh(name+" south contact",[(x0,y0,z1),(x1,y0,z1),(x1,y1,z1),(x0,y1,z1)],[(0,1,2,3)],material))
    return parts


def turned_open_tub(name, centre, floor, wood):
    x,z=centre
    # Outer lower rim, flared staves, rolled top, then inner wall and bottom.
    profile=((.04,.29),(.10,.34),(.39,.405),(.66,.42),(.70,.395),
             (.67,.35),(.40,.335),(.12,.25),(.07,.12))
    sides=12
    points=[(x+r*math.cos(math.tau*i/sides),floor+h,z+r*math.sin(math.tau*i/sides))
            for h,r in profile for i in range(sides)]
    faces=[]
    for ring in range(len(profile)-1):
        for i in range(sides):
            a=ring*sides+i;b=ring*sides+(i+1)%sides
            faces.append((a,b,b+sides,a+sides))
    faces.extend((tuple(range(sides)),tuple(reversed(range((len(profile)-1)*sides,len(profile)*sides)))))
    return mesh(name,points,faces,wood)


def wall_opening(root, parent, output):
    doc,blocks=work["read_glb"](parent)
    materials=[m["name"] for m in doc["materials"]]
    node=next(n for n in doc["nodes"] if n["name"]=="BellwetherSolid")
    removed={}
    for primitive in doc["meshes"][node["mesh"]]["primitives"]:
        name=materials[primitive["material"]]
        if name!="HordeTownStone": continue
        positions=work["read_accessor"](doc,blocks,primitive["attributes"]["POSITION"])
        indices=work["read_accessor"](doc,blocks,primitive["indices"]).reshape(-1,3)
        faces=positions[indices]
        # The B06 west facade is one split upper quad; remove exactly its two
        # triangles and rebuild the three remaining panels around the opening.
        plane=np.all(np.abs(faces[:,:,0]-WALL_X)<.002,axis=1)
        height=np.all((faces[:,:,1]>=WALL_BOTTOM-.003)&(faces[:,:,1]<=WALL_TOP+.003),axis=1)
        extent=np.all((faces[:,:,2]>=WALL_Z[0]-.003)&(faces[:,:,2]<=WALL_Z[1]+.003),axis=1)
        full_panel=(np.ptp(faces[:,:,1],axis=1)>3.99)&(np.ptp(faces[:,:,2],axis=1)>13.99)
        selected=plane&height&extent&full_panel
        if selected.any():
            # Assert these are the registered high wall pair, not a nearby sill.
            if int(selected.sum())!=2:
                raise ValueError(f"Expected the exact two upper B06 west-wall triangles; got {selected.sum()}")
            removed[name]=int(selected.sum())
            work["write_accessor"](doc,blocks,primitive["indices"],indices[~selected].reshape(-1,1))
    if removed!={"HordeTownStone":2}:
        raise ValueError(f"B06 west wall triangles did not match the pinned opening: {removed}")
    work["save_glb"](output,doc,blocks)
    return removed


def walkable_key_counts(doc,blocks):
    nodes={n["name"]:n for n in doc["nodes"]}
    node=nodes["BellwetherWalkable"]
    counts=Counter()
    for primitive in doc["meshes"][node["mesh"]]["primitives"]:
        positions=work["read_accessor"](doc,blocks,primitive["attributes"]["POSITION"])
        indices=work["read_accessor"](doc,blocks,primitive["indices"]).reshape(-1,3)
        material=doc["materials"][primitive["material"]]["name"]
        for tri in positions[indices]:
            verts=tuple(sorted(tuple(int(round(float(v)*100000)) for v in p) for p in tri))
            counts[(material,verts)]+=1
    return counts


def key_digest(counts):
    rows=[]
    for (material,verts),count in sorted(counts.items()):
        rows.append((material,verts,count))
    return hashlib.sha256(json.dumps(rows,separators=(",",":")).encode()).hexdigest()


def create_world(root, ground):
    stone,oak,iron,clay=(finish(name) for name in
        ("HordeTownStone","HordeTavernTimber","HordeHearthChar","HordeTownRoofClay"))
    structural=[];visual=[];walk=[]

    # Retain the exterior B06 hardstand and replace only the two upper facade
    # faces with side panels and a lintel over a 2 m open doorway.
    structural.extend((wall_panel("B06 interior | north west facade infill",148.2,DOOR_Z[0],WALL_BOTTOM,WALL_TOP,stone),
                       wall_panel("B06 interior | south west facade infill",DOOR_Z[1],162.2,WALL_BOTTOM,WALL_TOP,stone),
                       wall_panel("B06 interior | west lintel infill",DOOR_Z[0],DOOR_Z[1],DOOR_HEAD,WALL_TOP,stone)))
    # Grounded timber casing is visible but kept out of the contact BVH.
    visual.extend((
        box("B06 interior | west door left oak jamb",98.22,98.46,154.04,154.18,FLOOR_Y,DOOR_HEAD+.06,oak,.020),
        box("B06 interior | west door right oak jamb",98.22,98.46,156.22,156.36,FLOOR_Y,DOOR_HEAD+.06,oak,.020),
        box("B06 interior | oak lintel",98.20,98.48,154.02,156.38,DOOR_HEAD,DOOR_HEAD+.17,oak,.025),
        box("B06 interior | stone doorstep",98.18,98.66,154.20,156.20,FLOOR_Y-.04,FLOOR_Y+.045,stone,.012)))

    # Two compact physical perimeters represent the forge base and heavy
    # bench; the forge/anvil/tub/tool geometry itself stays render-only.
    structural.extend(contact_perimeter("B06 forge base",109.65,112.05,148.92,151.10,
                                         FLOOR_Y,FLOOR_Y+.68,stone))
    structural.extend(contact_perimeter("B06 workbench footprint",107.02,109.58,159.05,159.94,
                                         FLOOR_Y,FLOOR_Y+.86,oak))

    # The four physical perimeters are a deliberate contact budget: 6 facade
    # triangles, 8 forge sides and 8 bench sides, all in existing material rows.
    # Blender quads export as two triangles.  Check the exported GLB counts in
    # main() so this remains correct across Blender's triangulation rules.

    # A level interior floor and two-face sloped apron are both walkable and
    # preserve the parent walkable keys. The apron reaches 1.65 m outdoors.
    x0,x1,z0,z1=ROOM
    walk.append(mesh("B06 interior | level stone floor",
        [(x0,FLOOR_Y+.018,z0),(x0,FLOOR_Y+.018,z1),(x1,FLOOR_Y+.018,z1),(x1,FLOOR_Y+.018,z0)],
        [(0,1,2),(0,2,3)],stone))
    ax0,ax1,az0,az1=OUTSIDE_APRON
    outside=[(ax0,ground(ax0,az0)+.018,az0),(ax0,ground(ax0,az1)+.018,az1)]
    inside=[(ax1,FLOOR_Y+.018,az0),(ax1,FLOOR_Y+.018,az1)]
    walk.append(mesh("B06 interior | sloped stone threshold apron",
        [outside[0],outside[1],inside[1],inside[0]],[(0,1,2),(0,2,3)],stone))

    floor=FLOOR_Y+.018
    # Forge opening faces south toward its anvil. Only its simple base
    # perimeter has physical contact; the full dressed masonry is visual-only.
    visual.extend((
        box("B06 smithy | forge lower plinth",109.65,112.05,148.92,151.10,floor,floor+.68,stone,.055),
        box("B06 smithy | forge rear wall",111.70,112.05,149.12,150.92,floor+.62,floor+2.32,stone,.045),
        box("B06 smithy | north firebox jamb",109.65,109.98,149.06,149.43,floor+.62,floor+1.76,stone,.035),
        box("B06 smithy | south firebox jamb",109.65,109.98,150.56,150.93,floor+.62,floor+1.76,stone,.035),
        box("B06 smithy | forge lintel",109.55,112.08,149.02,150.97,floor+1.68,floor+1.91,stone,.040),
        box("B06 smithy | stone hood",110.12,112.05,149.30,150.70,floor+1.88,floor+2.43,stone,.055),
        box("B06 smithy | hood throat",110.48,111.95,149.65,150.35,floor+2.40,floor+3.45,stone,.045),
        box("B06 smithy | dark charcoal bed",109.99,111.54,150.68,151.02,floor+.64,floor+.75,iron,.014),
        box("B06 smithy | refractory tile course",109.98,111.55,150.61,150.72,floor+.76,floor+.82,clay,.012)))
    # The anvil is a shaped wrought body on an end-grain block, not a single
    # rectangular placeholder.
    ax,az=107.20,152.50
    visual.extend((
        box("B06 smithy | end-grain anvil block",ax-.34,ax+.34,az-.27,az+.27,floor+.04,floor+.66,oak,.035),
        box("B06 smithy | anvil feet",ax-.34,ax+.34,az-.22,az+.22,floor+.61,floor+.75,iron,.035),
        box("B06 smithy | anvil waist",ax-.18,ax+.20,az-.14,az+.14,floor+.70,floor+.95,iron,.030),
        box("B06 smithy | striking face",ax-.30,ax+.31,az-.19,az+.19,floor+.92,floor+1.04,iron,.025)))
    horn=mesh("B06 smithy | tapering anvil horn",
        [(ax+.23,floor+.90,az-.12),(ax+.23,floor+.90,az+.12),
         (ax+.23,floor+1.03,az-.12),(ax+.23,floor+1.03,az+.12),
         (ax+.68,floor+.98,az-.035),(ax+.68,floor+.98,az+.035)],
        [(0,2,3,1),(0,1,5,4),(0,4,2),(1,3,5),(2,4,5,3)],iron)
    visual.append(horn)

    # Sturdy workbench with lower shelf and a timber vise. Physical collision
    # is the small perimeter above; all joinery remains render-only.
    bx,bz=108.30,159.50
    for dx in (-1.05,1.05):
        for dz in (-.30,.30):
            visual.append(box(f"B06 smithy | bench leg {dx}/{dz}",bx+dx-.065,bx+dx+.065,
                bz+dz-.065,bz+dz+.065,floor+.06,floor+.84,oak,.018))
    visual.append(box("B06 smithy | lower bench shelf",bx-1.14,bx+1.14,bz-.35,bz+.35,
                      floor+.32,floor+.39,oak,.018))
    for plank in range(5):
        zz=bz-.34+plank*.136
        visual.append(box(f"B06 smithy | split worktop board {plank+1}",bx-1.28,bx+1.28,
            zz,zz+.122,floor+.81,floor+.93,oak,.010))
    visual.extend((
        box("B06 smithy | vise jaw",bx-.92,bx-.47,bz-.40,bz-.30,floor+.88,floor+1.06,oak,.014),
        box("B06 smithy | vise screw",bx-.78,bx-.70,bz-.52,bz-.29,floor+.86,floor+.91,iron,.012)))

    # A hollow open quench tub with real shoulders, rim and two iron hoops.
    tub_x,tub_z=106.0,153.3
    sides=12
    profile=((0.03,.28),(.09,.34),(.44,.40),(.68,.42),(.70,.39),
             (.67,.34),(.41,.33),(.12,.24),(.06,.10))
    tub_points=[(tub_x+r*math.cos(math.tau*i/sides),floor+h,
                 tub_z+r*math.sin(math.tau*i/sides)) for h,r in profile for i in range(sides)]
    tub_faces=[]
    for ring in range(len(profile)-1):
        for i in range(sides):
            a=ring*sides+i;b=ring*sides+(i+1)%sides
            tub_faces.append((a,b,b+sides,a+sides))
    tub_faces.extend((tuple(range(sides)),tuple(reversed(range((len(profile)-1)*sides,len(profile)*sides)))))
    visual.append(mesh("B06 smithy | hollow quench tub",tub_points,tub_faces,oak))
    for height,radius in ((.12,.355),(.49,.405)):
        for side in range(sides):
            angle=math.tau*side/sides
            visual.append(beam(f"B06 smithy | quench tub stave {height}/{side}",
                (tub_x+radius*math.cos(angle),floor+height,tub_z+radius*math.sin(angle)),
                (tub_x+(radius-.06)*math.cos(angle),floor+height+.34,tub_z+(radius-.06)*math.sin(angle)),
                .010,.010,iron))

    # Wall-mounted tool board and billet rack sit beyond the clear west-door
    # aisle. Small tools and stock are intentionally render-only.
    tx,tz=104.20,149.20
    visual.append(box("B06 smithy | hanging tool board",tx-.95,tx+.95,tz-.06,tz+.08,floor+1.42,floor+2.55,oak,.025))
    for i in range(5):
        x=tx-.66+i*.32
        visual.append(beam(f"B06 smithy | iron tool peg {i+1}",(x,floor+2.22,tz-.08),(x,floor+2.04,tz-.08),.024,.024,iron))
    # Tongs, hammer and stock are recognizable at arm's length but do not
    # create a swarm of tiny collision faces.
    visual.extend((
        beam("B06 smithy | tongs handle left",(bx-.25,floor+.95,bz-.09),(bx+.10,floor+1.00,bz+.02),.035,.035,iron),
        beam("B06 smithy | tongs handle right",(bx-.24,floor+.95,bz+.09),(bx+.10,floor+1.00,bz-.02),.035,.035,iron),
        beam("B06 smithy | hammer haft",(bx+.42,floor+.95,bz-.18),(bx+.82,floor+1.00,bz-.05),.045,.045,oak),
        box("B06 smithy | hammer face",bx+.76,bx+.92,bz-.12,bz+.03,floor+.96,floor+1.10,iron,.018)))
    for i in range(4):
        zz=bz+.06+i*.10
        visual.append(box(f"B06 smithy | iron stock bar {i+1}",bx+.92,bx+1.22,
                         zz,zz+.028,floor+.94,floor+.975,iron,.006))

    # Interior south-side storage is on the room perimeter and remains clear
    # of the marked entry-to-forge line.
    rx,rz=114.62,155.60
    for side in (-1,1):
        visual.append(box(f"B06 smithy | stock rack upright {side}",
            rx+side*.76-.065,rx+side*.76+.065,rz-.12,rz+.12,floor+.05,floor+2.30,oak,.018))
    for level in (.55,1.10,1.75):
        visual.append(box(f"B06 smithy | stock rack shelf {level}",rx-.82,rx+.82,
            rz-.22,rz+.22,floor+level,floor+level+.075,oak,.014))
    for i in range(4):
        visual.append(box(f"B06 smithy | rack billets {i+1}",rx-.55,rx+.42,
            rz-.10+i*.06,rz-.072+i*.06,floor+1.19,floor+1.235,iron,.004))

    flame=(110.55,floor+1.02,151.12)
    light=(110.72,floor+1.32,151.04)
    return structural,visual,walk,flame,light


def accessor(doc,blocks,index):
    record=doc["accessors"][index]
    view=doc["bufferViews"][record["bufferView"]]
    if "byteStride" in view or record.get("byteOffset",0):
        raise ValueError("Smith interior requires tightly packed parent accessors")
    types={"SCALAR":1,"VEC2":2,"VEC3":3,"VEC4":4}
    dtype={5121:np.uint8,5123:np.uint16,5125:np.uint32,5126:np.float32}[record["componentType"]]
    return np.frombuffer(blocks[record["bufferView"]],dtype=dtype,
        count=record["count"]*types[record["type"]]).reshape(record["count"],types[record["type"]])


def remove_west_panel(parent,output):
    doc,blocks=work["read_glb"](parent)
    materials=[m["name"] for m in doc["materials"]]
    solid=next(n for n in doc["nodes"] if n["name"]=="BellwetherSolid")
    removed={}
    for primitive in doc["meshes"][solid["mesh"]]["primitives"]:
        if materials[primitive["material"]]!="HordeTownStone":continue
        positions=accessor(doc,blocks,primitive["attributes"]["POSITION"])
        indices=accessor(doc,blocks,primitive["indices"]).reshape(-1,3)
        faces=positions[indices]
        select=np.all(np.abs(faces[:,:,0]-WALL_X)<.002,axis=1)
        select &= np.all((faces[:,:,1]>=WALL_BOTTOM-.004)&(faces[:,:,1]<=WALL_TOP+.004),axis=1)
        select &= np.all((faces[:,:,2]>=WALL_Z[0]-.004)&(faces[:,:,2]<=WALL_Z[1]+.004),axis=1)
        select &= (np.ptp(faces[:,:,1],axis=1)>3.98)&(np.ptp(faces[:,:,2],axis=1)>13.98)
        if select.any():
            if int(select.sum())!=2:
                raise ValueError(f"Expected two upper B06 west-wall triangles; got {select.sum()}")
            removed["HordeTownStone"]=int(select.sum())
            work["write_accessor"](doc,blocks,primitive["indices"],indices[~select].reshape(-1,1))
    if removed!={"HordeTownStone":2}:
        raise ValueError(f"The surveyed west opening did not match its exact source faces: {removed}")
    work["save_glb"](output,doc,blocks)
    return removed


def triangle_counts(glb):
    doc,_=work["read_glb"](glb)
    counts=Counter()
    for meshdoc in doc["meshes"]:
        for primitive in meshdoc["primitives"]:
            name=doc["materials"][primitive["material"]]["name"]
            counts[name]+=doc["accessors"][primitive["indices"]]["count"]//3
    return dict(counts)


def walkable_keys(doc,blocks):
    node=next(n for n in doc["nodes"] if n["name"]=="BellwetherWalkable")
    keys=Counter()
    for primitive in doc["meshes"][node["mesh"]]["primitives"]:
        material=doc["materials"][primitive["material"]]["name"]
        positions=accessor(doc,blocks,primitive["attributes"]["POSITION"])
        indices=accessor(doc,blocks,primitive["indices"]).reshape(-1,3)
        for triangle in positions[indices]:
            vertices=tuple(sorted(tuple(int(round(float(c)*100000)) for c in point) for point in triangle))
            keys[(material,vertices)]+=1
    return keys


def digest_keys(keys):
    rows=[(material,vertices,count) for (material,vertices),count in sorted(keys.items())]
    return hashlib.sha256(json.dumps(rows,separators=(",",":")).encode()).hexdigest()


def main(root,parent,output):
    root,parent,output=map(Path.resolve,(root,parent,output))
    if output.exists():raise ValueError("Choose a fresh smith-interior output directory")
    parent_manifest=parent.with_name("asset.manifest.json")
    if not parent.exists() or not parent_manifest.exists():
        raise ValueError("Input town GLB and adjacent asset manifest are required")
    layout_path=root/SOURCE/"layout.json"
    layout=json.loads(layout_path.read_text(encoding="utf-8"))
    bpy.ops.wm.read_factory_settings(use_empty=True)
    terrain=root/work["TERRAIN"]
    ground=work["terrain_probe"](terrain)
    bpy.data.orphans_purge(do_recursive=True)
    old_walk_doc,old_walk_blocks=work["read_glb"](parent)
    original_walk_keys=walkable_keys(old_walk_doc,old_walk_blocks)

    # Use existing opaque town finish rows; no additional materials/textures.
    for name in MATERIAL_COLOURS: finish(name)
    structural,visual,walk,flame,light=create_world(root,ground)
    all_parts=structural+visual+walk
    if not all_parts or any(not isinstance(obj,bpy.types.Object) or obj.type!="MESH" or
                            obj.name not in bpy.context.scene.objects for obj in all_parts):
        raise ValueError("Every smith opening/furniture mesh must be in the export inventory")
    if len(walk)!=2:
        raise ValueError(f"Smith floor mesh inventory changed: {len(walk)=}")
    output.mkdir(parents=True)
    master=output/"bellwether-smith-interior.blend"
    bpy.ops.wm.save_as_mainfile(filepath=str(master),compress=True)

    def export_layer(parts,node,path):
        crossing["join_parts"](parts,node)
        bpy.ops.export_scene.gltf(filepath=str(path),export_format="GLB",use_selection=True,
            export_apply=True,export_normals=True,export_tangents=True,export_animations=False)

    structural_source=output/"smith-interior-structure.glb"
    visual_source=output/"smith-interior-details.glb"
    floor_source=output/"smith-interior-floor.glb"
    export_layer(structural,"SmithInteriorStructure",structural_source)
    export_layer(visual,"SmithInteriorDetail",visual_source)
    export_layer(walk,"SmithInteriorWalkable",floor_source)

    cleared=output/parent.name
    removed=remove_west_panel(parent,cleared)
    before_doc,_=work["read_glb"](cleared)
    structural_added,_,_=work["join_town"](cleared,structural_source,output/"smith-structure-appended.glb")
    with_structure=output/"smith-interior-structure-inserted.glb"
    inserted_doc,inserted_blocks=work["read_glb"](output/"smith-structure-appended.glb")
    solid=next(n for n in inserted_doc["nodes"] if n["name"]=="BellwetherSolid")
    previous_solid=next(n for n in before_doc["nodes"] if n["name"]=="BellwetherSolid")
    previous_primitives={inserted_doc["materials"][p["material"]]["name"]:p
                         for p in before_doc["meshes"][previous_solid["mesh"]]["primitives"]}
    for primitive in inserted_doc["meshes"][solid["mesh"]]["primitives"]:
        name=inserted_doc["materials"][primitive["material"]]["name"]
        old=previous_primitives[name]
        old_count=before_doc["accessors"][old["indices"]]["count"]
        indices=accessor(inserted_doc,inserted_blocks,primitive["indices"])
        if len(indices)<old_count:raise ValueError("Structural append lost original solid indices")
        if len(indices)>old_count:
            work["write_accessor"](inserted_doc,inserted_blocks,primitive["indices"],
                                   np.concatenate((indices[old_count:],indices[:old_count])))
    work["save_glb"](with_structure,inserted_doc,inserted_blocks)
    with_visual=output/"smith-interior-with-details.glb"
    visual_added,_,_=work["join_town"](with_structure,visual_source,with_visual)
    result=output/parent.name
    ground_added,vertices,primitive_count=work["join_town"](
        with_visual,floor_source,result,node_name="BellwetherWalkable")
    doc,blocks=work["read_glb"](result)
    final_walk_keys=walkable_keys(doc,blocks)
    for key,count in original_walk_keys.items():
        if final_walk_keys[key]<count:
            raise ValueError("Smith interior rewrote or removed an original walkable triangle key")
    original_walk_digest=digest_keys(original_walk_keys)

    structural_counts=triangle_counts(structural_source)
    visual_counts=triangle_counts(visual_source)
    floor_counts=triangle_counts(floor_source)
    structural_total=sum(structural_counts.values())
    visual_total=sum(visual_counts.values())
    ground_total=sum(floor_counts.values())
    if structural_total!=22:
        raise ValueError(f"Smith structural proxy triangle budget changed: {structural_total}")
    if structural_total!=structural_added or visual_total!=visual_added or ground_total!=ground_added:
        raise ValueError("Smith layer mesh inventories differ from the GLB exports")
    net_render_solid=structural_total+visual_total-sum(removed.values())
    net_contact=structural_total-sum(removed.values())
    if net_contact>20 or ground_total!=4:
        raise ValueError(f"Smith layer exceeds its contact budget: {net_contact=} {ground_total=}")
    indices=sum(doc["accessors"][p["indices"]]["count"]
                for mesh_doc in doc["meshes"] for p in mesh_doc["primitives"])
    manifest=json.loads(parent_manifest.read_bytes())
    manifest["budgets"].update(maxVertices=vertices,maxIndices=indices)
    manifest["lods"][0]["maxTriangles"]=indices//3
    work["save_json"](output/"asset.manifest.json",manifest)

    def count_rows(counts):
        return ",".join(f'{{"{name}",{count}u}}' for name,count in sorted(counts.items()))
    mats=sorted(set(structural_counts)|set(visual_counts)|set(removed)|set(floor_counts))
    structural_values={m:structural_counts.get(m,0) for m in mats}
    visual_values={m:visual_counts.get(m,0) for m in mats}
    removed_values={m:removed.get(m,0) for m in mats}
    header=output/"geometry.generated.h"
    header.write_text("#pragma once\n#include <array>\n#include <cstddef>\n#include <string_view>\n\n"
        "namespace horde::gameplay::bellwether {\n"
        "struct SmithInteriorMaterialTriangleCount { std::string_view material; std::size_t triangles; };\n"
        f"inline constexpr std::size_t kBellwetherSmithInteriorAddedPhysicalTriangles={structural_total};\n"
        f"inline constexpr std::size_t kBellwetherSmithInteriorVisualOnlyTriangles={visual_total};\n"
        f"inline constexpr std::size_t kBellwetherSmithInteriorRemovedOriginalTriangles={sum(removed.values())};\n"
        f"inline constexpr std::size_t kBellwetherSmithInteriorExtraSolidTriangles={net_render_solid};\n"
        f"inline constexpr std::size_t kBellwetherSmithInteriorNetContactTriangles={net_contact};\n"
        f"inline constexpr std::size_t kBellwetherSmithInteriorAddedGroundTriangles={ground_total};\n"
        f"inline constexpr std::array<SmithInteriorMaterialTriangleCount,{len(mats)}> kBellwetherSmithInteriorPhysicalByMaterial{{{{{count_rows(structural_values)}}}}};\n"
        f"inline constexpr std::array<SmithInteriorMaterialTriangleCount,{len(mats)}> kBellwetherSmithInteriorVisualByMaterial{{{{{count_rows(visual_values)}}}}};\n"
        f"inline constexpr std::array<SmithInteriorMaterialTriangleCount,{len(mats)}> kBellwetherSmithInteriorRemovedByMaterial{{{{{count_rows(removed_values)}}}}};\n"
        f"inline constexpr std::array<float,2> kBellwetherSmithInteriorDoorXZ{{{{98.3f,155.2f}}}};\n"
        f"inline constexpr float kBellwetherSmithInteriorFloorY={FLOOR_Y:.6f}f;\n"
        f"inline constexpr std::array<float,3> kBellwetherSmithInteriorFlame{{{{{flame[0]:.6f}f,{flame[1]:.6f}f,{flame[2]:.6f}f}}}};\n"
        f"inline constexpr std::array<float,3> kBellwetherSmithInteriorLight{{{{{light[0]:.6f}f,{light[1]:.6f}f,{light[2]:.6f}f}}}};\n"
        "} // namespace horde::gameplay::bellwether\n",encoding="utf-8",newline="\n")
    (root/SOURCE/"geometry.generated.h").write_bytes(header.read_bytes())

    receipt=dict(feature=layout["feature"],parentTownSha256=work["sha"](parent),
        parentManifestSha256=work["sha"](parent_manifest),runtimeTownSha256=work["sha"](result),
        manifestSha256=work["sha"](output/"asset.manifest.json"),
        structuralSourceSha256=work["sha"](structural_source),
        visualSourceSha256=work["sha"](visual_source),walkableSourceSha256=work["sha"](floor_source),
        layoutSha256=work["sha"](layout_path),recipeSha256=work["sha"](HERE),
        removedSolidTriangles=removed,addedPhysicalTriangles=structural_counts,
        addedPhysicalTotal=structural_total,addedVisualOnlyTriangles=visual_counts,
        addedVisualOnlyTotal=visual_total,netSolidTriangles=net_render_solid,
        netContactTriangles=net_contact,addedWalkableTriangles=floor_counts,
        addedWalkableTotal=ground_total,originalWalkableKeysSha256=original_walk_digest,
        retainedOriginalWalkableKeys=True,doorXZ=[WALL_X,155.2],doorClearWidthMetres=2.0,
        entryFloorY=FLOOR_Y,playerCameraOutside=[97.0,-11.45,155.2],
        playerCameraInside=[101.0,-11.45,155.2],walkCoordinatesXZ=layout["playerReview"]["walkCoordinatesXZ"],
        interiorFlame=flame,interiorLight=light,townVertices=vertices,townIndices=indices,
        townTriangles=indices//3,primitiveCount=primitive_count,blender=bpy.app.version_string,
        files={p.name:work["sha"](p) for p in (master,structural_source,visual_source,floor_source,
            result,output/"asset.manifest.json",header)})
    work["save_json"](output/"authoring-receipt.json",receipt)
    (root/SOURCE/"authoring-receipt.json").write_bytes((output/"authoring-receipt.json").read_bytes())
    (root/SOURCE/"bellwether-smith-interior.blend").write_bytes(master.read_bytes())
    print(json.dumps({"town":str(result),"townSha256":receipt["runtimeTownSha256"],
        "removed":removed,"physical":structural_counts,"visualOnly":visual_counts,
        "ground":floor_counts,"netContact":net_contact,
        "walkableKeyDigest":original_walk_digest},indent=2))


if __name__=="__main__":
    args=[Path(value).resolve() for value in sys.argv[sys.argv.index("--")+1:]]
    if len(args)!=3:
        raise ValueError("Expected repository ROOT, explicit INPUT_TOWN GLB, and fresh OUTPUT directory")
    main(*args)

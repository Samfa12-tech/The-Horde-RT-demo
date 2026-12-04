"""Open B07's market loading door and east entrance. Run under Blender 5.2.

Arguments after -- are the repository root, parent town GLB and a fresh output directory.
Reads the town manifest beside the GLB. The receipt pins the actual parent bytes.
"""
import json
from pathlib import Path
import runpy
import sys

import bpy
import numpy as np

HERE = Path(__file__).resolve().parent
town = runpy.run_path(str(HERE / "author-bellwether-mill-works.py"))
mesh = runpy.run_path(str(HERE / "author-bellwether-mill-crossing.py"))
paths = runpy.run_path(str(HERE / "author-bellwether-paths.py"))
rooms = runpy.run_path(str(HERE / "author-bellwether-house-b.py"))
SOURCES = Path("assets/models/world/source")
SHELL = SOURCES / "bellwether-shell-v4/bellwether-shell-v4.blend"
STORE = SOURCES / "bellwether-working-square-v1/working-square.blend"
FINISHES = ("HordeTownStone", "HordeTavernTimber", "HordeTownRoofClay", "HordeHearthChar")


def load_parts(path, test):
    with bpy.data.libraries.load(str(path.resolve()), link=False) as (library, loaded):
        loaded.objects = [name for name in library.objects if test(name)]
    return loaded.objects


def strip_closed_shell(parent, output, old_parts):
    doc, blocks = town["read_glb"](parent)
    solid = next(n for n in doc["nodes"] if n["name"] == "BellwetherSolid")
    counts = {}
    for primitive in doc["meshes"][solid["mesh"]]["primitives"]:
        material = doc["materials"][primitive["material"]]["name"]
        positions = town["read_accessor"](doc, blocks, primitive["attributes"]["POSITION"])
        key = primitive["indices"]
        triangles = town["read_accessor"](doc, blocks, key).reshape(-1, 3)
        remove = np.zeros(len(triangles), dtype=bool)
        for obj in old_parts:
            # The shell master used neutral masonry. Its runtime row is town stone.
            src = obj.data.materials[0].name.split(".")[0] if obj.data.materials else ""
            expected = "HordeTownStone" if obj.name.startswith("B07_") else src
            if expected != material:
                continue
            points = {(v.co.x, v.co.z, -v.co.y) for v in obj.data.vertices}
            lo, hi = np.min(list(points), axis=0), np.max(list(points), axis=0)
            nearby = np.flatnonzero(((positions >= lo) & (positions <= hi)).all(axis=1))
            member = np.zeros(len(positions), dtype=bool)
            member[nearby] = [tuple(positions[i]) in points for i in nearby]
            owned = member[triangles].all(axis=1)
            obj.data.calc_loop_triangles()
            if owned.sum() != len(obj.data.loop_triangles) or (owned & remove).any():
                raise ValueError(f"Could not isolate original {obj.name} faces: {owned.sum()}")
            remove |= owned
            counts[obj.name] = int(owned.sum())
        if remove.any():
            town["write_accessor"](doc, blocks, key, triangles[~remove].reshape(-1, 1))
    if len(counts) != len(old_parts):
        raise ValueError("Store object has no admitted material")
    town["save_glb"](output, doc, blocks)
    return counts


def author(root, parent, output):
    if output.exists():
        raise ValueError("Use a fresh output directory")
    output.mkdir(parents=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    ground = town["terrain_probe"](root / town["TERRAIN"])
    survey = json.loads((root / SHELL.with_name("authoring-receipt.json")).read_bytes())
    site = next(b for b in survey["buildings"] if b["id"] == "B07")
    cx, cz = site["engineX"], site["engineZ"]
    west, east = cx - site["width"]/2, cx + site["width"]/2
    north, south = cz - site["depth"]/2, cz + site["depth"]/2
    floor, bottom = site["actualFloorY"], site["foundationBottomY"]
    top = floor + site["wallHeight"] - .02
    old_shell = load_parts(root / SHELL, lambda n: n in
                           {"B07_closed_walls", "B07_stone_foundation", "B07_front_step"})
    leaves = load_parts(root / STORE, lambda n: n.startswith(("Store door plank", "Store door strap", "Store latch")))
    step = load_parts(root / STORE, lambda n: n == "Store worn doorstep")
    if (len(old_shell), len(leaves), len(step)) != (3, 10, 1):
        raise ValueError("Expected the original store wall blocks, threshold and seven-board leaf")
    cleared = output / "openings.glb"
    removed = strip_closed_shell(parent, cleared, [*old_shell, *leaves, *step])
    colours = ((.35,.30,.22),(.29,.18,.094),(.24,.125,.072),(.06,.05,.04))
    finishes = []
    for name, colour in zip(FINISHES, colours, strict=True):
        finishes.append(bpy.data.materials.get(name) or town["material"](name, colour, .88))
    stone, oak, clay, iron = finishes
    solid, detail, walk = [], [], []

    def box(name, x0, x1, z0, z1, y0, y1, finish=stone):
        solid.append(town["block"](name,x0,x1,z0,z1,y0,y1,finish))

    def deck(name, x0, x1, z0, z1, heights):
        coords = ((x0,z0),(x0,z1),(x1,z1),(x1,z0))
        walk.append(mesh["mesh"](name, [(x,y,z) for (x,z),y in zip(coords, heights, strict=True)],
                                 [(0,1,2,3)], stone))

    # Retain the original north stone jambs and east timber surround. The east
    # loading lane is nearly a metre below the warehouse floor. The incline is
    # inside the store so the existing lamp and outdoor approach stay put.
    nl, nr = cx-.90, cx+.90
    el, er = cz-.56, cz+.56
    low = ground(east+.18,cz)+.125
    box("West wall",west,west+.32,north,south,bottom,top)
    window_left,window_right=cx-.74,cx+1.22
    box("Packing room west pier",west+.32,window_left,south-.32,south,bottom,top)
    box("Packing room east pier",window_right,east,south-.32,south,bottom,top)
    box("Packing room window sill",window_left,window_right,south-.32,south,bottom,floor+1.18)
    box("Packing room window head",window_left,window_right,south-.32,south,floor+2.64,top)
    box("Oak window mullion",cx+.18,cx+.26,south-.28,south-.12,floor+1.18,floor+2.64,oak)
    box("North west cheek",west+.32,nl,north,north+.32,bottom,top)
    box("North east cheek",nr,east,north,north+.32,bottom,top)
    box("North loading architrave",nl,nr,north,north+.32,floor+2.42,top)
    box("East wall to loading bay",east-.32,east,north+.32,el,bottom,top)
    box("East wall beyond loading bay",east-.32,east,er,south-.32,bottom,top)
    box("East loading lintel",east-.32,east,el,er,low+2.23,top)
    ramp_start, ramp_end = east-3.8, east-.52
    deck("Store main floor",west,ramp_start,north,south,[floor]*4)
    deck("North work floor",ramp_start,east,north,el,[floor]*4)
    deck("South storage floor",ramp_start,east,er,south,[floor]*4)
    deck("Inside loading incline",ramp_start,ramp_end,el,er,[floor,floor,low,low])
    deck("East sill",ramp_end,east+.23,el,er,[low]*4)
    toe=east+1.02
    deck("East lane toe",east+.23,toe,el,er,[low,low,ground(toe,er)+.022,ground(toe,el)+.022])
    # Solid side cheeks retain goods on the raised floor beside the incline.
    for z in (el, er):
        panel=[(ramp_start,floor,z),(east,floor,z),(east,low-.09,z),(ramp_end,low-.09,z)]
        solid.append(mesh["mesh"]("Stone incline retaining cheek",panel,[(0,1,2,3)],stone))
    toe=north-2.15
    deck("Market entrance ramp",nl,nr,toe,north,
         [ground(nl,toe)+.028,floor,floor,ground(nr,toe)+.028])
    for x, flip in ((nl,False),(nr,True)):
        pts=[(x,ground(x,toe)-.04,toe),(x,ground(x,toe)+.028,toe),
             (x,floor,north),(x,bottom,north)]
        solid.append(mesh["mesh"]("Market ramp cheek",pts,[(3,2,1,0) if flip else (0,1,2,3)],stone))

    # Hang the existing east leaf open on the inside of the south jamb.
    for obj in leaves:
        leaf=obj.copy()
        leaf.data=obj.data.copy()
        bpy.context.collection.objects.link(leaf)
        for vert in leaf.data.vertices:
            x, z = vert.co.x, -vert.co.y
            vert.co.x = east+(z-er)
            vert.co.y = -(er-(x-(east+.12)))
        leaf.data.materials[0]=bpy.data.materials[obj.data.materials[0].name.split(".")[0]]
        solid.append(leaf)

    # Split loading shutters lie flat on the north wall by day. Through the
    # real aperture the player sees the clerk's counter and the stock beyond.
    for side in (-1,1):
        start=cx+side*1.42
        box("Folded oak loading shutter",start-.43,start+.43,north-.135,north-.065,floor+.04,floor+2.24,oak)
        for y in (.35,1.73):
            box("Loading shutter strap",start-.34,start+.34,north-.15,north-.13,floor+y,floor+y+.06,iron)
    bx,bz=west+2.0,north+4.1
    box("Raised stock chest",bx-1,bx+1,bz-.58,bz+.58,floor+.1,floor+.82,oak)
    box("Chest plinth",bx-.93,bx+.93,bz-.49,bz+.49,floor,floor+.14,iron)
    box("Overhanging chest lid",bx-1.04,bx+1.04,bz-.61,bz+.61,floor+.82,floor+.90,oak)
    for x in (bx-.78,bx+.78):
        box("Chest band",x-.03,x+.03,bz-.60,bz-.576,floor+.14,floor+.85,iron)
    # A packing bench along the back wall leaves a continuous central aisle.
    bx,bz=cx+.25,south-1.0
    for x in (bx-1.11,bx+1.11):
        box("Bench trestle",x-.075,x+.075,bz-.36,bz+.36,floor,floor+.78,oak)
    box("Pegged bench stretcher",bx-1.15,bx+1.15,bz-.065,bz+.065,floor+.20,floor+.29,oak)
    box("Bench top",bx-1.35,bx+1.35,bz-.45,bz+.45,floor+.78,floor+.88,oak)
    def reuse(path,predicate,delta,label):
        parts=load_parts(root/path,predicate)
        if not parts: raise ValueError(f"Missing {label} source")
        for part in parts:
            obj=part.copy()
            obj.data=part.data.copy()
            bpy.context.collection.objects.link(obj)
            for vert in obj.data.vertices:
                vert.co.x+=delta[0];vert.co.y-=delta[2];vert.co.z+=delta[1]
            for i,mat in enumerate(part.data.materials):
                obj.data.materials[i]=bpy.data.materials[mat.name.split(".")[0]]
            obj.name=label+" "+part.name
            detail.append(obj)
    reuse(STORE,lambda n:n=="Store bench parcel",(bx-63.82,floor+.88+12.237,bz-151.45),"Packing bench")
    # A filled ceramic jar reuses the provisions-house potter's pattern.
    reuse(SOURCES/"bellwether-house-b-v1/house-b.blend",lambda n:n=="Storage jar 1",
          (bx+.77-33.40,floor+.88+6.42,bz-91.09),"Salt jar")
    # These casks sit on a continuous rack. Its simple collision footprint
    # keeps the person in the aisle without adding each hoop to the contact BVH.
    rack_x,rack_z=west+1.04,south-2.72
    box("Cask rack",rack_x-.56,rack_x+.61,rack_z-1.18,rack_z+1.18,floor,floor+.77,oak)
    for offset in (-.72,0.,.72):
        reuse(STORE,lambda n:n=="Store staved cask" or n in
              ("Cask iron hoop","Cask iron hoop.001","Cask iron hoop.002"),
              (rack_x-65.15,floor+.77+12.675,rack_z+offset-150.86),"Bonded stock")
    # A tally slate and folded ledger make the bench a working counter.
    box("Ledger cover",bx-.64,bx-.26,bz-.22,bz+.05,floor+.884,floor+.918,iron)
    box("Ledger pages",bx-.63,bx-.27,bz-.21,bz+.04,floor+.918,floor+.935,clay)
    box("Shelf backing",west+.39,west+.49,north+1.28,north+3.13,floor+1.28,floor+1.52,oak)
    box("Jar shelf",west+.44,west+.93,north+1.25,north+3.16,floor+1.34,floor+1.41,oak)
    for offset in (1.59,2.20,2.80):
        reuse(SOURCES/"bellwether-house-b-v1/house-b.blend",lambda n:n=="Storage jar 2",
              (west+.68-34.0,floor+1.41+6.42,north+offset-91.09),"Preserves")
    # Reuse the actual B04 burner and the measured separation of its wick and
    # light. The inventory and the near emitter are built from the same anchor.
    lamp_x,lamp_z=bx-1.02,bz+.19
    lamp_y=floor+.88+.167
    reuse(SOURCES/"bellwether-house-b-v1/house-b.blend",lambda n:n in
          ("Oil lamp spill plate","Oil lamp wick holder","Oil lamp wick","Earthenware oil cup"),
          (lamp_x-36.36,lamp_y+5.7176094,lamp_z-99.64),"Packing lamp")
    # Save an editable, single-layer master before joined export.
    bpy.data.orphans_purge(do_recursive=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(output/"store-room.blend"),compress=True)
    source_solid,source_detail,source_walk=output/"store-solids.glb",output/"store-stock.glb",output/"store-floor.glb"
    rooms["export_layer"](solid,"StoreRoomStructure",source_solid)
    rooms["export_layer"](detail,"StoreRoomStock",source_detail)
    rooms["export_layer"](walk,"StoreRoomFloor",source_walk)
    paths["write_planar_tangents"](source_walk)
    with_solids=output/"store-structure.glb"
    added,_,_=town["join_town"](cleared,source_solid,with_solids)
    # Put each new structure before the original solid indices. The tail names
    # retained by the hearth and market render-only collision masks stay valid.
    before,_=town["read_glb"](cleared)
    doc,blocks=town["read_glb"](with_solids)
    node=next(n for n in doc["nodes"] if n["name"]=="BellwetherSolid")
    for prim in doc["meshes"][node["mesh"]]["primitives"]:
        key=prim["indices"]
        count=before["accessors"][key]["count"]
        data=town["read_accessor"](doc,blocks,key)
        if len(data)>count:
            town["write_accessor"](doc,blocks,key,np.concatenate((data[count:],data[:count])))
    town["save_glb"](with_solids,doc,blocks)
    result=output/parent.name
    with_stock=output/"store-with-stock.glb"
    ornaments,_,_=town["join_town"](with_solids,source_detail,with_stock)
    stock,_=town["read_glb"](source_detail)
    visual_counts={stock["materials"][p["material"]]["name"]:stock["accessors"][p["indices"]]["count"]//3
                   for m in stock["meshes"] for p in m["primitives"]}
    ground_added,vertices,prim_count=town["join_town"](with_stock,source_walk,result,node_name="BellwetherWalkable")
    doc,_=town["read_glb"](result)
    indices=sum(doc["accessors"][p["indices"]]["count"] for m in doc["meshes"] for p in m["primitives"])
    manifest=json.loads((parent.parent/"asset.manifest.json").read_bytes())
    manifest["budgets"].update(maxVertices=vertices,maxIndices=indices)
    manifest["lods"][0]["maxTriangles"]=indices//3
    town["save_json"](output/"asset.manifest.json",manifest)
    net=added+ornaments-sum(removed.values())
    print(f"Store solid change {net}, walkable +{ground_added}, total {indices//3} triangles")
    header=output/"geometry.generated.h"
    rows=",".join(f'{{"{mat}",{count}u}}' for mat,count in sorted(visual_counts.items()))
    header.write_text("#pragma once\n#include <array>\n#include <cstddef>\n#include <string_view>\n#include <utility>\n"
                      "namespace horde::gameplay::bellwether {\n"
                      f"inline constexpr std::size_t kStoreRoomExtraSolid={net}, kStoreRoomExtraGround={ground_added}, "
                      f"kStoreRoomStockTriangles={ornaments};\n"
                      f"inline constexpr std::array<std::pair<std::string_view,std::size_t>,{len(visual_counts)}> "
                      "kStoreRoomStockByMaterial{{"+rows+"}};\n"
                      f"inline constexpr std::array<float,3> kStorePackingFlame{{{{{lamp_x:.6f}f,{lamp_y:.6f}f,{lamp_z:.6f}f}}}};\n"
                      f"inline constexpr std::array<float,3> kStorePackingLight{{{{{lamp_x:.6f}f,{lamp_y+.066:.6f}f,{lamp_z:.6f}f}}}};\n"
                      "}\n",encoding="utf-8")
    town["save_json"](output/"authoring-receipt.json",dict(
        parentTownSha256=town["sha"](parent),runtimeTownSha256=town["sha"](result),
        parentManifestSha256=town["sha"](parent.parent/"asset.manifest.json"),
        manifestSha256=town["sha"](output/"asset.manifest.json"),
        recipeSha256=town["sha"](Path(__file__)),removed=removed,addedSolid=added,
        netSolid=net,renderOnly=visual_counts,addedWalkable=ground_added,interiorFloor=floor,
        marketEntry=[cx,north],eastEntry=[east,cz],eastSill=low,
        vertices=vertices,indices=indices,primitiveCount=prim_count,
        masters={str(p):town["sha"](root/p) for p in (SHELL,STORE,SOURCES/"bellwether-house-b-v1/house-b.blend")}))
if __name__=="__main__":
    author(*(Path(s).resolve() for s in sys.argv[sys.argv.index("--")+1:]))

"""Open the surveyed B05 loading door and furnish the mill's grinding floor.

Run in Blender with arguments after --: checkout, parent town GLB, new output.
"""
import json
import math
from pathlib import Path
import runpy
import sys

import bpy
import numpy as np


HERE = Path(__file__).resolve()
store = runpy.run_path(str(HERE.with_name("author-bellwether-store-room.py")))
town, geom, rooms, paths = (store[key] for key in ("town", "mesh", "rooms", "paths"))
garden = runpy.run_path(str(HERE.with_name("author-bellwether-garden-interior.py")))
SHELL = store["SHELL"]
TAVERN = store["SOURCES"] / "bellwether-tavern-v1/bellwether-tavern-v1.blend"


def author(root, parent, output):
    output.mkdir()
    bpy.ops.wm.read_factory_settings(use_empty=True)
    survey = json.loads((root/SHELL.with_name("authoring-receipt.json")).read_bytes())
    mill = next(b for b in survey["buildings"] if b["id"] == "B05")
    floor = mill["actualFloorY"]
    w, e = mill["engineX"]-mill["width"]/2, mill["engineX"]+mill["width"]/2
    n, s = mill["engineZ"]-mill["depth"]/2, mill["engineZ"]+mill["depth"]/2
    zc = mill["engineZ"]
    door = store["load_parts"](root/TAVERN,lambda name: name.startswith(("B05_west_door_plank","B05_door_strap","B05_door_latch")))
    shell = store["load_parts"](root/SHELL,lambda name: name in ("B05_closed_walls","B05_stone_foundation"))
    if len(door)!=10 or len(shell)!=2:
        raise ValueError("Expected seven original west door planks, two straps, latch and two shell blocks")
    cleared = output/"open-mill.glb"
    removed = garden["strip_sources"](parent,cleared,shell+door)
    colours = ((.35,.30,.22),(.29,.18,.094),(.24,.125,.072),(.06,.05,.04))
    stone,oak,clay,iron = [bpy.data.materials.get(name) or town["material"](name,colour,.88)
                          for name,colour in zip(store["FINISHES"],colours,strict=True)]
    solid,decor,walk = [],[],[]
    def block(name,x0,x1,z0,z1,y0,y1,material, *, visual=False,contact_faces=None):
        part=town["block"](name,x0,x1,z0,z1,floor+y0,floor+y1,material)
        if contact_faces is None:
            (decor if visual else solid).append(part)
            return
        # Keep the exposed masonry faces in the capsule BVH. The GLB still
        # renders both sets. Buried undersides and seams between wall blocks
        # need no collision and the physical window openings retain their reveals.
        pts=[(v.co.x,v.co.z,-v.co.y) for v in part.data.vertices]
        active,covered=[],[]
        for polygon in part.data.polygons:
            nx,ny,nz=polygon.normal
            face=("e" if nx>0 else "w") if abs(nx)>.5 else (
                ("n" if ny>0 else "s") if abs(ny)>.5 else ("t" if nz>0 else "b"))
            (active if face in contact_faces else covered).append(tuple(polygon.vertices))
        if active:solid.append(geom["mesh"](name+" exposed",pts,active,material))
        if covered:decor.append(geom["mesh"](name+" joints",pts,covered,material))
        bpy.data.objects.remove(part,do_unlink=True)
    def shape(name,points,faces,material):
        decor.append(geom["mesh"](name,[(x,floor+y,z) for x,y,z in points],faces,material))
    # The original survey foundation extends into the ravine. Recess its top
    # below the continuous floor and leave the exterior landing in the parent.
    block("Mill foundation",w,e,n,s,mill["foundationBottomY"]-floor,-.09,stone)
    ceiling=mill["wallHeight"]-.02
    block("West wall north",w,w+.29,n,zc-1.08,-.08,ceiling,stone,contact_faces="wesn")
    block("West wall south",w,w+.29,zc+1.08,s,-.08,ceiling,stone,contact_faces="wesn")
    block("West lintel",w,w+.29,zc-1.08,zc+1.08,2.40,ceiling,stone,contact_faces="web")
    block("Mill north wall",w+.29,e-.29,n,n+.27,-.08,ceiling,stone,contact_faces="ns")
    # The miller can see the headrace from one window and the sacks from the
    # other. Real apertures admit daylight into the two work areas.
    def window_wall(name,lo,hi,a,b,large_faces,ends,place):
        for label,span,exposed in (("pier one",(lo,a,-.08,ceiling),ends),("pier two",(b,hi,-.08,ceiling),ends),
                                   ("sill",(a,b,-.08,1.04),"t"),("head",(a,b,3.24,ceiling),"b")):
            place(name+" "+label,*span,stone,contact_faces=large_faces+exposed)
        for at in (a+(b-a)/3,a+2*(b-a)/3):
            place(name+" oak mullion",at-.052,at+.052,1.04,3.24,oak,visual=True)
    window_wall("Race window",n,s,zc-4.4,zc-.65,"ew","ns",
                lambda name,z0,z1,y0,y1,mat,**kw:block(name,e-.29,e,z0,z1,y0,y1,mat,**kw))
    window_wall("Meal room window",w+.29,e-.29,w+5.1,w+9.2,"ns","ew",
                lambda name,x0,x1,y0,y1,mat,**kw:block(name,x0,x1,s-.27,s,y0,y1,mat,**kw))
    # Swing the original strapped door against the inside of its north jamb.
    for original in door:
        points=[]
        for v in original.data.vertices:
            x,y,z=v.co.x,v.co.z,-v.co.y
            points.append((w+(z-(zc-1.08))+.30,y,zc-1.08-(x-w)))
        faces=[tuple(p.vertices) for p in original.data.polygons]
        finish=bpy.data.materials[original.data.materials[0].name.split(".")[0]]
        decor.append(geom["mesh"]("Opened "+original.name,points,faces,finish))
    walk.append(geom["mesh"]("Mill floor",[(w,floor,n+.21),(w,floor,s-.21),
                (e-.25,floor,s-.21),(e-.25,floor,n+.21)],[(0,1,2,3)],stone))
    # The working pair has a visible central eye, furrows on the upper face,
    # and a chute directed into the meal box. A plain plinth owns the collision.
    cx,cz=e-3.7,zc-2.25
    block("Grinding hurst",cx-1.30,cx+1.30,cz-1.30,cz+1.30,0,.75,oak)
    def ring(name,x,z,outer,inner,base,height,mat,count=32):
        pts=[(x+r*math.cos(2*math.pi*i/count),h,z+r*math.sin(2*math.pi*i/count))
             for r,h in ((outer,base),(outer,base+height),(inner,base+height),(inner,base))
             for i in range(count)]
        faces=[(j*count+i,j*count+(i+1)%count,((j+1)%4)*count+(i+1)%count,((j+1)%4)*count+i)
               for j in range(4) for i in range(count)]
        shape(name,pts,[q[::-1] for q in faces],mat)
    ring("Nether stone",cx,cz,1.18,.16,.75,.30,stone)
    ring("Runner stone",cx,cz,1.16,.19,1.075,.32,stone)
    ring("Runner binding hoop",cx,cz,1.175,1.155,1.16,.072,iron)
    for i in range(12):
        a=2*math.pi*i/12
        def edge(r,b):return (cx+r*math.cos(b),1.399,cz+r*math.sin(b))
        shape("Dressed runner furrow",[edge(.27,a),edge(1.10,a+.285),edge(1.10,a+.299),edge(.27,a+.04)],[(3,2,1,0)],iron)
    for dx,dz in ((-1.20,-1.17),(1.20,-1.17),(-1.20,1.17),(1.20,1.17)):
        block("Hopper leg",cx+dx-.085,cx+dx+.085,cz+dz-.085,cz+dz+.085,.75,2.76,oak,visual=True)
    for dz in (-1.17,1.17):
        block("Hopper cross rail",cx-1.29,cx+1.29,cz+dz-.09,cz+dz+.09,2.48,2.67,oak,visual=True)
    lx,lz=cx-1.48,cz+1.17
    block("Lamp bracket",lx-.16,cx-1.11,lz-.13,lz+.13,1.66,1.72,iron,visual=True)
    fittings=store["load_parts"](root/(store["SOURCES"]/"bellwether-house-b-v1/house-b.blend"),
        lambda name:name in ("Oil lamp spill plate","Oil lamp wick holder","Oil lamp wick","Earthenware oil cup"))
    for fitting in fittings:
        pts=[(v.co.x-36.36+lx,v.co.z+5.7176094+floor+1.84,-v.co.y-99.64+lz) for v in fitting.data.vertices]
        mat=bpy.data.materials[fitting.data.materials[0].name.split(".")[0]]
        decor.append(geom["mesh"]("Mill lamp "+fitting.name,pts,[tuple(p.vertices) for p in fitting.data.polygons],mat))
    for dx,dz in ((-.15,-.13),(.15,-.13),(.15,.13),(-.15,.13)):
        block("Lamp guard",lx+dx-.012,lx+dx+.012,lz+dz-.012,lz+dz+.012,1.72,2.13,iron,visual=True)
    block("Lamp hood",lx-.18,lx+.18,lz-.16,lz+.16,2.13,2.17,iron,visual=True)
    corners=((-1,-1),(1,-1),(1,1),(-1,1))
    for k in range(4):
        a,b=corners[k],corners[(k+1)%4]
        for row in range(4):
            lo=.18+row*.212;hi=lo+.208
            def at(c,r):return (cx+c[0]*r,1.72+(r-.18)*1.10,cz+c[1]*r)
            outside=[at(a,lo),at(b,lo),at(b,hi),at(a,hi)]
            inside=[(x+(cx-x)*.035,y+.013,z+(cz-z)*.035) for x,y,z in outside]
            faces=[(0,1,2,3),(7,6,5,4)]+[(i,i+4,(i+1)%4+4,(i+1)%4) for i in range(4)]
            shape("Grain hopper boards",outside+inside,faces,oak)
    # A low open bin with a separate chute keeps the handling side legible.
    bx,bz=cx-2.1,cz
    block("Meal bin plinth",bx-.57,bx+.58,bz-.60,bz+.60,0,.22,oak)
    for x in (bx-.55,bx+.55):
        block("Meal bin side",x-.045,x+.045,bz-.59,bz+.59,.22,.77,oak,visual=True)
    for z in (bz-.56,bz+.56):
        block("Meal bin end",bx-.53,bx+.53,z-.045,z+.045,.22,.77,oak,visual=True)
    spout=[(cx-1.13,1.01,cz-.13),(cx-1.13,1.01,cz+.13),
           (bx+.24,.81,bz+.13),(bx+.24,.81,bz-.13)]
    shape("Meal spout",spout+[(x,y-.05,z) for x,y,z in spout],
          [(0,1,2,3),(7,6,5,4)]+[(i,i+4,(i+1)%4+4,(i+1)%4) for i in range(4)],oak)
    # Flour sacks bulge around the meal and gather tightly at the tied neck.
    sx,sz=w+5.9,s-1.2
    block("Sack pallet",sx-1.65,sx+1.65,sz-.69,sz+.65,0,.15,oak)
    for dx,dz,scale in ((-1.12,-.15,.91),(-.37,.18,1.0),(.38,-.12,.95),(1.12,.15,.78)):
        count=12
        profile=((0,.22),(.09,.36),(.42,.40),(.74,.29),(.83,.09),(.92,.14))
        pts=[(sx+dx+scale*r*math.cos(i*2*math.pi/count),.15+scale*h,
              sz+dz+scale*r*.84*math.sin(i*2*math.pi/count)) for h,r in profile for i in range(count)]
        faces=[(row*count+i,(row+1)*count+i,(row+1)*count+(i+1)%count,row*count+(i+1)%count)
               for row in range(len(profile)-1) for i in range(count)]
        faces.append(tuple(range(len(pts)-1,len(pts)-count-1,-1)))
        shape("Tied grain sack",pts,faces,clay)
        ring("Sack tie",sx+dx,sz+dz,.103*scale,.088*scale,.15+.825*scale,.03*scale,iron,12)
    for x in (w+3.1,w+8.0,w+12.9):
        block("Mill tie beam",x-.11,x+.11,n+.12,s-.12,4.37,4.61,oak,visual=True)
    bpy.data.orphans_purge(do_recursive=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(output/"mill-interior.blend"),compress=True)
    struct,detail,ground=(output/("mill-"+key+".glb") for key in ("structure","fittings","floor"))
    for group,label,file in ((solid,"MillStructure",struct),(decor,"MillFittings",detail),(walk,"MillFloor",ground)):
        rooms["export_layer"](group,label,file)
    paths["write_planar_tangents"](ground)
    with_solid=output/"mill-walls.glb"
    added,_,_=town["join_town"](cleared,struct,with_solid)
    before,_=town["read_glb"](cleared)
    doc,blocks=town["read_glb"](with_solid)
    solid_node=next(node for node in doc["nodes"] if node["name"]=="BellwetherSolid")
    for prim in doc["meshes"][solid_node["mesh"]]["primitives"]:
        key=prim["indices"]
        count=before["accessors"][key]["count"]
        data=town["read_accessor"](doc,blocks,key)
        if len(data)>count:
            town["write_accessor"](doc,blocks,key,np.concatenate((data[count:],data[:count])))
    town["save_glb"](with_solid,doc,blocks)
    with_detail=output/"mill-with-fittings.glb"
    visual,_,_=town["join_town"](with_solid,detail,with_detail)
    runtime=output/parent.name
    floor_count,vertices,primitive_count=town["join_town"](with_detail,ground,runtime,node_name="BellwetherWalkable")
    doc,_=town["read_glb"](runtime)
    indices=sum(doc["accessors"][p["indices"]]["count"] for m in doc["meshes"] for p in m["primitives"])
    manifest=json.loads((parent.parent/"asset.manifest.json").read_bytes())
    if primitive_count!=manifest["budgets"]["maxPrimitives"] or len(doc["materials"])!=manifest["budgets"]["maxMaterials"] or floor_count!=2:
        raise ValueError("Mill layer changed the primitive, material or ground contract")
    manifest["budgets"].update(maxVertices=vertices,maxIndices=indices)
    manifest["lods"][0]["maxTriangles"]=indices//3
    town["save_json"](output/"asset.manifest.json",manifest)
    detail_doc,_=town["read_glb"](detail)
    by_material={detail_doc["materials"][p["material"]]["name"]:detail_doc["accessors"][p["indices"]]["count"]//3
                 for m in detail_doc["meshes"] for p in m["primitives"]}
    receipt=dict(sourceHashes={p.as_posix():town["sha"](root/p) for p in (SHELL,TAVERN)},
        parentTownSha256=town["sha"](parent),runtimeTownSha256=town["sha"](runtime),
        recipeSha256=town["sha"](HERE),removed=removed,addedSolidTriangles=added,
        removedSolidTriangles=sum(removed.values()),renderOnlyTriangles=visual,renderOnlyByMaterial=by_material,
        addedWalkableTriangles=floor_count,westEntry=[w,floor,zc],walkXZ=[[w-1.45,zc],[w+.55,zc],[w+4.1,zc],[cx-3.8,cz]],
        wheelAxleUnchanged=[137.2,-21.10,109.35],interiorFlame=[lx,floor+1.84,lz],
        interiorLight=[lx-.04,floor+1.92,lz],blender=bpy.app.version_string)
    town["save_json"](output/"authoring-receipt.json",receipt)
    print("Mill admission:",added,"structural,",visual,"decorative,",floor_count,"walkable; removed",receipt["removedSolidTriangles"])


if __name__=="__main__":
    author(*(Path(arg).resolve() for arg in sys.argv[sys.argv.index("--")+1:]))

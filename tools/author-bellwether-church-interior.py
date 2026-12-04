"""Open and furnish B02 at its connected-map south entrance.

Blender 5.2:
  --background --factory-startup --python-exit-code 1
  --python tools/author-bellwether-church-interior.py -- ROOT PARENT_TOWN NEW_OUTPUT

The exact parent is the final Garden House apron town. The recipe
keeps the earlier ground roster and decorative suffix, moves B02's original
stone door surround to the mapped south entrance, and adds a humble nave.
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
mesh_tools = runpy.run_path(str(RECIPE.with_name("author-bellwether-mill-crossing.py")))
paths = runpy.run_path(str(RECIPE.with_name("author-bellwether-paths.py")))
shared = runpy.run_path(str(RECIPE.with_name("author-bellwether-garden-interior.py")))
SOURCES = Path("assets/models/world/source")
MASTER = SOURCES / "bellwether-shell-v4/bellwether-shell-v4.blend"
MAP = Path("docs/references/horde-1.7/d37f1638/docs/design/world/connected/shared-coordinate-layout.json")
PARENT_SHA256 = "d88c973e8f337ad6001bed95e3680b6150094f63a5b562156a7dca97fd6edead"
PARENT_MANIFEST_SHA256 = "e8ef80243944b7f00920c6a036c7cf0165a723fd2223f6263c10e3a225330297"
INPUT_PINS = {
    MASTER: "a93583bbdcf4e84f90a58dd347ac025a3331b37671cefe47a89db59181802581",
    MASTER.with_name("authoring-receipt.json"): "a93c72970511f41a783c12fcce986b78d9ddf4fc8f38d1a036edf767cad07b85",
    MAP: "0a4da29bf8d988145c0f7b3f1c7afaf415a5da9b14c34bbd53bd1e00e3a86e59",
}
MATERIALS = {
    "HordeTownStone": (.35, .30, .22),
    "HordeTavernTimber": (.29, .18, .094),
    "HordeTownRoofClay": (.24, .125, .072),
    "HordeHearthChar": (.06, .05, .04),
}
FRAME_PARTS = ("B02_door_post_-1", "B02_door_post_1", "B02_door_lintel")
REMOVED_PARTS = ("B02_closed_walls", *FRAME_PARTS, "B02_front_step")


def load_named(path, names):
    with bpy.data.libraries.load(str(path.resolve()), link=False) as (src, dst):
        missing = set(names) - set(src.objects)
        if missing:
            raise ValueError(f"Missing source objects in {path.name}: {sorted(missing)}")
        dst.objects = list(names)
    return [obj for obj in dst.objects if obj is not None]


def retain_five_wall_faces(source, stone):
    """Keep the exact five closed-wall faces other than the mapped south wall."""
    engine = [(v.co.x, v.co.z, -v.co.y) for v in source.data.vertices]
    south = 73.2
    faces = []
    removed = 0
    for poly in source.data.polygons:
        row = tuple(poly.vertices)
        if all(abs(engine[i][2]-south) < .001 for i in row):
            removed += len(row)-2
        else:
            faces.append(row)
    if removed != 2 or len(faces) != 5:
        raise ValueError(f"Expected one two-triangle south wall face, removed={removed}, kept={len(faces)}")
    return mesh_tools["mesh"]("B02 five retained original wall faces",
                              engine, faces, stone)


def cut_south_door(site, stone):
    floor = site["actualFloorY"]
    south = site["engineZ"]+site["depth"]/2
    top = floor+site["wallHeight"]
    x0 = site["engineX"]-site["width"]/2
    x1 = site["engineX"]+site["width"]/2
    door_left,door_right = site["engineX"]-1.68,site["engineX"]+1.68
    lintel_top = floor+3.46
    vertices=[]; faces=[]
    def sheet(left,right,bottom,upper):
        start=len(vertices)
        vertices.extend(((left,bottom,south),(right,bottom,south),
                         (right,upper,south),(left,upper,south)))
        faces.append((start,start+1,start+2,start+3))
    sheet(x0,door_left,floor,top)
    sheet(door_right,x1,floor,top)
    sheet(door_left,door_right,lintel_top,top)
    wall=mesh_tools["mesh"]("B02 south stone wall around mapped doorway",vertices,faces,stone)
    normals=[(p.normal.x,p.normal.z,-p.normal.y) for p in wall.data.polygons]
    if len(normals)!=3 or any(n[2] < .999 for n in normals):
        raise ValueError(f"Church south wall lost its outward winding: {normals}")
    return wall,(door_left,door_right,floor,lintel_top,south)


def relocate_surround(objects, site, south):
    """Rebuild exact source posts/lintel at the mapped south wall.

    Reconstructing from transformed vertices, original polygons and existing
    materials lets Blender calculate valid UVs, split normals and tangents.
    Reflected face order is reversed so outward stone normals remain correct.
    """
    north=site["engineZ"]-site["depth"]/2
    clones=[]
    for source in objects:
        if source.name=="B02_front_step":
            continue  # The graded apron replaces the old vertical riser.
        points=[(v.co.x,v.co.z,-v.co.y) for v in source.data.vertices]
        points=[(x,y,north+south-z) for x,y,z in points]
        faces=[tuple(reversed(poly.vertices)) for poly in source.data.polygons]
        material=source.data.materials[0].name.split(".")[0]
        finish=bpy.data.materials.get(material)
        if finish is None:
            raise ValueError(f"Missing original B02 frame material {material}")
        clone=mesh_tools["mesh"]("B02 mapped south "+source.name,points,faces,finish)
        clone.data.calc_loop_triangles()
        source.data.calc_loop_triangles()
        if len(clone.data.loop_triangles)!=len(source.data.loop_triangles):
            raise ValueError(f"Relocated frame changed topology: {source.name}")
        clones.append(clone)
    if len(clones)!=len(objects)-1:
        raise ValueError("Church doorway frame was not fully relocated")
    return clones


def furnishings(site, stone, oak, clay, iron, solid, detail):
    floor=site["actualFloorY"]
    cx=site["engineX"]
    def contact(name,x0,x1,z0,z1,y0,y1,mat=oak):
        solid.append(town["block"](name,x0,x1,z0,z1,y0,y1,mat))
    def visual(name,x0,x1,z0,z1,y0,y1,mat):
        detail.append(town["block"](name,x0,x1,z0,z1,y0,y1,mat))
    def pew_contact(name,x0,x1,z,y0):
        # Four exposed surfaces (seat, aisle-side fascia, back and backrest)
        # make a compact, eight-triangle obstruction footprint. Feet and
        # underside remain visual detail so no buried bottoms consume contacts.
        za,zb=z-.42,z+.42
        points=[(x0,y0+.52,za),(x0,y0+.52,zb),(x1,y0+.52,zb),(x1,y0+.52,za),
                (x0,y0+.43,za),(x0,y0+.52,za),(x1,y0+.52,za),(x1,y0+.43,za),
                (x0,y0+.52,zb-.01),(x1,y0+.52,zb-.01),(x1,y0+1.16,zb-.01),(x0,y0+1.16,zb-.01),
                (x0,y0+.43,za),(x0,y0+.43,zb),(x0,y0+.52,zb),(x0,y0+.52,za)]
        faces=[(0,1,2,3),(4,5,6,7),(8,9,10,11),(12,13,14,15)]
        solid.append(mesh_tools["mesh"](name,points,faces,oak))

    # Six compact pews flank a broad central aisle. Each seat, back and leg
    # has physical contact geometry, leaving all passage routes on the aisle.
    pew_rows=(60.0,65.0,70.0)
    pew_sides=((69.4,74.2),(78.4,83.2))
    for row,z in enumerate(pew_rows):
        for side,(x0,x1) in enumerate(pew_sides):
            label=f"B02 pew {row+1} {side+1}"
            pew_contact(label+" compact seat/back contact",x0,x1,z,floor)
            visual(label+" oak seat",x0,x1,z-.42,z+.42,floor+.43,floor+.52,oak)
            visual(label+" oak backboard",x0,x1,z+.31,z+.41,floor+.52,floor+1.16,oak)
            for x in (x0+.13,x1-.25):
                for zz in (z-.32,z+.24):
                    visual(label+" pegged leg",x,x+.12,zz,zz+.12,floor,floor+.44,oak)
            # Under-seat crossrails and small forged pegs are render-only;
            # the seat/back/legs above own every player-touch surface.
            visual(label+" front rail",x0+.12,x1-.12,z-.28,z-.17,floor+.19,floor+.27,oak)
            for x in (x0+.18,x1-.28):
                visual(label+" back peg",x,x+.12,z+.34,z+.39,floor+.51,floor+.61,iron)
            visual(label+" back cap",x0-.035,x1+.035,z+.30,z+.43,floor+1.13,floor+1.20,oak)

    # The altar terminates the aisle at the north end, with a plain timber cross.
    altar_z=53.2
    contact("B02 altar table contact",cx-1.82,cx+1.82,altar_z-.42,altar_z+.42,floor+.79,floor+.91,stone)
    for x in (cx-1.56,cx+1.43):
        for z in (altar_z-.30,altar_z+.20):
            visual("B02 altar leg",x,x+.13,z,z+.13,floor,floor+.80,oak)
    visual("B02 altar stretcher",cx-1.56,cx+1.56,altar_z-.04,altar_z+.08,floor+.21,floor+.30,oak)
    # A low front hem and red cloth belong to the same existing clay row.
    visual("B02 altar cloth",cx-1.74,cx+1.74,altar_z-.34,altar_z+.34,floor+.91,floor+.96,clay)
    visual("B02 altar cloth front drop",cx-1.74,cx+1.74,altar_z-.43,altar_z-.32,floor+.64,floor+.93,clay)
    # Unlit candlesticks preserve the existing emitter roster and local lamp.
    for x in (cx-.92,cx+.92):
        visual("B02 candlestick foot",x-.12,x+.12,altar_z-.08,altar_z+.08,floor+.96,floor+1.02,iron)
        visual("B02 unlit altar candle",x-.045,x+.045,altar_z-.035,altar_z+.035,floor+1.02,floor+1.25,clay)
    # A central votive is the interior's only new light anchor. Its emitter is
    # supplied later through the existing nearest-room light slot.
    votive_x,votive_z=cx,altar_z+.25
    candle_top=floor+1.22
    visual("B02 lit altar votive body",votive_x-.055,votive_x+.055,votive_z-.055,votive_z+.055,
           floor+.96,candle_top,clay)
    visual("B02 altar votive iron saucer",votive_x-.12,votive_x+.12,votive_z-.12,votive_z+.12,
           floor+.95,floor+.985,iron)
    visual("B02 altar votive wick",votive_x-.012,votive_x+.012,votive_z-.012,votive_z+.012,
           candle_top,candle_top+.055,iron)
    # Faceted teardrop flame, built on an existing clay material row.
    flame_rows=((candle_top+.035,.020), (candle_top+.095,.055),
                (candle_top+.180,.042), (candle_top+.270,.019))
    sides=8;flame_points=[];flame_faces=[]
    for y,radius in flame_rows:
        for i in range(sides):
            angle=2*3.141592653589793*i/sides
            flame_points.append((votive_x+radius*math.cos(angle),y,
                                 votive_z+radius*.58*math.sin(angle)))
    for row in range(len(flame_rows)-1):
        for i in range(sides):
            a=row*sides+i;b=row*sides+(i+1)%sides
            flame_faces.append((a,a+sides,b+sides,b))
    flame_faces.extend((tuple(reversed(range(sides))),
                        tuple(range((len(flame_rows)-1)*sides,len(flame_rows)*sides)))
                       )
    detail.append(mesh_tools["mesh"]("B02 altar votive visible flame",flame_points,flame_faces,clay))
    interior_flame=(votive_x,candle_top+.20,votive_z)
    interior_light=(votive_x+.04,candle_top+.30,votive_z+.03)
    # Cross sits on the north side of the altar, distinct from the extant bell tower.
    cross_z=51.65
    visual("B02 altar cross upright",cx-.075,cx+.075,cross_z-.055,cross_z+.055,floor+1.05,floor+2.70,oak)
    visual("B02 altar crossbar",cx-.48,cx+.48,cross_z-.075,cross_z+.075,floor+2.20,floor+2.38,oak)
    visual("B02 altar cross iron boss",cx-.09,cx+.09,cross_z-.09,cross_z+.09,floor+2.22,floor+2.40,iron)

    return dict(altar=[cx,floor+.91,altar_z],aisleX=[cx-1.0,cx+1.0],pewRows=pew_rows,
                pewSides=pew_sides,cross=[cx,floor+2.7,cross_z],
                interiorFlame=interior_flame,interiorLight=interior_light)


def export(parts, layer, destination):
    mesh_tools["join_parts"](parts,layer)
    bpy.ops.export_scene.gltf(filepath=str(destination),export_format="GLB",use_selection=True,
        export_apply=True,export_normals=True,export_tangents=True,export_animations=False)


def parent_walkable_sampler(parent,ground):
    """Sample the exact admitted town walk surface for ramp toe heights."""
    doc,blocks=town["read_glb"](parent)
    node=next(n for n in doc["nodes"] if n["name"]=="BellwetherWalkable")
    triangles=[]
    for primitive in doc["meshes"][node["mesh"]]["primitives"]:
        if doc["materials"][primitive["material"]]["name"]!="HordeTownStone":
            continue
        vertices=town["read_accessor"](doc,blocks,primitive["attributes"]["POSITION"])
        indices=town["read_accessor"](doc,blocks,primitive["indices"]).reshape(-1,3)
        triangles.append(vertices[indices].astype(np.float64))
    if not triangles:
        raise ValueError("The Garden apron parent has no stone walkable surfaces")
    faces=np.concatenate(triangles,axis=0)
    def sample(x,z):
        a,b,c=faces[:,0,:],faces[:,1,:],faces[:,2,:]
        denominator=(b[:,2]-c[:,2])*(a[:,0]-c[:,0])+(c[:,0]-b[:,0])*(a[:,2]-c[:,2])
        valid=np.abs(denominator)>1e-9
        u=np.zeros(len(faces));v=np.zeros(len(faces))
        u[valid]=((b[valid,2]-c[valid,2])*(x-c[valid,0])+
                  (c[valid,0]-b[valid,0])*(z-c[valid,2]))/denominator[valid]
        v[valid]=((c[valid,2]-a[valid,2])*(x-c[valid,0])+
                  (a[valid,0]-c[valid,0])*(z-c[valid,2]))/denominator[valid]
        w=1.-u-v
        inside=valid&(u>=-1e-5)&(v>=-1e-5)&(w>=-1e-5)
        if inside.any():
            heights=u[inside]*a[inside,1]+v[inside]*b[inside,1]+w[inside]*c[inside,1]
            return float(np.max(heights)),"parent-BellwetherWalkable"
        return float(ground(x,z)+paths["SURFACE_LIFT"]),"terrain+surface-lift"
    return sample


def main(root,parent,output):
    if output.exists() or town["sha"](parent)!=PARENT_SHA256:
        raise ValueError("Use the exact Garden V2 parent and a fresh output directory")
    if town["sha"](parent.with_name("asset.manifest.json"))!=PARENT_MANIFEST_SHA256:
        raise ValueError("Parent manifest differs from the Garden V2 checkpoint")
    for path,expected in INPUT_PINS.items():
        if town["sha"](root/path)!=expected:
            raise ValueError(f"Church authoring source changed from its pin: {path}")
    layout=json.loads((root/MAP).read_bytes())
    mapped=next(b for b in layout["buildings"] if b["id"]=="B02")
    survey=json.loads((root/(MASTER.with_name("authoring-receipt.json"))).read_bytes())
    site=next(b for b in survey["buildings"] if b["id"]=="B02")
    door_x=site["engineX"]+mapped["door_x"]-mapped["x"]
    door_z=site["engineZ"]-mapped["door_y"]+mapped["y"]
    if abs(door_x-76.3)>.001 or abs(door_z-73.2)>.001:
        raise ValueError(f"Mapped B02 entrance changed: {(door_x,door_z)}")
    ground=town["terrain_probe"](root/town["TERRAIN"])
    output.mkdir(parents=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    source=load_named(root/MASTER,list(REMOVED_PARTS))
    by_name={obj.name:obj for obj in source}
    cleared=output/"church-openings.glb"
    removed=shared["strip_sources"](parent,cleared,source)
    materials={name:(bpy.data.materials.get(name) or town["material"](name,color,.88))
               for name,color in MATERIALS.items()}
    solid=[];detail=[];walk=[]
    wall=by_name["B02_closed_walls"]
    solid.append(retain_five_wall_faces(wall,materials["HordeTownStone"]))
    door_wall,door= cut_south_door(site,materials["HordeTownStone"])
    solid.append(door_wall)
    north=site["engineZ"]-site["depth"]/2
    south=site["engineZ"]+site["depth"]/2
    relocated=relocate_surround([by_name[n] for n in (*FRAME_PARTS,"B02_front_step")],site,south)
    # The old stair block is intentionally not re-added: the continuous ramp
    # replaces its vertical riser. The exact posts and lintel are retained.
    solid.extend(relocated[:3])
    furniture=furnishings(site,materials["HordeTownStone"],materials["HordeTavernTimber"],
                          materials["HordeTownRoofClay"],materials["HordeHearthChar"],solid,detail)
    floor=site["actualFloorY"]
    x0=site["engineX"]-site["width"]/2+.30
    x1=site["engineX"]+site["width"]/2-.30
    z0=north+.30;z1=south
    room_floor=mesh_tools["mesh"]("B02 interior stone floor",[(x0,floor,z0),(x0,floor,z1),
        (x1,floor,z1),(x1,floor,z0)],[(0,1,2,3)],materials["HordeTownStone"])
    walk.append(room_floor)
    toe_z=75.0
    landing_z=73.5
    ramp_xs=(74.9,75.1,75.65,76.3,76.95,77.7)
    parent_support=parent_walkable_sampler(parent,ground)
    toe_samples=[(x,*parent_support(x,toe_z)) for x in ramp_xs]
    for index,((xa,ya,_),(xb,yb,_)) in enumerate(zip(toe_samples,toe_samples[1:])):
        ramp=mesh_tools["mesh"](f"B02 tapered south ramp shoulder {index+1}",[
            (xa,ya,toe_z),(xb,yb,toe_z),
            (xb,floor+.019,landing_z),(xa,floor+.019,landing_z)],[(0,1,2,3)],materials["HordeTownStone"])
        walk.append(ramp)
    landing=mesh_tools["mesh"]("B02 level exterior doorway landing",[
        (ramp_xs[0],floor+.019,door_z),(ramp_xs[0],floor+.019,landing_z),
        (ramp_xs[-1],floor+.019,landing_z),(ramp_xs[-1],floor+.019,door_z)],[(0,1,2,3)],materials["HordeTownStone"])
    walk.append(landing)

    bpy.data.orphans_purge(do_recursive=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(output/"church-interior.blend"),compress=True)
    structure=output/"church-structure.glb";stock=output/"church-detail.glb";ground_layer=output/"church-ground.glb"
    export(solid,"B02ChurchStructure",structure)
    export(detail,"B02ChurchDetail",stock)
    export(walk,"B02ChurchWalkable",ground_layer)
    paths["write_planar_tangents"](ground_layer)

    opened=output/"opened-town.glb"
    added_solid,vertices,_=town["join_town"](cleared,structure,opened)
    # Place new physical wall/furniture triangles ahead of the existing
    # visual-only suffix. The detail join below appends after all earlier
    # decorative rows so the church per-material tail can be excluded exactly.
    before,_=town["read_glb"](cleared)
    doc,blocks=town["read_glb"](opened)
    node=next(n for n in doc["nodes"] if n["name"]=="BellwetherSolid")
    for primitive in doc["meshes"][node["mesh"]]["primitives"]:
        key=primitive["indices"]
        if key>=len(before["accessors"]):
            raise ValueError("Church structure introduced an unbudgeted material")
        old_count=before["accessors"][key]["count"]
        stream=town["read_accessor"](doc,blocks,key)
        if len(stream)>old_count:
            town["write_accessor"](doc,blocks,key,np.concatenate((stream[old_count:],stream[:old_count])))
    town["save_glb"](opened,doc,blocks)
    furnished=output/"furnished-town.glb"
    render_only,_,_=town["join_town"](opened,stock,furnished)
    runtime=output/parent.name
    added_walk,vertices,primitives=town["join_town"](furnished,ground_layer,runtime,node_name="BellwetherWalkable")
    if added_walk!=14 or primitives>10:
        raise ValueError(f"Unexpected church ground layer: {added_walk} triangles, {primitives} primitives")
    doc,_=town["read_glb"](runtime)
    indices=sum(doc["accessors"][p["indices"]]["count"] for mesh in doc["meshes"] for p in mesh["primitives"])
    detail_doc,_=town["read_glb"](stock)
    detail_by_material={detail_doc["materials"][p["material"]]["name"]:
                        detail_doc["accessors"][p["indices"]]["count"]//3
                        for mesh in detail_doc["meshes"] for p in mesh["primitives"]}
    manifest=json.loads((parent.parent/"asset.manifest.json").read_bytes())
    manifest["budgets"].update(maxVertices=vertices,maxIndices=indices)
    manifest["lods"][0]["maxTriangles"]=indices//3
    town["save_json"](output/"asset.manifest.json",manifest)
    removed_solid=sum(removed.values())
    ramp_center_y=next(y for x,y,_ in toe_samples if abs(x-door_x)<1e-5)
    rows=",".join(f'{{"{name}",{count}u}}' for name,count in sorted(detail_by_material.items()))
    header=output/"geometry.generated.h"
    header.write_text("#pragma once\n#include <array>\n#include <cstddef>\n#include <string_view>\n#include <utility>\n"
        "namespace horde::gameplay::bellwether {\n"
        f"inline constexpr std::size_t kChurchInteriorRemovedSolidTriangles={removed_solid}, "
        f"kChurchInteriorAddedSolidTriangles={added_solid}, kChurchInteriorRenderOnlyTriangles={render_only}, "
        f"kChurchInteriorAddedWalkableTriangles={added_walk};\n"
        f"inline constexpr std::array<std::pair<std::string_view,std::size_t>,{len(detail_by_material)}> "
        "kChurchInteriorRenderOnlyByMaterial{{"+rows+"}};\n"
        f"inline constexpr std::array<float,3> kChurchInteriorDoorThreshold{{{{76.3f,{floor+.019:.7f}f,73.2f}}}};\n"
        f"inline constexpr std::array<float,3> kChurchInteriorDoorApronToe{{{{76.3f,{ramp_center_y:.7f}f,75.0f}}}};\n"
        f"inline constexpr std::array<float,3> kChurchInteriorVotiveFlame{{{{{furniture['interiorFlame'][0]:.7f}f,{furniture['interiorFlame'][1]:.7f}f,{furniture['interiorFlame'][2]:.7f}f}}}};\n"
        f"inline constexpr std::array<float,3> kChurchInteriorVotiveLight{{{{{furniture['interiorLight'][0]:.7f}f,{furniture['interiorLight'][1]:.7f}f,{furniture['interiorLight'][2]:.7f}f}}}};\n"
        "inline constexpr std::array<float,3> kChurchInteriorExistingKeeperFlame{{70.61f,-0.9227866f,74.11f}};\n"
        "inline constexpr std::array<float,3> kChurchInteriorExistingKeeperLight{{70.648f,-0.8427866f,74.18f}};\n"
        "}\n",encoding="utf-8",newline="\n")
    receipt=dict(parentTownSha256=town["sha"](parent),runtimeTownSha256=town["sha"](runtime),
        parentManifestSha256=town["sha"](parent.parent/"asset.manifest.json"),
        manifestSha256=town["sha"](output/"asset.manifest.json"),recipeSha256=town["sha"](RECIPE),
        sources={str(p):town["sha"](root/p) for p in INPUT_PINS},removed=removed,
        removedSolidTriangles=removed_solid,addedSolidTriangles=added_solid,
        netSolidTriangles=added_solid-removed_solid,renderOnlyTriangles=render_only,
        renderOnlyByMaterial=detail_by_material,addedWalkableTriangles=added_walk,
        groundMaterials=["HordeTownStone"],materials=sorted(MATERIALS),materialsCount=manifest["budgets"]["maxMaterials"],
        dimensionsEngine=[site["width"],site["depth"]],floorY=floor,churchDoorXZ=[door_x,door_z],
        doorOpening=door,rampXZ=[ramp_xs[0],ramp_xs[-1],landing_z,toe_z],
        rampToeSamples=[[x,y,source] for x,y,source in toe_samples],
        rampTriangles=2*(len(ramp_xs)-1),landingTriangles=2,interiorFloorTriangles=2,
        landingZ=landing_z,thresholdY=floor+.019,
        existingKeeperFlame=[70.61,-.92278656,74.11],existingKeeperLight=[70.648,-.84278656,74.18],
        exteriorApproach=[[71.3,75.2],[73.65,75.35],[75.175,75.2],[76.3,75.0]],
        forwardWalkWitnesses=[[75.175,75.2],[75.65,75.0],[76.3,74.5],[76.3,73.5],[76.3,73.44],[76.3,73.2],[76.3,69.7],[76.3,64.5],[76.3,58.5]],
        backwardWalkWitnesses=[[76.3,58.5],[76.3,64.5],[76.3,69.7],[76.3,73.2],[76.3,73.44],[76.3,73.5],[76.3,74.5],[76.3,75.0],[75.175,75.2]],
        furniture=furniture,interiorFlame=furniture["interiorFlame"],interiorLight=furniture["interiorLight"],
        vertices=vertices,indices=indices,primitives=primitives,
        blender=bpy.app.version_string)
    town["save_json"](output/"authoring-receipt.json",receipt)
    print(f"B02 church: removed {removed_solid}, added solid {added_solid}, net {added_solid-removed_solid}; "
          f"render-only {render_only}, walkable +{added_walk}, total {indices//3} triangles")


if __name__=="__main__":
    args=sys.argv[sys.argv.index("--")+1:]
    if len(args)!=3:
        raise ValueError("Expected ROOT PARENT_TOWN_GLB NEW_OUTPUT")
    main(*(Path(s).resolve() for s in args))

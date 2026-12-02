"""Make Bellwether's household frontages, planted yards and market delivery work.

Blender 5.2: author-bellwether-village-life.py -- ROOT ORIGINAL_TOWN_DIR GRADED_TOWN_DIR OUTPUT
The ground recipe owns the path surfaces. This pass adds street work and soft
plants to the existing town and garden owners without adding an emitter.
"""
import json
import math
from pathlib import Path
import random
import runpy
import sys

import bpy
import bmesh
import numpy as np
from mathutils import Vector

HERE = Path(__file__).resolve().parent
town = runpy.run_path(str(HERE / "author-bellwether-mill-works.py"))
crossing = runpy.run_path(str(HERE / "author-bellwether-mill-crossing.py"))
mesh = crossing["mesh"]
export = runpy.run_path(str(HERE / "author-bellwether-working-square.py"))["export"]
SOURCE = Path("assets/models/world/source/bellwether-village-life-v1")
SQUARE_LAYOUT = Path("assets/models/world/source/bellwether-square-waymarker-v1/layout.json")
FORK_SOURCE = Path("assets/models/world/source/bellwether-church-waymarker-v1")
GARDEN_HASH = "f55c859abd1d8a7c86028ae98f8534873d371ebc011a679bae963b8244beeae3"


def finish(name, rgb):
    return bpy.data.materials.get(name) or town["material"](name, rgb, .91)


def beam(name, a, b, radius, tip, mat, sides=4):
    a, b = Vector(a), Vector(b)
    axis = (b-a).normalized()
    across = axis.cross(Vector((0, 1, 0)))
    if across.length < .01:
        across = axis.cross(Vector((0, 0, 1)))
    across.normalize()
    up = axis.cross(across)
    verts = [tuple(p + r*(across*math.cos(i*math.tau/sides) + up*math.sin(i*math.tau/sides)))
             for p, r in ((a,radius),(b,tip)) for i in range(sides)]
    faces = [tuple(reversed(range(sides))),tuple(range(sides,2*sides))]
    faces.extend((i,(i+1)%sides,(i+1)%sides+sides,i+sides) for i in range(sides))
    return mesh(name, verts, faces, mat)


def drape(name, upper, lower, mat):
    # Narrow closed pleats have real front/back surfaces for the RT moon and lantern.
    length = len(upper)
    front = upper + lower
    back = [(x,y,z+.013) for x,y,z in front]
    n = len(front)
    faces = []
    for i in range(length-1):
        a,b,c,d = i,i+1,i+1+length,i+length
        faces.extend([(a,b,c,d),(n+d,n+c,n+b,n+a),(b,a,n+a,n+b),(d,c,n+c,n+d)])
    for i in (0,length-1):
        faces.append((i,i+length,n+i+length,n+i))
    return mesh(name, front+back, faces, mat)


def household(layout, ground, floor):
    wood=finish("HordeTavernTimber",(.27,.16,.085))
    linen=finish("HordePrivyLinen",(.70,.64,.47))
    parts=[]
    x,z=layout["shopCounter"]
    counter=ground(x,z-1)+1.0
    parts.append(town["block"]("B04 sorting board",x-1.29,x+1.31,z-1.0,z-.09,counter-.085,counter,wood))
    for side in (-1,1):
        px=x+side*1.11
        parts.append(beam("B04 counter trestle",(px,ground(px,z-.87)-.07,z-.87),
                          (px,counter-.05,z-.87),.085,.075,wood))
        parts.append(beam("B04 awning bracket",(px,floor+1.97,z+.02),
                          (px,floor+2.58,z-1.41),.066,.05,wood))
    top=[(x-1.58+i*.79,floor+2.94,z+.025) for i in range(5)]
    end=[(px,floor+2.54-(i%2)*.095,z-1.50-(i%2)*.045) for i,(px,_,_) in enumerate(top)]
    parts.append(drape("B04 flax pentice over the sorting board",top,end,linen))

    # Split fuel stored against the northern wall, with the sawn ends to the road.
    for row,count in enumerate((3,2)):
        for i in range(count):
            px=x-5.45+i*.38+row*.19
            py=ground(px,z-.89)+.17+row*.27
            parts.append(beam("B04 stacked billet",(px,py,z-1.03-(i%2)*.1),
                              (px+.025,py+.025,z-.10),.23,.21,wood,4))

    a,b=layout["washLine"]
    ends=[(px,ground(px,pz)+2.16,pz) for px,pz in (a,b)]
    for px,py,pz in ends:
        parts.append(beam("B03 wash-green fork",(px,ground(px,pz)-.09,pz),(px,py+.12,pz),.095,.057,wood,4))
    def line(t):
        (x0,y0,z0),(x1,y1,z1)=ends
        return x0+(x1-x0)*t, y0+(y1-y0)*t-.22*math.sin(math.pi*t), z0+(z1-z0)*t
    for t in (0,.5):
        parts.append(beam("B03 sagging wash line",line(t),line(t+.5),.021,.021,wood,3))
    for n,(start,width,hang) in enumerate(((.09,.25,.98),(.44,.14,.66),(.69,.20,.84))):
        upper=[line(start+width*i/3) for i in range(4)]
        lower=[(px+.045*math.sin(i+n),py-hang+(i%2)*.075,pz+.08+(i%2)*.12)
               for i,(px,py,pz) in enumerate(upper)]
        parts.append(drape(("B03 drying sheet","B03 hand cloth","B03 linen apron")[n],upper,lower,linen))
    # A rear sail hangs from the travelling pitch, leaving its aisle and front open.
    # Roll back one end so the shelving and lantern can be seen through the stall.
    x,z=76.15,136.95
    y=ground(x,z)
    top=[(x-1.00+i*.48,y+2.05-.07*math.sin(i*math.pi/3),z+.52) for i in range(4)]
    bottom=[(px+.025*i,py-(1.22-.46*(i==3)),pz+.07+.055*(i%2)) for i,(px,py,pz) in enumerate(top)]
    parts.append(drape("Supply stall flax windbreak",top,bottom,linen))
    return parts


def church_road_signs(root, ground):
    square = runpy.run_path(str(HERE/"author-bellwether-square-waymarker.py"))
    x, z = json.loads((root/SQUARE_LAYOUT).read_bytes())["postXZ"]
    fork = json.loads((root/FORK_SOURCE/"authoring-receipt.json").read_bytes())
    fx, fz = fork["pivotXZ"]
    oak = finish("HordeTavernTimber", (.27, .16, .085))
    pale = finish("HordePrivyLinen", (.70, .64, .47))
    iron = finish("HordeHearthChar", (.068, .054, .043))
    parts = []

    def bell(parts, centre, along, side, paint):
        for label, outline in (("bell", [(-.19,-.085),(.19,-.085),(.13,-.025),(.10,.095),
                                         (.05,.14),(-.05,.14),(-.10,.095),(-.13,-.025)]),
                               ("clapper", [(-.038,-.077),(.038,-.077),(.026,-.13),(0,-.15),(-.026,-.13)])):
            points = [tuple(centre + u*along + Vector((0,v,0))) for u,v in outline]
            square["prism"](parts, "Square church "+label, points, .038, paint)

    square["arrow_board"](parts, "Square church road fingerboard", (x,ground(x,z),z),
                          (fx-x,fz-z), 1.48, 1.34, oak, pale, bell, iron)

    # Copy the actual rotated arrow and its hand-cut type. Extend the timber
    # to cover the back of the post. Turning the type 180 degrees about its
    # centre preserves the word's handedness for the reverse approach.
    master = root/FORK_SOURCE/"church-waymarker.blend"
    if town["sha"](master) != fork["editableSha256"]:
        raise ValueError("Church fork sign master differs from its authoring receipt")
    with bpy.data.libraries.load(str(master), link=False) as (_, target):
        target.objects = ["B02_church_arrow_board", "B02_church_arrow_letters", "B02_waymarker_post"]
    board, letters, post = target.objects
    yaw = math.radians(fork["yawDegrees"])
    outward = Vector((math.cos(yaw),0,-math.sin(yaw)))
    along = Vector((math.sin(yaw),0,math.cos(yaw)))
    origin = Vector((fx,0,fz))

    def coordinates(obj):
        result = []
        for vertex in obj.data.vertices:
            bx, by, height = obj.matrix_world @ vertex.co
            offset = Vector((bx,height,-by)) - origin
            result.append((offset.dot(along),height,offset.dot(outward)))
        return result

    panel, glyphs = coordinates(board), coordinates(letters)
    front = min(n for _,_,n in panel)
    rear = max(n for _,_,n in panel)
    outer = max(n for _,_,n in coordinates(post)) + .035
    text_edges = min(u for u,_,_ in glyphs) + max(u for u,_,_ in glyphs)
    def add_face(label, obj, coords, material):
        verts = [tuple(origin + along*u + Vector((0,h,0)) + outward*n) for u,h,n in coords]
        parts.append(mesh(label, verts, [tuple(p.vertices) for p in obj.data.polygons], material))
    add_face("Church fork square-facing board", board,
             [(u,h,rear-.002+(n-front)/(rear-front)*(outer-rear+.002)) for u,h,n in panel], oak)
    add_face("Church fork square-facing CHURCH", letters,
             [(text_edges-u,h,outer+front-n) for u,h,n in glyphs], pale)
    for source in (board,letters,post):
        bpy.data.objects.remove(source, do_unlink=True)
    return parts


def church_apron(parent, cut_parent, stations, ground):
    """Grade the church-side verge into the original deck, keeping its top and outside rail."""
    doc, blocks = town["read_glb"](parent)
    node, = (n for n in doc["nodes"] if n["name"] == "BellwetherSolid")
    stone, = (p for p in doc["meshes"][node["mesh"]]["primitives"]
              if doc["materials"][p["material"]]["name"] == "HordeTownStone")
    points = town["read_accessor"](doc, blocks, stone["attributes"]["POSITION"])
    faces = town["read_accessor"](doc, blocks, stone["indices"]).reshape(-1, 3)
    ends, deck, toe, base = [], [], [], []
    for station in stations:
        # Use the exact shared deck seam from the pinned parent. The layout
        # identifies a cross section to the nearest millimetre.
        match = np.linalg.norm(points[:, (0, 2)] - station["deckXZ"], axis=1) < .001
        column = np.unique(points[match], axis=0)
        if len(column) != 2:
            raise ValueError(f"Cannot isolate the upper and lower edge at {station}")
        low, high = sorted(column.tolist(), key=lambda p: p[1])
        ends.append(match[faces])
        deck.append(high)
        if "vergeXZ" in station:
            x, z = station["vergeXZ"]
            y = ground(x, z) - .035
            toe.append((x, y, z))
            base.append((x, y - .20, z))
        else:
            toe.append(high)
            base.append(low)

    removed = np.zeros(len(faces), dtype=bool)
    for a, b in zip(ends, ends[1:]):
        span = (a | b).all(axis=1) & a.any(axis=1) & b.any(axis=1)
        if span.sum() != 2:
            raise ValueError("Expected the two church retaining triangles between these stations")
        removed |= span
    used, remap = np.unique(faces[~removed], return_inverse=True)
    for semantic in stone["attributes"].values():
        town["write_accessor"](doc, blocks, semantic, town["read_accessor"](doc, blocks, semantic)[used])
    town["write_accessor"](doc, blocks, stone["indices"], remap.astype(faces.dtype).reshape(-1, 1))
    town["save_glb"](cut_parent, doc, blocks)

    stone_mat = finish("HordeTownStone", (.22, .20, .16))
    count = len(stations)
    # The first and last cross sections meet in a single point on the deck.
    apron_points = deck + toe[1:-1]
    outer = [0, *range(count, 2*count-2), count-1]
    top = [tuple(dict.fromkeys((i, i+1, outer[i+1], outer[i]))) for i in range(count-1)]
    upper = mesh("Church flagstone apron", apron_points, top, stone_mat)
    skirt = mesh("Church apron buried edge", toe+base,
                 [(i, i+1, count+i+1, count+i) for i in range(count-1)], stone_mat)
    return upper, skirt, int(removed.sum())


def church_bend(posts, ground):
    """Frame the outside of the return with the river footway's oak rail profile."""
    oak = finish("HordeTavernTimber", (.27, .16, .085))
    stone = finish("HordeTownStone", (.35, .30, .22))
    flax = finish("HordePrivyLinen", (.70, .64, .47))
    iron = finish("HordeHearthChar", (.068, .054, .043))
    edge = [(x, lane_y, z) for x, z, lane_y in posts]
    parts = crossing["rail"]("Church return oak rail", edge, oak,
                             omit_posts={(x, z) for x, _, z in edge})

    marker_post = 3
    for index, (x, y, z) in enumerate(edge):
        name = f"Church return pier {index + 1}"
        sole = ground(x, z) - .18
        stone_top = y + .78 if index in (0, len(edge) - 1) else y - .06
        parts.append(town["block"](name + " limestone base", x-.19, x+.19, z-.18, z+.18,
                                   sole, stone_top, stone, .048))
        if index in (0, len(edge) - 1):
            parts.append(town["block"](name + " dressed cap", x-.218, x+.218, z-.205, z+.205,
                                       stone_top-.025, y+1.06, stone, .059))
        else:
            top = y + (2.35 if index == marker_post else 1.07)
            parts.append(town["block"](name + " oak upright", x-.123, x+.123, z-.12, z+.12,
                                       stone_top-.06, top, oak, .032))

    for start, end in zip(edge, edge[1:]):
        for a, b in ((start, end), (end, start)):
            join = Vector(a).lerp(Vector(b), .067)
            join.y += .85
            offset = Vector((b[2]-a[2], 0, a[0]-b[0])).normalized() * .079
            parts.append(beam("Church return drawbore oak peg", join-offset, join+offset,
                              .032, .029, oak, 6))

    x, lane_y, z = edge[marker_post]
    centre = Vector((x, lane_y + 1.87, z))
    across = Vector((.67, 0, -.74)).normalized()
    normal = Vector((-across.z, 0, across.x))

    def panel(name, outline, near, far, material):
        corners = len(outline)
        vertices = [tuple(centre + u*across + Vector((0, v, 0)) + depth*normal)
                    for depth in (near, far) for u, v in outline]
        faces = [tuple(reversed(range(corners))), tuple(range(corners, 2*corners))]
        faces.extend((i, (i+1)%corners, (i+1)%corners+corners, i+corners)
                     for i in range(corners))
        parts.append(mesh(name, vertices, faces, material))

    panel("Church bell waymarker oak shield", [(-.42,-.35), (.40,-.35), (.44,-.28),
          (.43,.28), (.0,.50), (-.43,.28), (-.44,-.28)], -.15, .15, oak)
    panel("Church bell waymarker weather hood", [(-.49,.26), (0,.53), (.49,.26),
          (.46,.19), (0,.43), (-.46,.19)], -.205, .205, oak)
    for side, face in ((-1, "west approach"), (1, "writing ledge")):
        panel(f"Church bell waymarker {face} flax", [(-.37,-.30), (.35,-.30),
              (.38,-.25), (.37,.23), (.0,.38), (-.37,.23)], side*.146, side*.177, flax)
        panel(f"Church bell waymarker {face} bell", [(-.23,-.15), (.23,-.15), (.16,-.07),
              (.128,.084), (.07,.155), (-.07,.155), (-.128,.084), (-.16,-.07)],
              side*.173, side*.198, iron)
        panel(f"Church bell waymarker {face} clapper", [(-.054,-.115), (.054,-.115),
              (.057,-.203), (0,-.235), (-.057,-.203)], side*.173, side*.198, iron)
    return parts


class Plants:
    """One mesh per bed. Opaque two-sided folded laminae cast their real silhouettes."""
    def __init__(self, name, mat):
        self.name,self.mat=name,mat
        self.verts,self.faces=[],[]

    def leaf(self, x,y,z, angle,reach,height,width,droop):
        dx,dz=math.cos(angle),math.sin(angle)
        cx,cz=x+dx*reach*.54,z+dz*reach*.54
        offset=len(self.verts)
        self.verts.extend([(x,y,z),(cx-dz*width,y+height*.74,cz+dx*width),
                           (x+dx*reach,y+height-droop,z+dz*reach),
                           (cx+dz*width,y+height*.70,cz-dx*width),
                           (cx,y+height*.85,cz)])
        for i in range(4):
            j=(i+1)%4
            self.faces.append((offset+i,offset+j,offset+4))

    def object(self):
        obj=mesh(self.name,self.verts,self.faces,self.mat)
        data=obj.data
        uv=data.uv_layers.active.data
        # A folded leaf has one continuous surface. Give both sides of its
        # midrib consistent texture coordinates and a smooth normal at the rib.
        # This keeps five authored corners per leaf in the batched planting.
        for i in range(0,len(self.verts),5):
            base,left,tip,right,mid=self.verts[i:i+5]
            u,v=base[0]*.5,base[2]*.5
            width=math.dist(left,right)*.25
            length=math.dist(base,tip)*.5
            coords=((u,v),(u-width,v+length*.53),(u,v+length),
                    (u+width,v+length*.53),(u,v+length*.53))
            for f in range(4*(i//5),4*(i//5)+4):
                poly=data.polygons[f]
                poly.use_smooth=True
                for loop in poly.loop_indices:
                    uv[loop].uv=coords[data.loops[loop].vertex_index-i]
        return obj


def beds_and_trees(layout,ground):
    rng=random.Random(184806)
    leaves=finish("HordeGardenLeaf",(.16,.25,.087))
    wood=finish("HordeTavernTimber",(.27,.16,.085))
    solids,planting=[],[]
    for name,kind,path,scale in layout["beds"]:
        bed=Plants(name,leaves)
        for (ax,az),(bx,bz) in zip(path,path[1:]):
            length=math.hypot(bx-ax,bz-az)
            nx,nz=(az-bz)/length,(bx-ax)/length
            count=math.ceil(length/(.78 if kind=="hedge" else .82))
            for n in range(count):
                t=(n+.2+.55*rng.random())/count
                offset=rng.uniform(-.22,.22)
                if kind=="greens":
                    offset=.43 if n%2 else -.43
                x,z=ax+(bx-ax)*t+nx*offset,az+(bz-az)*t+nz*offset
                y=ground(x,z)-.045
                size=scale*rng.uniform(.73,1.15)
                phase=rng.random()*math.tau
                if kind=="hedge":
                    # Three overlapping, ragged sprays run along each laid hedge stool.
                    for i in range(15):
                        angle=phase+i*2.39996
                        tier=i%3
                        bed.leaf(x+math.cos(angle+.6)*size*.21,y+tier*size*.21,z+math.sin(angle+.6)*size*.21,
                                 angle,size*rng.uniform(.40,.86),size*rng.uniform(.52,.86),size*.20,size*.13)
                elif kind=="rush":
                    for i in range(9):
                        bed.leaf(x,y,z,phase+i*2.39996,size*rng.uniform(.17,.57),
                                 size*rng.uniform(.80,1.45),size*rng.uniform(.028,.056),size*.18)
                else:
                    for i in range(7):
                        garden=kind=="greens"
                        bed.leaf(x,y,z,phase+i*2.39996,size*rng.uniform(.26,.61),
                                 size*rng.uniform(.36,.70),size*(.18 if garden else .09),size*.09)
        planting.append(bed.object())
    # Bunches of drying kitchen herbs occupy the eaves above the counter.
    herbs=Plants("Vegetable pitch hanging herb bunches",leaves)
    for i,x in enumerate((69.96,70.26,70.60,71.55,71.87)):
        z=136.14+.05*(i%2)
        h=ground(71,136.55)+2.11
        for j in range(10):
            herbs.leaf(x,h-.06*(j%2),z,j*2.39996+i,.13+.08*rng.random(),
                       -.23-.18*rng.random(),.036,.04)
    planting.append(herbs.object())
    for name,x,z,height,spread in layout["coppice"]:
        y=ground(x,z)
        crown=Plants(name+" foliage",leaves)
        solids.append(beam(name+" bolling",(x,y-.13,z),(x+.12,y+height*.66,z-.08),.22,.14,wood,4))
        for j in range(3):
            angle=.45+j*math.tau/3+rng.uniform(-.23,.23)
            dx,dz=math.cos(angle),math.sin(angle)
            end=(x+dx*spread*.55,y+height*(.77+.07*(j%2)),z+dz*spread*.55)
            root=Vector((x+.12,y+height*.54,z-.08))
            side=Vector((-dz,0,dx))*.095
            limb=[tuple(root+side),tuple(root-side),tuple(root+Vector((0,.16,0))),end]
            solids.append(mesh(name+" tapered pollard arm",limb,[(0,1,2),(0,3,1),(1,3,2),(2,3,0)],wood))
            for k in range(27):
                a=angle+k*2.39996
                radius=spread*.58*math.sqrt((k+.5)/27)
                cx=end[0]+radius*math.cos(a);cz=end[2]+radius*math.sin(a)
                cy=end[1]+(.48-radius/(spread*1.62))*height*.65+rng.uniform(-.15,.18)
                crown.leaf(cx,cy,cz,a,spread*rng.uniform(.27,.52),spread*rng.uniform(.10,.33),
                           spread*.16,spread*rng.uniform(.08,.30))
        planting.append(crown.object())
    return solids,planting


def roadside_grasses(root,ground):
    # The cart can crush the open middle of a lane, whereas the sheltered
    # shoulder grows back in drifts. Keep the stone sill, well apron and ramps clear.
    routes=json.loads((root/"assets/models/world/source/bellwether-route-joins-v1/layout.json").read_bytes())["routes"]
    plants=Plants("Reclaimed road margins and grassy cart crowns",finish("HordeGardenLeaf",(.16,.25,.087)))
    rng=random.Random(180213)
    wanted={"Lower road to the south tavern ramp","Church lane","East lane to the mill landing",
            "West lane to the dealer and gardens","South lane to the smith yard"}
    rounded=runpy.run_path(str(HERE/"author-bellwether-route-joins.py"))["rounded_route"]
    for route in routes:
        if route["name"] not in wanted:continue
        distance=0.
        points=rounded(route)["stations"]
        for (ax,az,aw),(bx,bz,bw) in zip(points,points[1:]):
            length=math.hypot(bx-ax,bz-az)
            nx,nz=(az-bz)/length,(bx-ax)/length
            steps=math.ceil(length/.49)
            for i in range(steps):
                t=(i+rng.uniform(.08,.92))/steps
                station=distance+length*t
                x,z=ax+(bx-ax)*t,az+(bz-az)*t
                if (74<x<85 and 120<z<136) or math.hypot(x-82.3,z-119.2)<6:continue
                width=aw+(bw-aw)*t
                for side in (-1,0,1):
                    # Regrowth is intermittent and denser on one side of a bend.
                    wave=math.sin(station*.72+side*2.3)+.53*math.sin(station*1.89+side)
                    if wave < (.98 if side==0 else .22) or (side==0 and width<1.10):continue
                    shoulder=(1+.09*math.sin(station*.71)+.05*math.cos(station*1.31) if side>0 else
                              1+.10*math.cos(station*.62)+.04*math.sin(station*1.77))
                    offset=side*(width*shoulder+rng.uniform(-.16,.20))+rng.uniform(-.08,.08)
                    sx,sz=x+nx*offset,z+nz*offset
                    sy=ground(sx,sz)+.006
                    size=rng.uniform(.13,.29)*(.43 if side==0 else 1.)
                    phase=rng.random()*math.tau
                    for blade in range(4):
                        angle=phase+blade*2.4
                        plants.leaf(sx,sy,sz,angle,size*rng.uniform(.6,1.25),
                                    size*rng.uniform(.6,1.15),size*.105,size*.12)
            distance+=length
    return plants.object()


def normalise(parts):
    for obj in parts:
        bm=bmesh.new()
        bm.from_mesh(obj.data)
        bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
        if any(not edge.is_manifold for edge in bm.edges):
            raise ValueError("Open dressing component: "+obj.name)
        bm.to_mesh(obj.data)
        bm.free()


def manifest(parent_path,output_path,runtime):
    doc,_=town["read_glb"](runtime)
    primitives=[p for m in doc["meshes"] for p in m["primitives"]]
    def total(accessors):
        return sum(doc["accessors"][i]["count"] for i in accessors)
    indices=total(p["indices"] for p in primitives)
    vertices=total(p["attributes"]["POSITION"] for p in primitives)
    spec=json.loads(parent_path.read_bytes())
    spec["budgets"].update(maxIndices=indices,maxVertices=vertices,maxPrimitives=len(primitives),maxMaterials=len(doc["materials"]))
    spec["lods"][0]["maxTriangles"]=indices//3
    town["save_json"](output_path,spec)
    return dict(vertices=vertices,triangles=indices//3,primitives=len(primitives),materials=len(doc["materials"]))


def main(root,baseline,graded,output):
    if output.exists():raise ValueError("Choose a fresh output directory")
    root=root.resolve()
    terrain=root/town["TERRAIN"]
    road_receipt=json.loads((root/"assets/models/world/source/bellwether-ground-review-v1/authoring-receipt.json").read_bytes())
    if town["sha"](baseline/"bellwether-tavern-v1.glb") != road_receipt["parentTownSha256"]:
        raise ValueError("Use the registered town before the road material pass")
    if town["sha"](graded/"bellwether-tavern-v1.glb") != "07d4054ea222c3f013faba17dcd8f6ef281718f8ade67d9e2bd1596ff02acf00":
        raise ValueError("Use the exact road-material parent of the village dressing")
    if town["sha"](terrain)!=town["TERRAIN_HASH"] or town["sha"](baseline/"garden-crops.glb")!=GARDEN_HASH:
        raise ValueError("Village source terrain or planting parent differs")
    bpy.ops.wm.read_factory_settings(use_empty=True)
    ground=town["terrain_probe"](terrain)
    bpy.data.orphans_purge(do_recursive=True)
    layout=json.loads((root/SOURCE/"layout.json").read_bytes())
    survey=json.loads((root/"assets/models/world/source/bellwether-shell-v4/authoring-receipt.json").read_bytes())
    b04=next(b for b in survey["buildings"] if b["id"]=="B04")
    goods=runpy.run_path(str(HERE/"author-bellwether-market-work.py"))["author"](root,ground)
    house=household(layout,ground,b04["actualFloorY"])
    church=church_bend(layout["churchReturnRail"],ground)
    trees,plants=beds_and_trees(layout,ground)
    plants.append(roadside_grasses(root,ground))
    facades=runpy.run_path(str(HERE/"author-bellwether-house-wall-variation.py"))["author"](root,ground)
    signs=church_road_signs(root,ground)
    solids=goods+house+trees+facades+church+signs
    normalise(solids)
    def faces(parts):
        return sum(sum(len(p.vertices)-2 for p in o.data.polygons) for o in parts)
    groups={n:faces(v) for n,v in (("marketAndDelivery",goods),("houses",house),("wallPanels",facades),
                                  ("treeWood",trees),("churchReturnRail",church),("churchRoadSigns",signs),("softPlanting",plants))}
    output.mkdir(parents=True)
    cut_parent=output/"town-without-church-curb.glb"
    apron,skirt,removed=church_apron(graded/"bellwether-tavern-v1.glb",cut_parent,layout["churchApron"],ground)
    groups["churchApronWalkable"]=faces([apron])
    groups["churchApronRetainingReplaced"]=removed
    if faces([skirt])!=removed: raise ValueError("The new apron skirt must replace the original retaining spans")
    master=output/"village-life.blend"
    bpy.ops.wm.save_as_mainfile(filepath=str(master),compress=True)
    hard,soft=output/"street-work.glb",output/"village-planting.glb"
    export(solids+[skirt],"BellwetherStreetWork",hard)
    export(plants,"BellwetherVillagePlanting",soft)
    geometry=output/"bellwether-tavern-v1.glb"
    added,_,_=town["join_town"](cut_parent,hard,geometry)
    added-=removed
    walkable=output/"church-apron.glb"
    export([apron],"ChurchApron",walkable)
    walked,_,_=town["join_town"](geometry,walkable,geometry,node_name="BellwetherWalkable")
    if walked!=groups["churchApronWalkable"]: raise ValueError("Church apron export lost walkable faces")
    cut_parent.unlink()
    garden=output/"garden-crops.glb"
    foliage,_,_=town["join_town"](baseline/garden.name,soft,garden,node_name="BellwetherGardenCrops")
    if added!=sum(groups[k] for k in ("marketAndDelivery","houses","wallPanels","treeWood","churchReturnRail","churchRoadSigns")) or foliage!=groups["softPlanting"]:
        raise ValueError("Exported face count differs from the editable components")
    solid_spec=manifest(graded/"asset.manifest.json",output/"asset.manifest.json",geometry)
    plant_spec=manifest(baseline/"garden-crops.manifest.json",output/"garden-crops.manifest.json",garden)
    header=output/"geometry.generated.h"
    header.write_text("#pragma once\n#include <cstddef>\n\nnamespace horde::gameplay::bellwether {\n"
                      f"inline constexpr std::size_t kVillageLifeSolidTriangles={added};\n"
                      f"inline constexpr std::size_t kChurchApronGroundTriangles={walked};\n"
                      f"inline constexpr std::size_t kVillageLifePlantTriangles={foliage};\n}}\n",encoding="utf8",newline="\n")
    outputs=[master,header,geometry,garden,output/"asset.manifest.json",output/"garden-crops.manifest.json"]
    dependencies=[Path(__file__),HERE/"author-bellwether-mill-crossing.py",HERE/"author-bellwether-market-work.py",root/SOURCE/"layout.json",
                  root/"assets/models/world/source/bellwether-market-work-v1/layout.json",
                  HERE/"author-bellwether-house-wall-variation.py",
                  root/"assets/models/world/source/bellwether-house-wall-variation-v1/layout.json",
                  root/"assets/models/world/source/bellwether-route-joins-v1/layout.json",
                  HERE/"author-bellwether-square-waymarker.py",root/SQUARE_LAYOUT,
                  root/FORK_SOURCE/"church-waymarker.blend",root/FORK_SOURCE/"authoring-receipt.json"]
    town["save_json"](output/"authoring-receipt.json",dict(blender=bpy.app.version_string,
           terrainSha256=town["sha"](terrain),gradedTownSha256=town["sha"](graded/geometry.name),
           gardenParentSha256=GARDEN_HASH,components=groups,town=solid_spec,garden=plant_spec,
           sources={p.relative_to(root).as_posix():town["sha"](p) for p in dependencies},
           files={p.name:town["sha"](p) for p in outputs}))
    print("VILLAGE_LIFE",groups,solid_spec,plant_spec)


if __name__=="__main__":
    main(*(Path(a).resolve() for a in sys.argv[sys.argv.index("--")+1:]))

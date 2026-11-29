"""Cut physical Bellwether house windows and dress their working frontage.

Blender 5.2 --background --factory-startup --python-exit-code 1
  --python tools/author-bellwether-house-frontages.py -- ROOT PINNED_TOWN NEW_OUTPUT
"""

from dataclasses import dataclass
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
SOURCE = Path("assets/models/world/source")
OUTPUT_SOURCE = SOURCE / "bellwether-house-frontages-v1"
SURVEY = SOURCE / "bellwether-shell-v2/authoring-receipt.json"
STORE_MASTER = SOURCE / "bellwether-house-b-v1/house-b.blend"
PLAN = Path("docs/references/horde-1.7/d37f1638/docs/design/world/connected/02b-bellwether-use-1-8.webp")
INPUT_PINS = {
    SURVEY: "29b28ad491fd198c58aecd562d058ed1e3a5264fcab0ab4c97de732c3ee89ad1",
    STORE_MASTER: "441ccc01e39f21476d6b328086bf05ab7c316f2503bd938c65a5a3ada55cace5",
    PLAN: "d88f4c11b3e224cdb2e641afadb4524ff705eecf9dbaaa067bddb94206d18f49",
}
TOWN = "bellwether-tavern-v1.glb"
MANIFEST = "asset.manifest.json"
TOWN_PINS = {
    TOWN: "a5470625ba8a0e393800e7b039b6fb8cc8105f992259b3a1a84ce91093da25be",
    MANIFEST: "694edb19dd4de2bdd7f11311486287cbf817ba559fed5ab68425c54c66f4089c",
}


@dataclass(frozen=True)
class Facade:
    side: str
    plane: float
    u0: float
    u1: float
    y0: float
    y1: float
    back: float
    enclosed: bool

    def world(self, u, y, outward):
        if self.side == "east":
            return (self.plane + outward, y, u)
        return (u, y, self.plane - outward)

    def block(self, name, u0,u1,y0,y1,d0,d1, finish, bevel=0.):
        a, b = self.world(u0,y0,d0), self.world(u1,y1,d1)
        return town["block"](name, min(a[0],b[0]),max(a[0],b[0]), min(a[2],b[2]),max(a[2],b[2]),
                              y0,y1,finish,bevel)


def isolate_facades(root, original, output, layout, sites):
    doc, blocks = town["read_glb"](original)
    owner, = (node for node in doc["nodes"] if node["name"] == "BellwetherSolid")
    stone, = [p for p in doc["meshes"][owner["mesh"]]["primitives"]
              if doc["materials"][p["material"]]["name"] == "HordeTownStone"]
    read = town["read_accessor"]
    v = read(doc, blocks, stone["attributes"]["POSITION"])
    indices = read(doc, blocks, stone["indices"]).reshape(-1, 3)
    faces = v[indices]
    with bpy.data.libraries.load(str(root / STORE_MASTER), link=False) as (source, selected):
        selected.objects = [entry["sourceObject"] for entry in layout if "sourceObject" in entry]
        if not set(selected.objects).issubset(source.objects):
            raise ValueError("Missing B04 wall masters")
    items = {obj.name: {(p.co.x,p.co.z,-p.co.y) for p in obj.data.vertices} for obj in selected.objects}
    removed = np.zeros(len(faces), dtype=bool)
    facades = []
    for entry in layout:
        site = sites[entry["building"]]
        east = entry["side"] == "east"
        u_axis, d_axis = (2,0) if east else (0,2)
        has_interior = "sourceObject" in entry
        if has_interior:
            points = items[entry["sourceObject"]]
            matches = np.array([tuple(p) in points for p in v])[indices].all(axis=1)
        else:
            x = site["engineX"] + site["width"]/2
            z = site["engineZ"]
            y = site["actualFloorY"]
            depth = site["depth"]
            matches = (np.isclose(faces[:,:,0],x,atol=.001,rtol=0).all(axis=1) &
                       (faces[:,:,2].min(axis=1) >= z-depth/2-.001) &
                       (faces[:,:,2].max(axis=1) <= z+depth/2+.001) &
                       (faces[:,:,1].min(axis=1) >= y-.03) &
                       (faces[:,:,1].max(axis=1) <= y+site["wallHeight"]+.03))
        expected = 12 if has_interior else 2
        if int(matches.sum()) != expected or (removed & matches).any():
            raise ValueError(f"Expected {expected} source triangles for {entry['name']}")
        removed |= matches
        low, high = faces[matches].min(axis=(0,1)), faces[matches].max(axis=(0,1))
        thickness = float(high[d_axis]-low[d_axis]) if has_interior else .53
        facades.append(Facade(entry["side"], float(high[0] if east else low[2]),
                              float(low[u_axis]),float(high[u_axis]),float(low[1]),float(high[1]),
                              -thickness,has_interior))
    town["write_accessor"](doc, blocks, stone["indices"], indices[~removed].reshape(-1, 1))
    town["save_glb"](output, doc, blocks)
    bpy.data.orphans_purge(do_recursive=True)
    return facades, int(removed.sum())


def window_rect(window, floor):
    half = window["width"] / 2
    return window["centre"]-half, window["centre"]+half, floor+window["sill"], floor+window["head"]


def masonry(name, frame, rects, stone):
    """Build the wall faces, window reveals, and any closed domestic recess backs."""
    vertices, faces = [], []

    def quad(local, flip=False):
        start = len(vertices)
        vertices.extend(frame.world(*point) for point in local)
        face = tuple(range(start,start+4))
        faces.append(face[::-1] if flip else face)

    def sheet(u0,u1,y0,y1,d,external):
        quad(((u0,y0,d),(u1,y0,d),(u1,y1,d),(u0,y1,d)), external)

    def ring(u0,u1,y0,y1,inner):
        near = ((u0,y0,0.),(u1,y0,0.),(u1,y1,0.),(u0,y1,0.))
        far = tuple((u,y,frame.back) for u,y,_ in near)
        for i in range(4):
            next_i = (i+1)%4
            quad((near[i],near[next_i],far[next_i],far[i]), inner)

    layers = [(0.,True),(frame.back,False)] if frame.enclosed else [(0.,True)]
    for d, external in layers:
        previous = frame.u0
        for u0,u1,y0,y1 in rects:
            if not previous < u0 < u1 < frame.u1 or not frame.y0 < y0 < y1 < frame.y1:
                raise ValueError(f"Overlapping opening or altered wall bounds in {name}")
            sheet(previous,u0,frame.y0,frame.y1,d,external)
            sheet(u0,u1,frame.y0,y0,d,external)
            sheet(u0,u1,y1,frame.y1,d,external)
            previous = u1
        sheet(previous,frame.u1,frame.y0,frame.y1,d,external)
    for rect in rects:
        ring(*rect, True)
        if not frame.enclosed:
            sheet(*rect,frame.back,True)
    if frame.enclosed:
        ring(frame.u0,frame.u1,frame.y0,frame.y1,False)
    return geometry["mesh"](name, vertices, faces, stone)


def dress_window(window, frame, rect, stone, wood, iron):
    u0,u1,y0,y1 = rect
    name = window["name"]
    pieces = []

    def block(label,u0,u1,y0,y1,d0,d1,material=wood,bevel=0.):
        pieces.append(frame.block(f"{name} {label}",u0,u1,y0,y1,d0,d1,material,bevel))

    sill_bevel = .019 if window["dress"] == "open shutter" else 0.
    block("stone sill",u0-.16,u1+.16,y0-.13,y0-.025,-.13,.26,stone,sill_bevel)
    block("drip lintel",u0-.11,u1+.11,y1+.018,y1+.16,-.025,.19,stone)
    block("left casing",u0,u0+.10,y0,y1,-.16,.034)
    block("right casing",u1-.10,u1,y0,y1,-.16,.034)
    block("head casing",u0+.10,u1-.10,y1-.085,y1,-.16,.025)
    if window["dress"] == "louvres":
        for y in np.linspace(y0+.14,y1-.18,3):
            # Slats decline toward the street to drain rain. Clear gaps let
            # air reach the dry provisions room behind the stone reveal.
            ring = ((y,-.12),(y+.085,-.29),(y+.129,-.29),(y+.045,-.12))
            points = [frame.world(u, h,d) for u in (u0+.097,u1-.097) for h,d in ring]
            pieces.append(geometry["mesh"](f"{name} weather slat",points,
                                           [(0,1,2,3),(7,6,5,4),(4,5,1,0),(5,6,2,1),
                                            (6,7,3,2),(7,4,0,3)],wood))
        return pieces
    if window["dress"] == "closed shutter":
        seams = np.linspace(u0+.09,u1-.09,4)
        for a,b in zip(seams,seams[1:]):
            block("inset shutter board",a+.008,b-.008,y0+.04,y1-.081,-.37,-.29)
        for y in (y0+.25,y1-.29):
            block("shutter cross batten",u0+.14,u1-.14,y,y+.08,-.30,-.24)
        block("latch strap", u1-.37,u1-.12,y0+.48,y0+.52,-.245,-.218,iron)
        return pieces
    # One open leaf parks to the left of the opening, at a slight outward angle.
    width = (u1-u0)*.53
    angle = .43
    hinge_u, hinge_d = u0+.008,.07
    for n in range(3):
        lo,hi = (n*width/3+.006,(n+1)*width/3-.006)
        points = [frame.world(hinge_u-t*math.cos(angle)+depth*math.sin(angle),y,
                              hinge_d+t*math.sin(angle)+depth*math.cos(angle))
                  for y in (y0+.017,y1-.037) for t,depth in ((lo,0),(hi,0),(hi,.075),(lo,.075))]
        leaf = geometry["mesh"](f"{name} open shutter board",points,
                                [(0,1,2,3),(4,7,6,5),(0,4,5,1),(1,5,6,2),(2,6,7,3),(3,7,4,0)],wood)
        pieces.append(leaf)
    for y in (y0+.24,y1-.31):
        block("wrought hinge",u0-.085,u0+.072,y,y+.067,.035,.125,iron)
    return pieces


def kitchen_rack(frame, floor, wood, clay, iron):
    """Rinse vessels and a sheltered oil cup on the east household shelf."""
    y = floor+.89
    parts = [frame.block("Rinse shelf board",120.74,122.58,y-.085,y,.015,.48,wood)]
    for u in (120.96,122.37):
        parts.append(frame.block("Rinse shelf bearer",u-.06,u+.06,y-.31,y-.075,.005,.34,wood))
    for label, u, depth, scale in (("Earthenware rinse jug",121.04,.27,1.),
                                    ("Small house crock",121.53,.30,.74)):
        radius = .14*scale
        rings = ((.75,0.),(1.,.075),(.65,.29),(.48,.29),(.47,.245))
        sides = 8 if scale == 1. else 6
        points = [frame.world(u+radius*r*math.cos(i*math.tau/sides),y+h*scale,
                              depth+radius*r*math.sin(i*math.tau/sides))
                  for r,h in rings for i in range(sides)]
        faces = [(row*sides+i,row*sides+(i+1)%sides,(row+1)*sides+(i+1)%sides,(row+1)*sides+i)
                 for row in range(len(rings)-1) for i in range(sides)]
        faces += [tuple(reversed(range(sides))),tuple(range(len(points)-sides,len(points)))]
        parts.append(geometry["mesh"](label,points,faces,clay))
    u, depth = 122.28,.37
    parts.append(frame.block("Oil cup iron spill plate",u-.135,u+.135,y,y+.022,.24,.48,iron,.012))
    bowl = ((.054,.020),(.104,.049),(.111,.105),(.084,.105),(.069,.067))
    sides = 8
    points = [frame.world(u+r*math.cos(i*math.tau/sides),y+h,depth+r*math.sin(i*math.tau/sides))
              for r,h in bowl for i in range(sides)]
    faces = [(row*sides+i,row*sides+(i+1)%sides,(row+1)*sides+(i+1)%sides,(row+1)*sides+i)
             for row in range(len(bowl)-1) for i in range(sides)]
    faces += [tuple(reversed(range(sides))),tuple(range(len(points)-sides,len(points)))]
    parts.append(geometry["mesh"]("Wash shelf earthenware oil cup",points,faces,clay))
    parts.append(frame.block("Oil cup wick holder",u-.018,u+.018,y+.064,y+.122,depth-.017,depth+.017,iron))
    parts.append(frame.block("Oil cup wick",u-.006,u+.006,y+.120,y+.156,depth-.006,depth+.006,iron))

    # The corner pier carries a sloping iron rain hood above the flame. Its
    # front and underside stay open toward the shelf and the approach.
    parts.append(frame.block("Rain hood masonry plate",122.60,122.73,y+.37,y+.66,-.015,.040,iron))
    parts.append(frame.block("Rain hood cantilever",122.64,122.70,y+.56,y+.62,.028,.36,iron))
    profile = ((122.07,.28,.62),(122.71,.28,.62),(122.71,.59,.49),(122.07,.59,.49))
    hood = [frame.world(across,y+height+lift,outward) for lift in (0.,.024)
            for across,outward,height in profile]
    parts.append(geometry["mesh"]("Wash shelf rain hood",hood,
        [(3,2,1,0),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)],iron))
    return parts, frame.world(u,y+.156,depth), frame.world(u,y+.222,.48)


def main(root, parent, output):
    sha = town["sha"]
    if (output.exists() or any(sha(parent/name) != digest for name,digest in TOWN_PINS.items()) or
        any(sha(root/path) != digest for path,digest in INPUT_PINS.items())):
        raise ValueError("Use the exact parent town, survey and wall masters, and a fresh output folder.")
    layout_file = root / OUTPUT_SOURCE / "layout.json"
    entries = json.loads(layout_file.read_bytes())["facades"]
    sites = {entry["id"]:entry for entry in json.loads((root / SURVEY).read_bytes())["buildings"]}
    output.mkdir(parents=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    trimmed = output / "town-without-original-facades.glb"
    facades, removed = isolate_facades(root, parent / TOWN, trimmed, entries, sites)
    stone = town["material"]("HordeTownStone",(.35,.30,.22),.92)
    wood = town["material"]("HordeTavernTimber",(.29,.18,.094),.84)
    iron = town["material"]("HordeHearthChar",(.06,.05,.04),.81)
    clay = town["material"]("HordeTownRoofClay",(.24,.125,.072),.9)
    parts = []
    wash_flame = wash_light = None
    for entry, frame in zip(entries, facades, strict=True):
        floor = sites[entry["building"]]["actualFloorY"]
        rects = [window_rect(window,floor) for window in entry["windows"]]
        parts.append(masonry(entry["name"],frame,rects,stone))
        for window, rect in zip(entry["windows"],rects,strict=True):
            parts.extend(dress_window(window,frame,rect,stone,wood,iron))
        if entry["building"] == "B03":
            rack, wash_flame, wash_light = kitchen_rack(frame,floor,wood,clay,iron)
            parts.extend(rack)
    if wash_flame is None:
        raise ValueError("The garden-house wash shelf lamp requires its east frontage.")
    master = output / "house-frontages.blend"
    bpy.ops.wm.save_as_mainfile(filepath=str(master), compress=True)
    patch = output / "frontages.glb"
    geometry["join_parts"](parts,"BellwetherHouseFrontages")
    bpy.ops.export_scene.gltf(filepath=str(patch),export_format="GLB",use_selection=True,
                             export_apply=True,export_normals=True,export_tangents=True,export_animations=False)
    runtime = output / TOWN
    added, vertices, primitives = town["join_town"](trimmed,patch,runtime)
    delta = added - removed
    if not 0 < delta <= 1100 or primitives != 6:
        raise ValueError(f"Frontages exceed the triangle or primitive budget: {delta}, {primitives}")
    manifest = json.loads((parent / MANIFEST).read_bytes())
    manifest["budgets"].update(maxVertices=vertices,maxIndices=manifest["budgets"]["maxIndices"]+delta*3)
    manifest["lods"][0]["maxTriangles"] += delta
    town["save_json"](output / MANIFEST,manifest)
    header = output / "geometry.generated.h"
    flame = ", ".join(f"{value:.6f}f" for value in wash_flame)
    light = ", ".join(f"{value:.6f}f" for value in wash_light)
    header.write_text("#pragma once\n#include <array>\n#include <cstddef>\n\n"
                      "// Generated by tools/author-bellwether-house-frontages.py.\n"
                      "namespace horde::gameplay::bellwether {\n"
                      f"inline constexpr std::size_t kHouseFrontageSolidTriangles={delta};\n"
                      f"inline constexpr std::array<float,3> kGardenWashLampFlame{{{flame}}};\n"
                      f"inline constexpr std::array<float,3> kGardenWashLampLight{{{light}}};\n"
                      "}\n", encoding="utf-8", newline="\n")
    town["save_json"](output / "authoring-receipt.json",dict(
        parentSha256=TOWN_PINS,sourceSha256={key.as_posix():value for key,value in INPUT_PINS.items()},
        blender=bpy.app.version_string,recipeSha256=sha(RECIPE),layoutSha256=sha(layout_file),
        removedSolidTriangles=removed,addedSolidTriangles=added,netSolidTriangles=delta,
        gardenWashLampFlame=wash_flame,gardenWashLampLight=wash_light,
        townVertices=vertices,townTriangles=manifest["lods"][0]["maxTriangles"],
        files={file.name:sha(file) for file in (master,header,runtime,output / MANIFEST)}))


if __name__ == "__main__":
    main(*(Path(arg).resolve() for arg in sys.argv[sys.argv.index("--")+1:]))

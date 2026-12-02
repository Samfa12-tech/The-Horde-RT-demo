"""Create source-only market display and tavern delivery meshes in Blender.

The caller owns the terrain probe, GLB join/export, provenance pins and budget
receipt.  ``author(root, ground)`` returns a list of Blender mesh objects;
points are supplied to the existing geometry helper in Horde engine metres.
"""
import json
import math
from pathlib import Path
import runpy

import bpy
import bmesh
from mathutils import Vector


HERE = Path(__file__).resolve()
SOURCE = Path("assets/models/world/source/bellwether-market-work-v1")
town = runpy.run_path(str(HERE.with_name("author-bellwether-mill-works.py")))
geometry = runpy.run_path(str(HERE.with_name("author-bellwether-mill-crossing.py")))


def author(root, ground):
    root = Path(root).resolve()
    layout = json.loads((root / SOURCE / "layout.json").read_text(encoding="utf-8"))
    materials = {
        "HordeTavernTimber": ((.27, .16, .085), .88),
        "HordeTownRoofClay": ((.34, .22, .12), .93),
        "HordeHearthChar": ((.065, .045, .036), .88),
        "HordePrivyLinen": ((.82, .74, .58), .94),
    }
    finish = {}
    for name, (colour, roughness) in materials.items():
        finish[name] = bpy.data.materials.get(name) or town["material"](name, colour, roughness)
    timber = finish["HordeTavernTimber"]
    clay = finish["HordeTownRoofClay"]
    char = finish["HordeHearthChar"]
    linen = finish["HordePrivyLinen"]
    parts = []

    def box(name, cx, cz, width, depth, bottom, top, material):
        if min(width, depth, top-bottom) <= 0:
            raise ValueError(f"Invalid dimensions for {name}")
        parts.append(town["block"](name, cx-width/2, cx+width/2,
                                    cz-depth/2, cz+depth/2, bottom, top, material))

    def beam(name, start, end, width, depth, material):
        start, end = Vector(start), Vector(end)
        direction = (end-start).normalized()
        guide = Vector((0, 1, 0)) if abs(direction.y) < .9 else Vector((0, 0, 1))
        across = direction.cross(guide).normalized()
        up = across.cross(direction)
        corners = [across*(a*width/2) + up*(b*depth/2)
                   for a, b in ((-1,-1),(1,-1),(1,1),(-1,1))]
        parts.append(geometry["mesh"](name,
            [tuple(point+offset) for point in (start,end) for offset in corners],
            [(0,1,2,3),(4,7,6,5),(0,4,5,1),(1,5,6,2),
             (2,6,7,3),(3,7,4,0)], material))

    def orient_outward(obj):
        bm = bmesh.new()
        bm.from_mesh(obj.data)
        if bm.calc_volume(signed=True) < 0.0:
            bmesh.ops.reverse_faces(bm, faces=bm.faces)
            bm.normal_update()
            bm.to_mesh(obj.data)
        bm.free()
        return obj

    def turned(name, centre, profile, sides, material):
        x, y, z = centre
        points = [(x+radius*math.cos(math.tau*i/sides), y+height,
                   z+radius*math.sin(math.tau*i/sides))
                  for height, radius in profile for i in range(sides)]
        faces = []
        for level in range(len(profile)-1):
            for i in range(sides):
                j = (i+1) % sides
                a, b = level*sides+i, level*sides+j
                faces.append((a, (level+1)*sides+i, (level+1)*sides+j, b))
        # Explicit cap triangles keep the closed body deterministic on export.
        for i in range(1, sides-1):
            faces.append((0, i+1, i))
            top = (len(profile)-1)*sides
            faces.append((top, top+i, top+i+1))
        parts.append(orient_outward(geometry["mesh"](name, points,
            [tuple(reversed(face)) for face in faces], material)))

    def wheel(name, cx, cy, cz, radius, track, material):
        sides = 8
        inner = radius*.62
        points = []
        for zoff, r in ((-track/2, radius), (-track/2, inner),
                        (track/2, radius), (track/2, inner)):
            points.extend((cx+r*math.cos(math.tau*i/sides),
                           cy+r*math.sin(math.tau*i/sides), cz+zoff)
                          for i in range(sides))
        outer0, inner0, outer1, inner1 = 0, sides, 2*sides, 3*sides
        faces = []
        for i in range(sides):
            j = (i+1) % sides
            faces.extend(((outer0+i, outer1+i, outer1+j, outer0+j),
                          (inner0+j, inner1+j, inner1+i, inner0+i),
                          (outer0+j, outer0+i, inner0+i, inner0+j),
                          (outer1+i, outer1+j, inner1+j, inner1+i)))
        parts.append(orient_outward(geometry["mesh"](name, points,
            [tuple(reversed(face)) for face in faces], material)))
        hub = []
        hub_radius = .105
        for zoff in (-track*.58, track*.58):
            hub.extend((cx+hub_radius*math.cos(math.tau*i/sides),
                        cy+hub_radius*math.sin(math.tau*i/sides), cz+zoff)
                       for i in range(sides))
        hub_faces = []
        for i in range(sides):
            j=(i+1)%sides
            hub_faces.append((i, sides+i, sides+j, j))
        hub_faces.extend((tuple(reversed(range(sides))), tuple(range(sides,2*sides))))
        parts.append(orient_outward(geometry["mesh"](name+" hub", hub,
            [tuple(reversed(face)) for face in hub_faces], timber)))
        # Two full diametric timbers make four load-bearing spokes.
        for angle in (math.pi*.16,math.pi*.66):
            dx,dy=math.cos(angle)*radius*.91,math.sin(angle)*radius*.91
            beam(name+" cross spoke",(cx-dx,cy-dy,cz),(cx+dx,cy+dy,cz),.066,track*.76,timber)

    # One customer-side box makes bulk root stock read at both pitches without
    # filling the counter approach or repeating the existing tray groups.
    veg = layout["vegetableDisplay"]
    vx, vz = veg["anchor"]
    vy = ground(vx, vz)+.87
    width, depth, _ = veg["crate"]
    base = vy+.018
    box("Market work | produce crate floor", vx, vz, width, depth, base, base+.035, timber)
    # Two low, open slat courses. The broken gaps read as separate boards while
    # remaining below the existing counter line from the customer approach.
    for level in range(2):
        low, high = base+.035+level*.13, base+.085+level*.13
        for side in (-1,1):
            box(f"Market work | produce long slat {level}-{side}", vx,
                vz+side*(depth/2-.018), width, .036, low, high, timber)
            box(f"Market work | produce end slat {level}-{side}",
                vx+side*(width/2-.018), vz, .036, depth-.04, low, high, timber)
    for index, offset in enumerate(veg["produceOffsets"]):
        profile = ((0.,.13),(.16,.16),(.27,.055))
        turned(f"Market work | russet root {index+1}",
               (vx+offset, base+.085, vz), profile, 5, clay)

    # The narrow open rack and its two large linen bundles add a legible
    # merchant silhouette at the stall's free customer-side corner.
    display = layout["supplyDisplay"]
    dx, dz = display["anchor"]
    dy = ground(dx,dz)+.87
    for side in (-1,1):
        box(f"Market work | rack upright {side}", dx+side*.31, dz,
            .055, .075, dy, dy+display["height"], timber)
    for level, y in enumerate((dy+.22,dy+.56)):
        box(f"Market work | rack shelf {level+1}", dx,dz,
            display["width"], display["depth"], y,y+.055,timber)
    for side in (-1,1):
        box(f"Market work | rack back rail {side}",dx,dz+.13,
            display["width"]-.08,.045,dy+.19+side*.17,dy+.24+side*.17,timber)
    turned("Market work | linen roll",(dx-.12,dy+.30,dz),
           ((0.,.14),(.15,.15),(.30,.13)),6,linen)
    turned("Market work | tied linen parcel",(dx+.13,dy+.64,dz),
           ((0.,.18),(.13,.22),(.29,.14)),6,linen)

    # The delivery handcart sits in the east service yard, outside the south
    # ramp corridor. Handles point east; its west-facing wheel/cask silhouette
    # remains visible from the normal approach camera.
    cart = layout["tavernDelivery"]
    cx, cz = cart["anchor"]
    cy = ground(cx,cz)
    bed_length, _, plank = cart["bed"]
    wheel_radius, wheel_track = cart["wheelRadius"], cart["wheelTrack"]
    wheel_y = cy+wheel_radius+.018
    for side in (-1,1):
        wheel(f"Tavern delivery | timber wheel {side}",cx-.12,wheel_y,
              cz+side*wheel_track/2,wheel_radius,.095,timber)
    # Low two-plank bed with two substantial side rails.
    bed_y = cy+wheel_radius+.20
    for zoff in (-.25,.25):
        box("Tavern delivery | bed plank",cx,cz+zoff,
            bed_length,plank,bed_y,bed_y+.055,timber)
    for side in (-1,1):
        box("Tavern delivery | bed side rail",cx,cz+side*.46,
            bed_length,.075,bed_y+.045,bed_y+.14,timber)
    for side in (-1,1):
        beam("Tavern delivery | long handle",
             (cx+.52,bed_y+.02,cz+side*.37),
             (cx+cart["handleLength"]+.52,bed_y+.11,cz+side*.37),.065,.065,timber)
    # Raised oak cradle carries the coopered cask over the axle. Char bands
    # use the admitted dark material row; no metal or new finish is added.
    cask_base = bed_y+.14
    for side in (-1,1):
        beam("Tavern delivery | cask cradle rail",
             (cx-.33,cask_base,cz+side*.23),(cx+.15,cask_base,cz+side*.23),
             .08,.08,timber)
    cask_centre=(cx-.10,cask_base,cz)
    cask_radius, cask_height = cart["cask"]
    profile=((0.,cask_radius*.84),(.14,cask_radius),
             (cask_height*.75,cask_radius*.875),(cask_height,cask_radius*.75))
    turned("Tavern delivery | coopered cask",cask_centre,profile,8,timber)
    for level,radius in ((cask_height*.22,cask_radius*1.025),
                         (cask_height*.80,cask_radius*.91)):
        turned("Tavern delivery | char cask hoop",
               (cask_centre[0],cask_base+level,cask_centre[2]),
               ((0.,radius),(.024,radius)),8,char)
    sack_x=cx+.49
    turned("Tavern delivery | linen sack",(sack_x,cask_base,cz),
           ((0.,.22),(.20,.26),(.47,.08)),6,linen)

    # Keep all mesh objects selected for deterministic caller-side joins.
    bpy.ops.object.select_all(action="DESELECT")
    for part in parts:
        part.select_set(True)
    return parts

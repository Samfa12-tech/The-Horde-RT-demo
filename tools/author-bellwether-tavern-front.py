"""Dress B01's real south taproom opening as a paired public window.

Blender 5.2:
  blender --background --factory-startup --python-exit-code 1 \
    --python tools/author-bellwether-tavern-front.py -- ROOT PARENT_TOWN_GLB NEW_OUTPUT

The output directory must be unused. The recipe only appends solid dressing to
the pinned town; the masonry aperture and separately loaded dielectric pane stay
unchanged, so sunlight and views still use the physical opening.
"""
import json
import math
from pathlib import Path
import runpy
import sys

import bpy
import bmesh
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree


RECIPE = Path(__file__).resolve()
town = runpy.run_path(str(RECIPE.with_name("author-bellwether-mill-works.py")))
geometry = runpy.run_path(str(RECIPE.with_name("author-bellwether-mill-crossing.py")))
PARENT = "256d5370fd95505177b7e78aa5107c04b5dac27cb52fe85578d8edc66fe73399"
SURVEY = "ea61d89fcf753652b4e7ea4d7833988a5895eca9c1d6e21ed7fb3d91c2ee1585"
SHELL_SURVEY = "a93c72970511f41a783c12fcce986b78d9ddf4fc8f38d1a036edf767cad07b85"
BOX = [(0, 1, 2, 3), (4, 5, 1, 0), (5, 6, 2, 1), (6, 7, 3, 2),
       (7, 4, 0, 3), (7, 6, 5, 4)]


def remove_south_east_wall(previous, output, tavern):
    """Remove only the original closed 12-triangle B01 south-east wall block."""
    doc, blocks = town["read_glb"](previous)
    owner, = (node for node in doc["nodes"] if node["name"] == "BellwetherSolid")
    stone, = (primitive for primitive in doc["meshes"][owner["mesh"]]["primitives"]
              if doc["materials"][primitive["material"]]["name"] == "HordeTownStone")
    vertices = town["read_accessor"](doc, blocks, stone["attributes"]["POSITION"])
    indices = town["read_accessor"](doc, blocks, stone["indices"]).reshape(-1, 3)
    faces = vertices[indices]
    west, east = 88.18, tavern["engineX"] + tavern["width"]/2 - .42
    interior, exterior = tavern["engineZ"] + tavern["depth"]/2 - .42, tavern["engineZ"] + tavern["depth"]/2
    bottom, top = tavern["foundationBottomY"], tavern["actualFloorY"] + tavern["wallHeight"] - .02
    bounds = ((west, east), (bottom, top), (interior, exterior))
    corner_vertex = np.ones(len(vertices), dtype=bool)
    for axis, (low, high) in enumerate(bounds):
        corner_vertex &= (np.isclose(vertices[:, axis], low, atol=.0002, rtol=0) |
                          np.isclose(vertices[:, axis], high, atol=.0002, rtol=0))
    matches = corner_vertex[indices].all(axis=1)
    if int(matches.sum()) != 12:
        raise ValueError(f"Expected the 12-triangle B01 south-east wall, found {int(matches.sum())}")
    town["write_accessor"](doc, blocks, stone["indices"], indices[~matches].reshape(-1, 1))
    town["save_glb"](output, doc, blocks)
    return 12, (west, east, bottom, top, interior, exterior)


def build_front(survey, wall):
    oak = town["material"]("HordeTavernTimber", (.27, .15, .08), .86)
    clay = town["material"]("HordeTownRoofClay", (.30, .13, .065), .86)
    iron = town["material"]("HordeHearthChar", (.045, .038, .031), .82)
    stone = town["material"]("HordeTownStone", (.31, .28, .22), .90)
    linen = town["material"]("HordePrivyLinen", (.82, .74, .58), .94)
    parts = []
    (pane_min, pane_max) = survey["windowBounds"]
    x0, sill, plane = pane_min
    x1, head, _ = pane_max
    # Recover the authored opening from its inset glazing. The existing frame is
    # 80 mm wide on every side; the central mullion makes two honest casements.
    opening = (x0 - .08, x1 + .08, sill - .08, head + .08)
    west, east, bottom, top = opening

    def block(name, xa, xb, za, zb, ya, yb, finish, bevel=0):
        parts.append(town["block"](name, xa, xb, za, zb, ya, yb, finish, bevel))

    def mesh(name, points, faces, finish):
        parts.append(geometry["mesh"](name, points, faces, finish))

    def beam(name, start, end, width, depth, finish):
        start, end = Vector(start), Vector(end)
        direction = (end - start).normalized()
        guide = Vector((0, 1, 0)) if abs(direction.y) < .9 else Vector((0, 0, 1))
        across = direction.cross(guide).normalized()
        up = across.cross(direction)
        corners = [across * (a * width / 2) + up * (b * depth / 2)
                   for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        mesh(name, [tuple(point + offset) for point in (start, end) for offset in corners], BOX, finish)

    def turned(name, centre, profile, sides, finish):
        cx, cy, cz = centre
        points = [(cx + radius * math.cos(math.tau * index / sides), cy + height,
                   cz + radius * math.sin(math.tau * index / sides))
                  for height, radius in profile for index in range(sides)]
        faces = [tuple(reversed(range(sides))),
                 tuple(range((len(profile)-1)*sides, len(profile)*sides))]
        for level in range(len(profile)-1):
            for index in range(sides):
                a = level*sides + index
                b = level*sides + (index+1) % sides
                faces.append((a, b, b+sides, a+sides))
        # Engine-to-Blender axis conversion flips handedness; reverse the
        # lathe faces so every exported closed vessel/wick has outward winding.
        mesh(name, points, [tuple(reversed(face)) for face in faces], finish)

    # Deep, useful sills and architraves read from both the square and taproom.
    block("South window exterior sill", west-.17, east+.17, 118.95, 119.42,
          bottom-.14, bottom-.035, oak, .018)
    block("South window interior serving ledge", west-.12, east+.12, 118.48, 118.93,
          bottom-.11, bottom-.018, oak, .014)
    for label, xa, xb in (("west", west-.14, west), ("east", east, east+.14)):
        block(f"South window exterior {label} jamb", xa, xb, 119.00, 119.30,
              bottom-.14, top+.14, oak, .012)
        block(f"South window interior {label} jamb", xa+.035, xb-.035, 118.57, 118.79,
              bottom-.06, top+.08, oak, .009)
    block("South window exterior head", west-.14, east+.14, 119.00, 119.30,
          top, top+.14, oak, .012)
    block("South window interior head", west-.105, east+.105, 118.57, 118.79,
          top, top+.08, oak, .009)

    # Two open board-and-batten shutters explain the aperture from the market.
    shutter_bottom, shutter_top = bottom-.035, top+.035
    leaves = (("west", west-.87, west-.16), ("east", east+.16, east+.87))
    for side, xa, xb in leaves:
        for plank in range(3):
            pa = xa + plank*(xb-xa)/3 + .006
            pb = xa + (plank+1)*(xb-xa)/3 - .006
            block(f"South window {side} shutter board {plank+1}", pa, pb, 119.255, 119.325,
                  shutter_bottom, shutter_top, oak, .008)
        for level in (.20, .78):
            y = shutter_bottom + level*(shutter_top-shutter_bottom)
            block(f"South window {side} shutter batten", xa+.035, xb-.035, 119.325, 119.385,
                  y-.045, y+.045, oak, .006)
        direction = 1 if side == "west" else -1
        beam(f"South window {side} shutter brace",
             (xa+.10 if direction > 0 else xb-.10, shutter_bottom+.16, 119.37),
             (xb-.10 if direction > 0 else xa+.10, shutter_top-.16, 119.37),
             .075, .052, oak)
        hinge_x = xb-.025 if side == "west" else xa+.025
        for level in (.22, .76):
            y = shutter_bottom + level*(shutter_top-shutter_bottom)
            block(f"South window {side} iron hinge", hinge_x-.20, hinge_x+.20,
                  119.382, 119.410, y-.026, y+.026, iron, .004)

    # A squat working oil cup occupies the interior ledge, not the street. The
    # porch lamp remains responsible for the facade and nearest shutter.
    lamp = (east-.39, bottom-.018, 118.70)
    turned("Taproom window oil cup", lamp,
           [(0, .092), (.035, .125), (.085, .142), (.112, .132),
            (.125, .103), (.128, .071), (.105, .052)], 12, clay)
    turned("Taproom window charred wick", lamp, [(.105, .014), (.167, .011)], 6, iron)
    flame = (lamp[0], lamp[1]+.184, lamp[2])
    light = (lamp[0], lamp[1]+.32, lamp[2]-.09)

    # These unobstructed centres are used by the recipe's through-sight check.
    mullion = (west+east)/2
    witnesses = ((west+.28, (bottom+top)/2), (east-.28, (bottom+top)/2))
    layout = dict(
        opening=dict(west=west, east=east, bottom=bottom, top=top,
                     southWall=119.2, pairedCasements=True),
        clearSightWitnesses=[[x, y, 118.25, 119.72] for x, y in witnesses],
        exteriorShutters=[list(leaves[0][1:]), list(leaves[1][1:])],
        interiorServingLedge=[west-.12, east+.12, bottom-.11, bottom-.018, 118.48, 118.93],
        oilLamp=dict(foot=list(lamp), flame=list(flame), light=list(light)),
        coordination=dict(exteriorCameraTarget=[mullion, (bottom+top)/2, 119.2],
                          interiorCamera=[84.95, survey["southDoor"][1]+1.62, 115.8],
                          interiorTarget=[mullion, (bottom+top)/2, 119.0]),
        exclusions=dict(ramp=[survey["southDoor"][0]-survey["rampWidth"]/2,
                              survey["southDoor"][0]+survey["rampWidth"]/2],
                        firstNewX=leaves[0][1], canopyAndSignEndX=85.22,
                        fuelRackBelowSill=True))

    # Rebuild the entire former 12-triangle east wall block around a second,
    # genuinely open elevated work window. This is a single manifold stone shell with
    # exterior/interior sheets, outer closures and four stone reveals.
    wall_west, wall_east, wall_bottom, wall_top, wall_inside, wall_outside = wall
    hatch = (90.40, 94.10, survey["southDoor"][1]+1.05, survey["southDoor"][1]+2.75)
    hw, he, hb, ht = hatch
    vertices, faces, vertex_index = [], [], {}

    def index(point):
        key = tuple(round(value, 7) for value in point)
        if key not in vertex_index:
            vertex_index[key] = len(vertices)
            vertices.append(point)
        return vertex_index[key]

    def quad(points):
        faces.append(tuple(index(point) for point in points))

    xs, ys = (wall_west,hw,he,wall_east), (wall_bottom,hb,ht,wall_top)
    # Matching 4x4 grids on both wall faces. The central cell is the opening;
    # matching perimeter segmentation prevents T-junctions at every closure.
    for z in (wall_inside, wall_outside):
        for xi in range(3):
            for yi in range(3):
                if (xi,yi) == (1,1):
                    continue
                quad([(xs[xi],ys[yi],z),(xs[xi+1],ys[yi],z),
                      (xs[xi+1],ys[yi+1],z),(xs[xi],ys[yi+1],z)])
    for xi in range(3):
        quad([(xs[xi],wall_bottom,wall_inside),(xs[xi+1],wall_bottom,wall_inside),
              (xs[xi+1],wall_bottom,wall_outside),(xs[xi],wall_bottom,wall_outside)])
        quad([(xs[xi],wall_top,wall_inside),(xs[xi+1],wall_top,wall_inside),
              (xs[xi+1],wall_top,wall_outside),(xs[xi],wall_top,wall_outside)])
    for yi in range(3):
        quad([(wall_west,ys[yi],wall_inside),(wall_west,ys[yi+1],wall_inside),
              (wall_west,ys[yi+1],wall_outside),(wall_west,ys[yi],wall_outside)])
        quad([(wall_east,ys[yi],wall_inside),(wall_east,ys[yi+1],wall_inside),
              (wall_east,ys[yi+1],wall_outside),(wall_east,ys[yi],wall_outside)])
    quad([(hw,hb,wall_inside),(he,hb,wall_inside),(he,hb,wall_outside),(hw,hb,wall_outside)])
    quad([(hw,ht,wall_inside),(he,ht,wall_inside),(he,ht,wall_outside),(hw,ht,wall_outside)])
    quad([(hw,hb,wall_inside),(hw,ht,wall_inside),(hw,ht,wall_outside),(hw,hb,wall_outside)])
    quad([(he,hb,wall_inside),(he,ht,wall_inside),(he,ht,wall_outside),(he,hb,wall_outside)])
    rebuilt = geometry["mesh"]("B01 south east wall with taproom window", vertices, faces, stone)
    bm = bmesh.new()
    bm.from_mesh(rebuilt.data)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(rebuilt.data)
    bm.free()
    parts.append(rebuilt)

    # The oak lintel visibly carries the opening. Deep reveals and one parked
    # shutter make the hatch readable while leaving every sight ray open.
    block("East taproom window load-bearing lintel", hw-.22, he+.22, wall_inside-.03, wall_outside+.22,
          ht, ht+.22, oak, .018)
    block("East taproom window exterior sill", hw-.17, he+.17, wall_outside-.10, wall_outside+.30,
          hb-.13, hb-.025, stone, .018)
    for side, xa, xb in (("west", hw-.12, hw), ("east", he, he+.12)):
        block(f"East taproom window {side} oak casing", xa, xb, wall_outside+.015, wall_outside+.18,
              hb-.02, ht, oak, .009)
    # Single outward-open shutter parks on the uncluttered east bay.
    sx0, sx1 = he+.18, he+1.76
    for plank in range(4):
        xa = sx0 + plank*(sx1-sx0)/4 + .006
        xb = sx0 + (plank+1)*(sx1-sx0)/4 - .006
        block(f"East taproom window open shutter board {plank+1}", xa, xb,
              wall_outside+.055, wall_outside+.125, hb+.015, ht-.035, oak, .008)
    for level in (.22, .77):
        y = hb + level*(ht-hb)
        block("East taproom window shutter batten", sx0+.04, sx1-.04,
              wall_outside+.125, wall_outside+.18, y-.045, y+.045, oak, .005)
    beam("East taproom window shutter brace", (sx0+.13,hb+.16,wall_outside+.17),
         (sx1-.13,ht-.16,wall_outside+.17), .082, .052, oak)
    for y in (hb+.33, ht-.34):
        block("East taproom window iron hinge", he-.08, he+.34, wall_outside+.175, wall_outside+.205,
              y-.027, y+.027, iron, .003)

    # A continuous work/dining table is reachable from the same taproom floor.
    # The yard is several metres below it, so this is not outside service.
    counter_top = survey["southDoor"][1]+.98
    block("Taproom window worktable", hw+.16, he-.16, 117.64, wall_inside-.035,
          counter_top-.13, counter_top, oak, .018)
    for x in (hw+.31, he-.31):
        block("Taproom window worktable leg", x-.075, x+.075, 117.76, 118.43,
              survey["southDoor"][1], counter_top-.12, oak, .012)
    block("Taproom window worktable stretcher", hw+.31, he-.31, 117.92, 118.06,
          survey["southDoor"][1]+.24, survey["southDoor"][1]+.34, oak, .01)
    # A worn pale runner and two clay measures catch moon/porch spill without a
    # new street light, making the usable counter readable through the opening.
    runner_y = counter_top+.006
    block("Taproom counter linen runner", hw+.40, he-.40, 117.79, 118.50,
          runner_y, runner_y+.012, linen, .002)
    for index, x in enumerate((91.20, 93.18), 1):
        turned(f"Taproom worktable clay measure {index}", (x,counter_top,118.25),
               [(0,.075),(.035,.095),(.19,.102),(.235,.086),(.238,.066),(.205,.056)],
               8, clay)

    # A thin, closed limewashed render layer gives the moon a broad rough pale
    # surface to describe. It covers only existing masonry: the door and both
    # real apertures remain physically open, and the lower stone plinth stays
    # exposed. Small recessed joints and unequal panels keep an old hand-laid
    # rhythm instead of reading as a luminous or modern flat panel.
    facade_west = 79.72
    render_low = survey["southDoor"][1]+.64
    render_high = wall_top-.12
    render_back, render_front = wall_outside+.006, wall_outside+.042

    def render_panel(label, xa, xb, ya, yb, inset=0.):
        if xb-xa > .08 and yb-ya > .08:
            block("Limewashed " + label, xa+.018, xb-.018, render_back+inset,
                  render_front+inset, ya+.018, yb-.018, linen, .003)

    # West/porch return and the staggered infill around each lower opening.
    render_panel("west return", facade_west, 81.20, render_low, render_high, -.003)
    render_panel("door head bay", 81.20, 83.40, survey["southDoor"][1]+2.65, render_high, .002)
    # Start 20 mm farther onto masonry so the east approach lane at x=83.18
    # retains more than the 0.24 m player-capsule radius through the doorway.
    render_panel("door-window pier", 83.42, 86.36, render_low, render_high)
    render_panel("glazed window apron", 86.36, 88.18, render_low, bottom, -.002)
    render_panel("glazed window head", 86.36, 88.18, top, render_high, .003)
    render_panel("central pier", 88.18, hw, render_low, render_high, -.002)
    render_panel("east window apron", hw, he, render_low, hb, .002)
    render_panel("east window head", hw, he, ht, render_high, -.001)
    render_panel("east bay inner", he, 97.46, render_low, render_high, .002)
    render_panel("east bay outer", 97.46, wall_east, render_low+.055, render_high, -.003)

    # Oak uprights, tie beams and restrained braces align with the openings and
    # remain proud of the render, preserving a legible medieval load path.
    timber_z0, timber_z1 = wall_outside+.045, wall_outside+.135
    # Door/window-edge uprights stay wholly on the adjacent masonry rather
    # than stealing millimetres from the clear apertures or door swing.
    for x in (facade_west,81.08,83.52,86.24,88.30,hw-.15,he+.15,97.46,wall_east):
        block("South facade structural upright", x-.075, x+.075, timber_z0,timber_z1,
              render_low-.04, render_high+.05, oak, .009)
    # The sill-height tie bears only on masonry. Two pieces terminate before
    # the south-door jambs so neither ramp edge nor the widened centre doorway
    # acquires an invisible knee-height obstruction.
    block("South facade lower tie west", facade_west-.04,81.15,timber_z0,timber_z1,
          render_low-.045,render_low+.115,oak,.01)
    block("South facade lower tie east",83.45,wall_east+.04,timber_z0,timber_z1,
          render_low-.045,render_low+.115,oak,.01)
    tie_low = max(top,ht)+.10
    block("South facade window tie",facade_west-.04,wall_east+.04,timber_z0,timber_z1,
          tie_low,tie_low+.18,oak,.012)
    block("South facade eave tie",facade_west-.04,wall_east+.04,timber_z0,timber_z1,
          render_high-.09,render_high+.10,oak,.012)
    for index,(xa,xb,rise_left) in enumerate(((83.47,86.29,True),(88.25,hw-.07,False),
                                               (he+.07,97.39,True),(97.53,wall_east-.07,False)),1):
        low=(xa, tie_low+.20, wall_outside+.125) if rise_left else (xb, tie_low+.20, wall_outside+.125)
        high=(xb, render_high-.18, wall_outside+.125) if rise_left else (xa, render_high-.18, wall_outside+.125)
        beam(f"South facade upper brace {index}",low,high,.115,.075,oak)

    hatch_y = (hb+ht)/2
    layout["eastTaproomWindow"] = dict(west=hw, east=he, bottom=hb, top=ht,
        inside=wall_inside, outside=wall_outside, worktableTop=counter_top,
        shutter=[sx0,sx1], clearSightWitnesses=[[91.0,hatch_y,118.10,119.72],
        [92.25,hatch_y,118.10,119.72],[93.5,hatch_y,118.10,119.72]],
        solidRayWitnesses=[[92.25,ht+.34,118.10,119.72],[92.25,hb-.30,118.10,119.72]])
    layout["clearSightWitnesses"].extend(layout["eastTaproomWindow"]["clearSightWitnesses"])
    layout["solidRayWitnesses"] = layout["eastTaproomWindow"]["solidRayWitnesses"]
    door_floor = survey["southDoor"][1]
    layout["doorClearRayWitnesses"] = [
        [x,y,118.10,119.72] for y in (door_floor+.32,render_low+.04)
        for x in (81.34,82.30,83.26)]
    layout["limewashedFacade"] = dict(west=facade_west,east=wall_east,bottom=render_low,
        top=render_high,stonePlinthTop=render_low,finish="HordePrivyLinen rough pale row",
        activeLightAdded=False)
    return parts, layout


def through_sight(path, layout):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=str(path))
    points, faces = [], []
    for obj in bpy.context.scene.objects:
        if obj.type != "MESH" or obj.name != "BellwetherSolid":
            continue
        offset = len(points)
        points.extend(obj.matrix_world @ vertex.co for vertex in obj.data.vertices)
        faces.extend(tuple(offset+i for i in face.vertices) for face in obj.data.polygons)
    tree = BVHTree.FromPolygons(points, faces)
    results = []
    for x, y, inside_z, outside_z in layout["clearSightWitnesses"]:
        # Blender stores engine +Z as -Y and engine +Y as +Z.
        origin = Vector((x, -outside_z, y))
        distance = outside_z-inside_z
        hit, _, _, _ = tree.ray_cast(origin, Vector((0, 1, 0)), distance)
        results.append(dict(point=[x, y], clear=hit is None))
    if not all(row["clear"] for row in results):
        raise ValueError(f"A paired south-window sightline is blocked: {results}")
    solids = []
    for x, y, inside_z, outside_z in layout["solidRayWitnesses"]:
        origin = Vector((x, -outside_z, y))
        hit, _, _, _ = tree.ray_cast(origin, Vector((0, 1, 0)), outside_z-inside_z)
        solids.append(dict(point=[x,y], solid=hit is not None))
    if not all(row["solid"] for row in solids):
        raise ValueError(f"An east-window load path is unexpectedly open: {solids}")
    door = []
    for x,y,inside_z,outside_z in layout["doorClearRayWitnesses"]:
        origin = Vector((x,-outside_z,y))
        hit, _, _, _ = tree.ray_cast(origin,Vector((0,1,0)),outside_z-inside_z)
        door.append(dict(point=[x,y],clear=hit is None))
    if not all(row["clear"] for row in door):
        raise ValueError(f"A south-door ramp/beam-height sightline is blocked: {door}")
    return results, solids, door


def audit_combined_mesh(path):
    """Independent indexed-triangle audit of the final GLB, after all joins."""
    doc, blocks = town["read_glb"](path)
    signed_volume = 0.0
    degenerate = 0
    triangles = 0
    for mesh in doc["meshes"]:
        for primitive in mesh["primitives"]:
            positions = town["read_accessor"](doc, blocks, primitive["attributes"]["POSITION"]).astype(np.float64)
            indices = town["read_accessor"](doc, blocks, primitive["indices"]).reshape(-1, 3)
            tri = positions[indices]
            cross = np.cross(tri[:,1]-tri[:,0], tri[:,2]-tri[:,0])
            degenerate += int((np.linalg.norm(cross, axis=1) < 1e-10).sum())
            signed_volume += float(np.einsum("ij,ij->i", tri[:,0], np.cross(tri[:,1],tri[:,2])).sum()/6.0)
            triangles += len(indices)
    if degenerate or not math.isfinite(signed_volume) or abs(signed_volume) < 1.0:
        raise ValueError(f"Final combined mesh audit failed: {triangles}, {degenerate}, {signed_volume}")
    return dict(triangles=triangles, degenerateTriangles=degenerate,
                signedVolumeCubicMetres=signed_volume)


def audit_exported_wall(path, wall, opening):
    """Prove the exported replacement wall is closed, manifold and outward."""
    doc, blocks = town["read_glb"](path)
    west,east,bottom,top,inside,outside = wall
    hw,he,hb,ht = opening
    xs,ys,zs = (west,hw,he,east), (bottom,hb,ht,top), (inside,outside)
    allowed = {(round(x,5),round(y,5),round(z,5)) for x in xs for y in ys for z in zs}
    selected = []
    for mesh in doc["meshes"]:
        for primitive in mesh["primitives"]:
            if doc["materials"][primitive["material"]]["name"] != "HordeTownStone":
                continue
            positions = town["read_accessor"](doc, blocks, primitive["attributes"]["POSITION"]).astype(np.float64)
            indices = town["read_accessor"](doc, blocks, primitive["indices"]).reshape(-1,3)
            for face in positions[indices]:
                keys = {(round(p[0],5),round(p[1],5),round(p[2],5)) for p in face}
                if keys <= allowed:
                    selected.append(face)
    if len(selected) != 64:
        raise ValueError(f"Expected 64 exported replacement-wall triangles, found {len(selected)}")
    edges = {}
    signed_volume = 0.0
    plane_counts = {}
    expectations = {
        (2,round(outside,5)):("outside +Z",2,1), (2,round(inside,5)):("inside -Z",2,-1),
        (0,round(west,5)):("west -X",0,-1), (0,round(east,5)):("east +X",0,1),
        (1,round(bottom,5)):("bottom -Y",1,-1), (1,round(top,5)):("top +Y",1,1),
        (0,round(hw,5)):("opening west +X",0,1), (0,round(he,5)):("opening east -X",0,-1),
        (1,round(hb,5)):("opening sill +Y",1,1), (1,round(ht,5)):("opening head -Y",1,-1),
    }
    for triangle in selected:
        normal = np.cross(triangle[1]-triangle[0], triangle[2]-triangle[0])
        signed_volume += float(np.dot(triangle[0], np.cross(triangle[1],triangle[2]))/6.0)
        constant = [(axis,round(float(triangle[0,axis]),5)) for axis in range(3)
                    if np.allclose(triangle[:,axis],triangle[0,axis],atol=1e-5,rtol=0)]
        if len(constant) != 1 or constant[0] not in expectations:
            raise ValueError(f"Unclassified replacement-wall triangle plane: {constant}")
        label,axis,sign = expectations[constant[0]]
        if sign*normal[axis] <= 1e-8:
            raise ValueError(f"Inward replacement-wall triangle on {label}: {normal.tolist()}")
        plane_counts[label] = plane_counts.get(label,0)+1
        keys = [tuple(round(float(v),5) for v in point) for point in triangle]
        for a,b in zip(keys,keys[1:]+keys[:1]):
            undirected = tuple(sorted((a,b)))
            direction = 1 if (a,b) == undirected else -1
            edges.setdefault(undirected,[]).append(direction)
    bad = [edge for edge,directions in edges.items() if sorted(directions) != [-1,1]]
    if bad or signed_volume <= 0:
        raise ValueError(f"Replacement wall is not closed/outward: edges={len(bad)}, volume={signed_volume}")
    expected_counts = {"outside +Z":16,"inside -Z":16,"west -X":6,"east +X":6,
        "bottom -Y":6,"top +Y":6,"opening west +X":2,"opening east -X":2,
        "opening sill +Y":2,"opening head -Y":2}
    if plane_counts != expected_counts:
        raise ValueError(f"Unexpected replacement-wall plane counts: {plane_counts}")
    return dict(triangles=64, uniqueEdges=len(edges), opposingDirectedEdges=True,
                signedVolumeCubicMetres=signed_volume, outwardPlaneTriangles=plane_counts)


def audit_exported_components(path):
    """Require every separately exported authored object to be closed and outward."""
    doc, blocks = town["read_glb"](path)
    objects, material_totals = [], {}
    for mesh in doc["meshes"]:
        edges, volume, triangles, materials = {}, 0.0, 0, set()
        for primitive in mesh["primitives"]:
            material = doc["materials"][primitive["material"]]["name"]
            materials.add(material)
            positions = town["read_accessor"](doc, blocks, primitive["attributes"]["POSITION"]).astype(np.float64)
            indices = town["read_accessor"](doc, blocks, primitive["indices"]).reshape(-1,3)
            for face in indices:
                tri = positions[face]
                volume += float(np.dot(tri[0],np.cross(tri[1],tri[2]))/6.0)
                triangles += 1
                keys = [tuple(round(float(value),5) for value in point) for point in tri]
                for a,b in zip(keys,keys[1:]+keys[:1]):
                    edge = tuple(sorted((a,b)))
                    edges.setdefault(edge,[]).append(1 if (a,b) == edge else -1)
        bad = sum(sorted(directions) != [-1,1] for directions in edges.values())
        if bad or volume <= 1e-9:
            raise ValueError(f"Exported object {mesh.get('name')} is open/inward: faces={triangles}, edges={bad}, volume={volume}")
        objects.append(dict(name=mesh.get("name",""), triangles=triangles, signedVolumeCubicMetres=volume))
        for material in materials:
            material_totals.setdefault(material,dict(objects=0,triangles=0,signedVolumeCubicMetres=0.0))
            material_totals[material]["objects"] += 1
            material_totals[material]["triangles"] += triangles
            material_totals[material]["signedVolumeCubicMetres"] += volume
    return dict(objectsChecked=len(objects), allClosedOutward=True,
                triangles=sum(row["triangles"] for row in objects),
                minimumObjectVolume=min(row["signedVolumeCubicMetres"] for row in objects),
                materialSummary=material_totals)


def material_signed_volumes(path):
    doc, blocks = town["read_glb"](path)
    result = {}
    for mesh in doc["meshes"]:
        for primitive in mesh["primitives"]:
            material = doc["materials"][primitive["material"]]["name"]
            p = town["read_accessor"](doc, blocks, primitive["attributes"]["POSITION"]).astype(np.float64)
            i = town["read_accessor"](doc, blocks, primitive["indices"]).reshape(-1,3)
            tri = p[i]
            volume = float(np.einsum("ij,ij->i",tri[:,0],np.cross(tri[:,1],tri[:,2])).sum()/6.0)
            result[material] = result.get(material,0.0)+volume
    return result


def audit_material_volume_change(parent, candidate):
    before, after = material_signed_volumes(parent), material_signed_volumes(candidate)
    rows = {name:dict(beforeCubicMetres=before.get(name,0.0), afterCubicMetres=after.get(name,0.0),
                      deltaCubicMetres=after.get(name,0.0)-before.get(name,0.0))
            for name in sorted(set(before)|set(after))}
    linen = rows["HordePrivyLinen"]
    # The closed runner is tiny; the same row also carries the broad, thin
    # limewash volumes on the facade, so a few positive cubic metres is expected.
    if not (0 < linen["deltaCubicMetres"] < 10.0 and linen["afterCubicMetres"] > 0):
        raise ValueError(f"Closed linen runner has implausible material volume: {linen}")
    if any(not math.isfinite(value) for row in rows.values() for value in row.values()):
        raise ValueError(f"Non-finite material signed volume: {rows}")
    return rows


def main(root, previous, output):
    survey_path = root / "assets/models/world/source/bellwether-tavern-v1/authoring-receipt.json"
    shell_path = root / "assets/models/world/source/bellwether-shell-v4/authoring-receipt.json"
    digest = town["sha"]
    if (output.exists() or digest(previous) != PARENT or digest(survey_path) != SURVEY or
            digest(shell_path) != SHELL_SURVEY):
        raise ValueError("Supply the pinned current town, tavern survey and an unused output directory")
    survey = json.loads(survey_path.read_bytes())
    tavern = next(row for row in json.loads(shell_path.read_bytes())["buildings"] if row["id"] == "B01")
    output.mkdir(parents=True)
    trimmed = output / "town-with-open-east-bay.glb"
    removed, wall = remove_south_east_wall(previous, trimmed, tavern)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    terrain = root / town["TERRAIN"]
    if digest(terrain) != town["TERRAIN_HASH"]:
        raise ValueError("Use the pinned Bellwether terrain for the east-window grade witness")
    ground = town["terrain_probe"](terrain)
    grade = [[x,ground(x,119.45)] for x in (90.40,91.0,92.25,93.5,94.10)]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    parts, layout = build_front(survey, wall)
    sill = layout["eastTaproomWindow"]["bottom"]
    sill_clearance = sill-max(y for _,y in grade)
    if sill_clearance < 3.5:
        raise ValueError("East taproom window no longer stands safely above the delivery-yard grade")
    layout["eastTaproomWindow"].update(outsideGrade=grade, minimumSillAboveGrade=sill_clearance,
        use="elevated light/air window over an interior work/dining table; not outside service")
    master = output / "bellwether-tavern-frontage-v1.blend"
    bpy.ops.wm.save_as_mainfile(filepath=str(master), compress=True)
    bpy.ops.object.select_all(action="DESELECT")
    for part in parts:
        part.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    audit_objects = output / "bellwether-tavern-frontage-v1.objects.audit.glb"
    bpy.ops.export_scene.gltf(filepath=str(audit_objects), export_format="GLB", use_selection=True,
                              export_apply=True, export_tangents=True, export_normals=True,
                              export_animations=False)
    component_audit = audit_exported_components(audit_objects)
    geometry["join_parts"](parts, "BellwetherTavernSouthWindows")
    patch = output / "bellwether-tavern-frontage-v1.glb"
    bpy.ops.export_scene.gltf(filepath=str(patch), export_format="GLB", use_selection=True,
                              export_apply=True, export_tangents=True, export_normals=True,
                              export_animations=False)
    opening = tuple(layout["eastTaproomWindow"][key] for key in ("west","east","bottom","top"))
    wall_audit = audit_exported_wall(patch, wall, opening)
    runtime = output / previous.name
    added, vertices, primitives = town["join_town"](trimmed, patch, runtime)
    net = added-removed
    if not 0 < net < 3500 or primitives != 7:
        raise ValueError(f"Unexpected south-window package: {removed} removed, {added} added, {primitives} primitives")
    sight, solids, door_sight = through_sight(runtime, layout)
    doc, _ = town["read_glb"](runtime)
    indices = sum(doc["accessors"][p["indices"]]["count"] for mesh in doc["meshes"]
                  for p in mesh["primitives"])
    manifest = json.loads((previous.parent / "asset.manifest.json").read_bytes())
    manifest["budgets"].update(maxVertices=vertices, maxIndices=indices)
    manifest["lods"][0]["maxTriangles"] = indices//3
    town["save_json"](output / "asset.manifest.json", manifest)
    town["save_json"](output / "layout.json", layout)
    audit = audit_combined_mesh(runtime)
    material_volumes = audit_material_volume_change(previous, runtime)
    lamp_flame = layout["oilLamp"]["flame"]
    lamp_light = layout["oilLamp"]["light"]
    def vector(values):
        return ", ".join(f"{value:.7f}f" for value in values)
    header = output / "geometry.generated.h"
    header.write_text(
        "#pragma once\n#include <array>\n#include <cstddef>\n\n"
        "// Generated by tools/author-bellwether-tavern-front.py. Engine metres.\n"
        "namespace horde::gameplay::bellwether {\n"
        f"inline constexpr std::size_t kTavernFrontageSolidTriangles={net};\n"
        f"inline constexpr std::array<float,3> kTavernWindowLampFlame{{{{{vector(lamp_flame)}}}}};\n"
        f"inline constexpr std::array<float,3> kTavernWindowLampLight{{{{{vector(lamp_light)}}}}};\n"
        "}\n", encoding="utf-8", newline="\n")
    readme = output / "README.md"
    readme.write_text(
        "# Bellwether tavern frontage v1\n\n"
        "The original glazed B01 south-wall bay stays in place, with paired-casement dressing and a "
        "mapped interior oil-cup wick. A second, wider unglazed bay opens toward the delivery yard "
        "above an inside taproom work/dining table. Closed limewashed upper-facade panels, exposed oak "
        "uprights, tie beams and braces make the street face legible without another active light. "
        "The separately loaded dielectric pane and original masonry aperture are unchanged. Existing "
        "roofline verge, collar and king-post woodwork is retained instead of adding a false gable vent.\n\n"
        "The pinned parent is the full town GLB from commit `854f405e`, with that GLB's adjacent "
        "`asset.manifest.json`; its exact hash is recorded in `authoring-receipt.json`. With caller-set "
        "paths, regenerate into an unused output directory using Blender 5.2:\n\n"
        "```powershell\n"
        "blender --background --factory-startup --python-exit-code 1 --python tools/author-bellwether-tavern-front.py -- . $parentTownGlb $outDirectory\n"
        "```\n",
        encoding="utf-8", newline="\n")
    outputs = (master, runtime, output/"asset.manifest.json", output/"layout.json", header, readme)
    town["save_json"](output / "authoring-receipt.json", dict(
        feature="B01 paired casement and open east taproom work window", originalTownSha256=PARENT,
        parentCommit="854f405e", generatedIntermediate={patch.name:digest(patch),
            audit_objects.name:digest(audit_objects)},
        tavernSurveySha256=SURVEY, shellSurveySha256=SHELL_SURVEY,
        runtimeTownSha256=digest(runtime), removedSolidTriangles=removed,
        addedSolidTriangles=added, netSolidTriangles=net,
        townVertices=vertices, townTriangles=indices//3, townPrimitives=primitives,
        throughSight=sight, solidRayWitnesses=solids, doorClearRays=door_sight,
        replacementWallAudit=wall_audit,
        exportedComponentAudit=component_audit, materialSignedVolumeChange=material_volumes,
        combinedMeshAudit=audit,
        normals="Recalculated manifold wall normals plus Blender 5.2 export normals and tangents",
        recipeSha256=digest(RECIPE), blender=bpy.app.version_string,
        files={path.name:digest(path) for path in outputs}))
    print(f"B01 south frontage removes {removed}, adds {added}, net {net}; town {indices//3}. Sight {sight}; solids {solids}; door {door_sight}")


if __name__ == "__main__":
    main(*(Path(arg).resolve() for arg in sys.argv[sys.argv.index("--")+1:]))

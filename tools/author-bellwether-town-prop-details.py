"""Rebuild close Bellwether well and market props with render-only detail.

The pinned town keeps its material/primitive layout. Replaced coarse prop faces
are copied into a small support-only GLB, while the authored replacements are
appended after the original material tails. Blender 5.2:
  --python tools/author-bellwether-town-prop-details.py -- ROOT PARENT_TOWN NEW_OUTPUT
"""
import json
import math
from pathlib import Path
import runpy
import sys

import bpy
import numpy as np
from mathutils import Vector


HERE = Path(__file__).resolve()
SOURCE = Path("assets/models/world/source/bellwether-town-prop-details-v1")
TOWN = Path("assets/models/world/runtime/bellwether-tavern-v1")
PARENT_SHA = "1248c440855a7c35c96ce27278abdb1197007954464b66771d8a96dae3d6800d"
work = runpy.run_path(str(HERE.with_name("author-bellwether-mill-works.py")))
geometry = runpy.run_path(str(HERE.with_name("author-bellwether-mill-crossing.py")))
market = runpy.run_path(str(HERE.with_name("author-bellwether-market-stalls.py")))
villageLife = runpy.run_path(str(HERE.with_name("author-bellwether-village-life.py")))


BOXES = {
    "well-lid": (77.45, 79.15, -10.68, -10.42, 125.4, 127.0),
    "well-bucket": (78.18, 78.65, -10.52, -9.94, 126.0, 126.65),
    "water-bench-and-wares": (76.6, 79.2, -11.8, -9.95, 127.0, 129.25),
    "market-pitches": (69.15, 77.9, -12.55, -9.1, 135.3, 138.1),
}
MATERIALS_BY_REGION = {
    "well-lid": {"HordeTavernTimber", "HordeHearthChar"},
    "well-bucket": {"HordeTavernTimber", "HordeHearthChar"},
    "water-bench-and-wares": {"HordeTavernTimber", "HordeTownRoofClay", "HordeHearthChar"},
    "market-pitches": {"HordeTavernTimber", "HordeTownRoofClay", "HordeHearthChar", "HordePrivyLinen"},
}
LAMP_KEEP_OUT = (73.2, 73.7, 135.79, 136.29)


def material(name, colour, roughness):
    return bpy.data.materials.get(name) or work["material"](name, colour, roughness)


def box(name, cx, cz, width, depth, bottom, top, finish, bevel=0.0):
    return work["block"](name, cx-width/2, cx+width/2, cz-depth/2, cz+depth/2,
                          bottom, top, finish, bevel)


def beam(name, start, end, width, depth, finish):
    return market["beam"](name, start, end, width, depth, finish)


def turned(name, centre, profile, sides, finish):
    obj = market["turned"](name, centre, profile, sides, finish)
    side_faces = max(0,(len(profile)-1)*sides)
    for polygon in obj.data.polygons:
        polygon.use_smooth = polygon.index < side_faces
    obj.data.set_sharp_from_angle(angle=math.radians(35.0))
    return obj


def pot(name, x, base_y, z, scale, finish, sides=14):
    """A hollow vessel with a rolled lip, foot and a thick, readable mouth."""
    profile = ((0.00, .105), (.06, .158), (.22, .242), (.42, .228),
               (.57, .176), (.67, .134), (.72, .145), (.735, .160),
               (.735, .125), (.65, .112), (.48, .160), (.26, .200),
               (.08, .130))
    scaled = tuple((height*scale, radius*scale) for height, radius in profile)
    return turned(name, (x, base_y, z), scaled, sides, finish)


def bowl(name, x, base_y, z, finish):
    """A wide, genuinely shallow open bowl with a rolled, thick lip."""
    profile = ((0.00,.12),(.035,.18),(.08,.28),(.15,.39),(.23,.43),(.28,.44),
               (.30,.44),(.30,.405),(.25,.385),(.18,.32),(.10,.23),(.045,.12))
    return turned(name,(x,base_y,z),profile,18,finish)


def author_well_props(root, ground, timber, clay, iron):
    parts = []
    cx, cz = 78.3, 126.2
    floor = ground(cx, cz)

    # Eight fitted, individually edged boards replace the plain dark cover.
    half = .707
    for index in range(8):
        z0 = -half + index*(2*half/8)
        z1 = z0 + 2*half/8 - .008
        xh = math.sqrt(max(.0, .77**2-max(abs(z0), abs(z1))**2))
        parts.append(box(f"Well cover | fitted oak board {index+1}", cx, cz+(z0+z1)/2,
                         2*xh, z1-z0, floor+.932, floor+1.006, timber, .009))
    for side in (-1, 1):
        parts.append(box(f"Well cover | wrought strap {side}", cx+side*.52, cz,
                         .055, .86, floor+1.006, floor+1.028, iron, .008))
        for zoff in (-.31, .31):
            # Small square heads sit within each iron strap, away from the seam.
            parts.append(box(f"Well cover | strap rivet {side}/{zoff}", cx+side*.52, cz+zoff,
                             .032, .032, floor+1.028, floor+1.038, iron, .006))

    # A coopered tapered pail preserves the old hanging envelope and centre.
    bx, bz = cx+.105, cz+.105
    profiles = ((1.096, .132), (1.12, .146), (1.20, .160), (1.31, .187),
                (1.353, .198), (1.38, .202), (1.38, .171), (1.345, .164),
                (1.23, .132), (1.125, .102))
    parts.append(turned("Well bucket | hollow coopered stave shell", (bx, floor, bz), profiles, 16, timber))
    for i in range(12):
        angle = math.tau*i/12
        dx, dz = math.cos(angle), math.sin(angle)
        # Narrow exterior stave seams follow the taper and stay within the old silhouette.
        parts.append(beam(f"Well bucket | stave seam {i+1}",
             (bx+dx*.143, floor+1.15, bz+dz*.143),
             (bx+dx*.192, floor+1.345, bz+dz*.192), .007, .007, iron))
    for level, radius in ((1.135, .151), (1.308, .192)):
        parts.append(turned(f"Well bucket | forged hoop {level}", (bx, floor+level, bz),
               ((0, radius), (.026, radius+.006)), 16, iron))
    for side in (-1, 1):
        parts.append(beam(f"Well bucket | handle ear {side}",
             (bx+side*.161, floor+1.326, bz), (bx+side*.161, floor+1.423, bz), .024, .024, iron)
        )
    parts.append(beam("Well bucket | oak bail", (bx-.161, floor+1.414, bz),
         (bx+.161, floor+1.414, bz), .026, .026, timber))

    # Water-side trestle table replaces the square slab with visible joinery.
    tx, tz = 77.75, 128.15
    table_floor = ground(tx, tz)
    top_y = table_floor + .865
    for side_x in (-1, 1):
        for side_z in (-1, 1):
            px, pz = tx+side_x*.735, tz+side_z*.302
            parts.append(box(f"Water table | splayed foot {side_x}/{side_z}", px, pz,
                             .16, .14, table_floor+.035, table_floor+.16, timber, .018))
            parts.append(beam(f"Water table | splayed trestle {side_x}/{side_z}",
                 (px+side_x*.025, table_floor+.12, pz),
                 (tx+side_x*.64, top_y-.10, pz), .085, .085, timber))
    for side_z in (-1, 1):
        parts.append(box(f"Water table | end apron {side_z}", tx, tz+side_z*.30,
                         1.54, .07, table_floor+.62, table_floor+.79, timber, .012))
    parts.append(box("Water table | lower tying stretcher", tx, tz,
                     1.42, .08, table_floor+.40, table_floor+.49, timber, .012))
    for plank in range(6):
        z = tz-.345+plank*.138
        parts.append(box(f"Water table | split oak top board {plank+1}", tx, z,
                         1.76, .126, top_y-.072, top_y, timber, .008))
    for zoff in (-.24, .24):
        for xoff in (-.62, .62):
            parts.append(box(f"Water table | pegged oak pin {xoff}/{zoff}", tx+xoff, tz+zoff,
                             .022, .022, top_y+.001, top_y+.008, iron, .004))

    parts.append(pot("Water table | turned sealed jar", tx+.48, top_y, tz-.01, 1.00, clay, 16))
    parts.append(bowl("Water table | shallow drinking bowl",tx-.42,top_y,tz+.045,clay))
    # Two integral clay handles rise from the vessel shoulder and join its
    # neck. The loop stays inside the previous table footprint.
    handle_xz = ((.19,.46),(.28,.48),(.31,.57),(.24,.66),(.13,.68))
    for side in (-1,1):
        handle_points=[(tx+.48+side*xoff,top_y+yoff,tz-.01) for xoff,yoff in handle_xz]
        for segment,(a,b) in enumerate(zip(handle_points,handle_points[1:])):
            parts.append(beam(f"Water table | jar handle {side}/{segment+1}",a,b,.044,.044,clay))
    return parts


def author_market_props(root, ground, timber, clay, iron, linen, stone):
    parts = []
    for stall in market["LAYOUT"]["stalls"]:
        x, z = stall["centre"]
        floor = ground(x, z)
        parts.extend(market["awning"](stall, floor, linen, clay, timber, iron))

        # The reusable awning recipe owns fabric, braces and ropes. Replaced
        # pitch uprights are rebuilt here and meet terrain at all four corners.
        post_half = stall["width"]*.49-.05
        front_mid = (stall["frontWest"]+stall["frontEast"])*.5
        rear_post_z = z+.74
        for side, px in (("left",x-post_half),("right",x+post_half)):
            for end, post_z, head in (("front",front_mid,2.28),("rear",rear_post_z,1.96)):
                parts.append(box(f"{stall['id']} {end} load-bearing oak post {side}",px,post_z,
                    .122,.122,ground(px,post_z)-.08,floor+head,timber,.012))

        # Six narrow top boards, a pegged apron and four braced legs replace
        # the one-piece counter; the public approach remains open below it.
        for index in range(6):
            board_z = z-.52+index*.176
            parts.append(box(f"{stall['id']} counter | oak board {index+1}", x, board_z,
                             stall["width"]*.82, .166, floor+.793, floor+.875, timber, .008))
        for side_x in (-1, 1):
            for side_z in (-1, 1):
                px, pz = x+side_x*(stall["width"]*.35), z-.24+side_z*.26
                parts.append(box(f"{stall['id']} counter | turned leg {side_x}/{side_z}", px, pz,
                                 .09, .09, ground(px,pz)-.08, floor+.80, timber, .012))
        for side in (-1, 1):
            parts.append(box(f"{stall['id']} counter | carved end apron {side}",
                             x+side*(stall["width"]*.34), z-.24,
                             .07, .60, floor+.59, floor+.78, timber, .012))

        if stall["id"] == "vegetable":
            tray_x, tray_z = x-.61, z-.31
            y = floor+.875
            parts.append(box("Vegetable pitch | open display tray base", tray_x, tray_z,
                             .73, .46, y, y+.035, timber, .007))
            for side in (-1, 1):
                parts.append(box(f"Vegetable pitch | tray side {side}", tray_x,
                                 tray_z+side*.215, .74, .036, y+.03, y+.13, timber, .006))
            for index, offset in enumerate((-.24, -.08, .08, .24)):
                root_y = y+.035
                profile = ((0,.055),(.07,.098),(.17,.085),(.23,.028))
                parts.append(turned(f"Vegetable pitch | washed russet root {index+1}",
                       (tray_x+offset, root_y, tray_z), profile, 10, clay))
            # Openwork basket and tied flax bolts give the second stall a
            # readable, distinct merchant silhouette.
            parts.append(box("Supply pitch | flax bolt shelf", x+.34, z-.24,
                             .76, .38, floor+.88, floor+.925, timber, .007))
            for tier, yoff in enumerate((0,.34)):
                for side in (-1, 1):
                    parts.append(box(f"Supply pitch | linen roll {tier+1}/{side}",
                                     x+.34+side*.18, z-.24, .26, .25,
                    floor+.925+yoff, floor+1.095+yoff, linen, .022))
        else:
            # A rear sail hangs from the travelling pitch with a broken hem
            # and restrained folds; it remains clear of the public aisle.
            wind_x, wind_z = 76.15, 136.95
            wind_y = ground(wind_x, wind_z)
            top = [(wind_x-1.00+i*.48,
                    wind_y+2.05-.07*math.sin(i*math.pi/3), wind_z+.52) for i in range(4)]
            bottom = [(px+.025*i, py-(1.22-.46*(i==3)), pz+.07+.055*(i%2))
                      for i,(px,py,pz) in enumerate(top)]
            parts.append(villageLife["drape"]("Supply stall flax windbreak", top, bottom, linen))

            # A shallow pottery board with three differently profiled wares.
            parts.append(box("Supply pitch | pottery board", x-.28, z-.30,
                             .98, .45, floor+.88, floor+.925, timber, .008))
            for index, (offset, scale) in enumerate(((-.58,.76),(-.23,1.0),(.20,.69),(.52,.86))):
                parts.append(pot(f"Supply pitch | russet storage jar {index+1}",
                    x-.28+offset, floor+.925, z-.29, scale, clay, 12))
                # A small fitted stopper catches the rim and does not widen the jar.
                parts.append(box(f"Supply pitch | jar stopper {index+1}",
                                 x-.28+offset, z-.29, .105*scale, .105*scale,
                                 floor+.925+.72*scale, floor+.925+.77*scale, timber, .012))
            for side in (-1, 1):
                parts.append(box(f"Supply pitch | wicker basket rib {side}", x+.53,
                                 z-.28+side*.13, .30, .024, floor+.93, floor+1.12, clay, .009))

    return parts


def accessor(doc, blocks, index):
    record = doc["accessors"][index]
    view = doc["bufferViews"][record["bufferView"]]
    if "byteStride" in view or record.get("byteOffset", 0):
        raise ValueError("Town-prop split requires tightly packed accessors")
    dtype = {5121: np.uint8, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}[record["componentType"]]
    width = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}[record["type"]]
    return np.frombuffer(blocks[record["bufferView"]], dtype=dtype,
                         count=record["count"]*width).reshape(record["count"], width)


def split_coarse_props(root, parent, filtered, proxy_parts):
    doc, blocks = work["read_glb"](parent)
    selected_by_material = {}
    kept_by_material = {}
    original_by_material = {}
    material_names = [m["name"] for m in doc["materials"]]
    solid_node = next(n for n in doc["nodes"] if n["name"] == "BellwetherSolid")
    for primitive in doc["meshes"][solid_node["mesh"]]["primitives"]:
        mat = material_names[primitive["material"]]
        if mat not in {m for group in MATERIALS_BY_REGION.values() for m in group}:
            continue
        positions = accessor(doc, blocks, primitive["attributes"]["POSITION"])
        indices = accessor(doc, blocks, primitive["indices"]).reshape(-1,3)
        original_by_material[mat] = int(len(indices))
        triangles = positions[indices]
        selected = np.zeros(len(indices), dtype=bool)
        for region, bounds in BOXES.items():
            if mat not in MATERIALS_BY_REGION[region]:
                continue
            x0,x1,y0,y1,z0,z1 = bounds
            inside = np.all((triangles[:,:,0]>=x0)&(triangles[:,:,0]<=x1)&
                            (triangles[:,:,1]>=y0)&(triangles[:,:,1]<=y1)&
                            (triangles[:,:,2]>=z0)&(triangles[:,:,2]<=z1), axis=1)
            if region == "market-pitches":
                lx0,lx1,lz0,lz1 = LAMP_KEEP_OUT
                inside &= ~np.all((triangles[:,:,0]>=lx0)&(triangles[:,:,0]<=lx1)&
                                  (triangles[:,:,2]>=lz0)&(triangles[:,:,2]<=lz1), axis=1)
            selected |= inside
        removed = triangles[selected]
        if len(removed):
            selected_by_material.setdefault(mat, []).extend(removed.tolist())
            kept_by_material[mat] = int(len(indices)-selected.sum())
            work["write_accessor"](doc, blocks, primitive["indices"],
                                   indices[~selected].astype(indices.dtype).reshape(-1))
    if set(selected_by_material) != {"HordeTownRoofClay", "HordeTavernTimber", "HordeHearthChar", "HordePrivyLinen"}:
        raise ValueError(f"Unexpected target material coverage: {sorted(selected_by_material)}")
    if len(selected_by_material["HordeHearthChar"]) != 428:
        raise ValueError("Expected 428 support-only iron triangles, including the 72 original water-table pail faces")
    # Recreate a contact-only mesh from the exact removed source triangles.
    by_name = {m.name: m for m in bpy.data.materials}
    for mat, values in selected_by_material.items():
        tris = np.asarray(values, dtype=np.float32)
        points = tris.reshape(-1,3).tolist()
        faces = [tuple(range(i*3,(i+1)*3)) for i in range(len(tris))]
        proxy_parts.append(geometry["mesh"]("Contact proxy | "+mat, points, faces, by_name[mat]))
    work["save_glb"](filtered, doc, blocks)
    return {mat: len(tris) for mat,tris in selected_by_material.items()}, kept_by_material, original_by_material


def main(root, parent, output):
    root, parent, output = map(Path.resolve, (root, parent, output))
    layout_path = root/SOURCE/"layout.json"
    layout = json.loads(layout_path.read_text(encoding="utf-8"))
    if output.exists() or work["sha"](parent) != PARENT_SHA:
        raise ValueError("Use the exact 1.8 candidate town and a fresh output directory")
    bpy.ops.wm.read_factory_settings(use_empty=True)
    ground = work["terrain_probe"](root/"assets/models/world/runtime/chapter-terrain-v1/chapter-terrain-lod0.runtime.glb")
    bpy.data.orphans_purge(do_recursive=True)
    timber = material("HordeTavernTimber", (.25,.115,.065), .84)
    clay = material("HordeTownRoofClay", (.30,.12,.065), .92)
    iron = material("HordeHearthChar", (.065,.047,.033), .88)
    linen = material("HordePrivyLinen", (.82,.74,.58), .94)
    stone = material("HordeTownStone", (.30,.27,.23), .90)
    detail_parts = author_well_props(root, ground, timber, clay, iron)
    detail_parts.extend(author_market_props(root, ground, timber, clay, iron, linen, stone))
    if not detail_parts or any(not isinstance(part, bpy.types.Object) or part.type != "MESH" or
                               part.name not in bpy.context.scene.objects for part in detail_parts):
        raise ValueError("Every authored support and display mesh must be inventoried for the selected export")

    output.mkdir(parents=True)
    master = output/"town-prop-details.blend"
    bpy.ops.wm.save_as_mainfile(filepath=str(master), compress=True)
    geometry["join_parts"](detail_parts, "BellwetherVisualOnly")
    detail_patch = output/"town-prop-details.glb"
    bpy.ops.export_scene.gltf(filepath=str(detail_patch), export_format="GLB", use_selection=True,
                              export_apply=True, export_normals=True, export_tangents=True,
                              export_animations=False)

    # The first terrain probe above consumes only the source terrain. Clear it
    # before rebuilding the separated support/render input from the pinned GLB.
    proxy_parts = []
    filtered_parent = output/"town-props-contact-split.glb"
    proxy_counts, kept_counts, original_counts = split_coarse_props(root, parent, filtered_parent, proxy_parts)
    geometry["join_parts"](proxy_parts, "BellwetherContactOnly")
    proxy = output/"town-prop-contact-proxies.glb"
    bpy.ops.export_scene.gltf(filepath=str(proxy), export_format="GLB", use_selection=True,
                              export_apply=True, export_normals=True, export_tangents=True,
                              export_animations=False)
    candidate = output/parent.name
    added, vertices, primitives = work["join_town"](filtered_parent, detail_patch, candidate)
    patch_triangle_count = sum(
        work["read_glb"](detail_patch)[0]["accessors"][p["indices"]]["count"]//3
        for m in work["read_glb"](detail_patch)[0]["meshes"] for p in m["primitives"])
    if added != patch_triangle_count:
        raise ValueError("The detail patch triangle count changed during town merge")

    doc, _ = work["read_glb"](candidate)
    indices = sum(doc["accessors"][p["indices"]]["count"]
                  for mesh in doc["meshes"] for p in mesh["primitives"])
    manifest = json.loads((parent.parent/"asset.manifest.json").read_bytes())
    manifest["budgets"].update(maxVertices=vertices, maxIndices=indices)
    manifest["lods"][0]["maxTriangles"] = indices//3
    work["save_json"](output/"asset.manifest.json", manifest)
    proxy_doc, _ = work["read_glb"](proxy)
    proxy_triangles = sum(proxy_doc["accessors"][p["indices"]]["count"]//3
                          for mesh in proxy_doc["meshes"] for p in mesh["primitives"])
    proxy_manifest = dict(manifest, asset="bellwether-town-prop-contact-proxies",
        budgets=dict(maxVertices=sum(proxy_doc["accessors"][p["attributes"]["POSITION"]]["count"]
                                     for mesh in proxy_doc["meshes"] for p in mesh["primitives"]),
                     maxIndices=proxy_triangles*3, maxPrimitives=4, maxMaterials=4,
                     maxTextureLayersPerKind=1),
        lods=[dict(name="lod0",maxTriangles=proxy_triangles)], distribution="runtime",
        licenceStatus="Original Horde-owned contact proxy copied from the pinned Bellwether town mesh")
    work["save_json"](output/"town-prop-contact-proxies.manifest.json", proxy_manifest)

    detail_doc, _ = work["read_glb"](detail_patch)
    per_material = {}
    for mesh in detail_doc["meshes"]:
        for primitive in mesh["primitives"]:
            name = detail_doc["materials"][primitive["material"]]["name"]
            per_material[name] = per_material.get(name,0)+detail_doc["accessors"][primitive["indices"]]["count"]//3
    header = output/"geometry.generated.h"
    rows = ",\n".join(f'    {{"{name}", {count}}}' for name,count in sorted(per_material.items()))
    contact_rows = ",\n".join(f'    {{"{name}", {count}}}' for name,count in sorted(proxy_counts.items()))
    original_rows = ",\n".join(f'    {{"{name}", {count}}}' for name,count in sorted(original_counts.items()))
    header.write_text("#pragma once\n#include <array>\n#include <cstddef>\n#include <string_view>\n\n"
        "namespace horde::gameplay::bellwether {\n"
        "struct BellwetherTownPropMaterialTriangleCount { std::string_view material; std::size_t triangles; };\n"
        f"inline constexpr std::size_t kBellwetherTownPropVisualOnlyTriangles={added};\n"
        f"inline constexpr std::size_t kBellwetherTownPropContactProxyTriangles={proxy_triangles};\n"
        f"inline constexpr std::array<BellwetherTownPropMaterialTriangleCount,{len(per_material)}> kBellwetherTownPropVisualOnlyMaterialSpans{{{{\n{rows}\n}}}};\n"
        f"inline constexpr std::array<BellwetherTownPropMaterialTriangleCount,{len(proxy_counts)}> kBellwetherTownPropContactProxyMaterialSpans{{{{\n{contact_rows}\n}}}};\n"
        f"inline constexpr std::array<BellwetherTownPropMaterialTriangleCount,{len(original_counts)}> kBellwetherTownPropOriginalMaterialSpans{{{{\n{original_rows}\n}}}};\n"
        "} // namespace horde::gameplay::bellwether\n", encoding="utf-8", newline="\n")
    source_header = root/SOURCE/"geometry.generated.h"
    source_header.write_bytes(header.read_bytes())

    receipt = dict(feature=layout["feature"], parentTownSha256=PARENT_SHA,
        filteredParentTownSha256=work["sha"](filtered_parent), runtimeTownSha256=work["sha"](candidate),
        detailPatchSha256=work["sha"](detail_patch), contactProxySha256=work["sha"](proxy),
        layoutSha256=work["sha"](layout_path), recipeSha256=work["sha"](HERE),
        marketStallsRecipeSha256=work["sha"](HERE.with_name("author-bellwether-market-stalls.py")),
        blender=bpy.app.version_string, authoredMeshObjects=len(detail_parts),
        removedCoarseTriangles=sum(proxy_counts.values()),
        contactProxyTriangles=proxy_triangles, visualOnlyTriangles=added,
        removedTrianglesByMaterial=proxy_counts, visualOnlyTrianglesByMaterial=per_material,
        retainedSolidTrianglesByMaterial=kept_counts, renderedPrimitiveCount=primitives,
        townVertices=vertices, townTriangles=indices//3,
        unchangedContactShape="Every removed contact face is present in the proxy with its original world-space vertices and material; authored visual detail is excluded from support.",
        files={p.name:work["sha"](p) for p in (master,detail_patch,proxy,candidate,output/"asset.manifest.json",
              output/"town-prop-contact-proxies.manifest.json",header)})
    work["save_json"](output/"authoring-receipt.json", receipt)
    print(json.dumps({"town":str(candidate),"townSha256":receipt["runtimeTownSha256"],
        "contactProxy":str(proxy),"contactProxyTriangles":proxy_triangles,
        "visualOnlyTriangles":added,"visualOnlyTrianglesByMaterial":per_material},indent=2))


if __name__ == "__main__":
    arguments = [Path(value).resolve() for value in sys.argv[sys.argv.index("--")+1:]]
    if len(arguments) != 3:
        raise ValueError("Expected repository ROOT, exact parent town GLB, and a fresh output directory")
    main(*arguments)

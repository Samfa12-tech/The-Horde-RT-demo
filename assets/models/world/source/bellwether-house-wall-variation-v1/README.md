# B03 and B04 wall variation

Source-only wall treatment for the B04 provisions house and B03 garden house.
Three framed infill panels sit just outside their registered masonry walls.
The B04 panel fills only the solid central bay between its two windows. The two
B03 panels stay below the window sills and clear the east door and jambs. A
timber belt sits above the B03 openings. Each panel is backed by the existing
wall; the lower 0.68 m of masonry remains exposed as a plinth.

The provisions wall divides into three braced bays with exposed clay daub at
either side of a limewashed centre. The 112 solid triangles comprise 60 for
this shopfront, 20 per cottage panel and 12 for the upper belt. The four
material groups have 90 timber, 6 stone, 6 linen and 10 clay triangles. All four finishes come from the existing town.
The function `author(root, ground)` in `tools/author-bellwether-house-wall-variation.py`
returns closed Blender meshes in engine coordinates for integration. It pins
the surveyed shell and the existing frontage layout/master and validates each
panel against the registered apertures and door.

This is a small working layer, not a complete repaint of either house. It does
not modify source/runtime GLBs, openings, door geometry, sills, interior meshes,
ground surfaces, or shell metadata.

# Market and tavern delivery props

Source-only Blender module for crowd-facing Bellwether market goods and a
recognizable south-tavern delivery cart. It adds an open slatted produce crate,
a two-tier linen-goods display, and a three-metre handcart carrying one cask on
an oak cradle with one sack. Existing counters, awnings, stalls, lamp, paving,
door ramp and walking routes stay in their current owners.

`layout.json` records the engine-space placements and the provisional 950 solid
triangle ceiling. Blender 5.2 currently produces 772 triangles, comprising 296 market and
476 delivery. These are static obstruction faces in the ordinary world-solid
partition; the module adds no path-ground or walkable-support faces. The cart's
westmost bed edge is 2.71 m east of the south-ramp centreline, with its handles
pointing farther east into the yard. `tools/author-bellwether-market-work.py` exports no files by
itself: an integrating authoring recipe calls `author(root, ground)` in Blender
5.2 and receives the generated mesh objects in engine coordinates. The caller
owns joining, GLB export, asset pins, triangle accounting and visual captures.

All objects use the admitted `HordeTavernTimber`, `HordeTownRoofClay`,
`HordeHearthChar` and opaque `HordePrivyLinen` rows. No new texture, material
row or path-ground/walkable support face is introduced here.

# Bellwether house frontages

The [terrain survey](../../../../../docs/references/horde-1.7/d37f1638/docs/design/world/connected/02a-bellwether-terrain-1-8.webp) locates the two houses along the lower road, and the [use plan](../../../../../docs/references/horde-1.7/d37f1638/docs/design/world/connected/02b-bellwether-use-1-8.webp) distinguishes the garden household from the provisions house. The new work follows the existing building footprint and door plan.

The B04 provisions house has a high rain-shedding louvre and an open shutter
on its lookout-facing north wall. The east sorting window looks through the
masonry to the existing ledger table and oil lamp. These apertures cut both
faces of the wall and have deep stone reveals. On the B03 garden house, two
deep-set shuttered recesses flank the closed east door. A small rinse shelf
and two earthenware pots sit below the southern window beside the garden
approach. Its oil cup has an iron drip plate, a physical wick and a sloped
rain hood fastened to the corner pier. The generated coordinates place the
shared flame on the wick and its light clear of the rim and hood.

The same opaque triangles supply rendered and physical contact. All parts
reuse the town's existing stone, timber, clay and iron finishes. The runtime
adds 1,060 solid faces to the six existing primitives. The door approaches,
walkable meshes and save coordinates retain their original geometry.

`layout.json` locates the windows in world metres and `house-frontages.blend`
contains the named editable walls, shutters and shelf objects. Blender 5.2 can
re-export from the original pinned town and manifest at commit `2338e7a3`.
The [receipt](authoring-receipt.json) records the precise parents, source and
runtime hashes.

```powershell
blender --background --factory-startup --python-exit-code 1 `
  --python tools/author-bellwether-house-frontages.py -- $repo $parentTown $newOutput
```

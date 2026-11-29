# Bellwether route joins

`layout.json` records path centre lines and half widths in engine X/Z metres.
The arrival follows the surveyed road from the lookout, through the old fence
opening and rock cutting, to the lower-road fork. The forest's existing dirt
trail carries the original lookout save mark and meets the tapered stone path
about a metre farther down the road. In the village, rounded bends,
closer spacing along the irregular verges and interleaved junctions retain the
approaches to existing doors, yards and the tavern ramp. The market passage
leads between the pitches and through a gap in both courses of the rear wall
to the store lane. The other wall stones keep their original collision.

The recipe replaces the identified path faces and five wall stones in the
pinned town, keeping the original terrain and town stone finish. The new
faces sit 19 mm above the underlying grade. The same mesh is used for ray
tracing and foot support. It reuses the existing material and primitive slots.

Regenerate in Blender 5.2 with the town and manifest pinned in the
[receipt](authoring-receipt.json), available from commit `ee887aa2` in the
runtime town folder. Supply a separate input directory and a new output folder.

```powershell
blender --background --factory-startup --python-exit-code 1 `
  --python tools/author-bellwether-route-joins.py -- $repo $parentTown $newOutput
```

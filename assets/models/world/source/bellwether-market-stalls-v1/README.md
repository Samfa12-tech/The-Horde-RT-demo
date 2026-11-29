# Bellwether market stalls

The vegetable seller and travelling supplier occupy the two pitches on the existing market apron. The survey sets the position and grade. The editable Blender master contains the two awnings, their supports and the produce balance. The balance stands on the vegetable counter built in the original working-square pass. [Town survey](../../../../../docs/references/horde-1.7/d37f1638/docs/design/world/connected/02a-bellwether-terrain-1-8.webp) · [Original market layout](../bellwether-working-square-v1/layout.json)

The pale fabric uses the existing opaque linen finish. The russet trim uses the existing earthenware finish. The two canvas roofs replace the original rigid weather covers. Each awning is closed geometry with native collision and ray-traced shadows. Both stalls share the market oil lamp.

To regenerate, provide the original town GLB and its adjacent asset manifest from `e0eed966`. The recipe reads the terrain from the project and writes the merged town, editable master and provenance to a fresh output directory. [World layout](layout.json) · [Source hashes](authoring-receipt.json)

```powershell
blender --background --factory-startup --python-exit-code 1 `
  --python tools/author-bellwether-market-stalls.py -- $repo $parentTownGlb $newOutput
```

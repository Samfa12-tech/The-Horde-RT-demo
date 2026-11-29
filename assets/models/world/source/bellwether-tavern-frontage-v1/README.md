# Bellwether tavern frontage v1

The original glazed B01 south-wall bay stays in place, with paired-casement dressing and a mapped interior oil-cup wick. A second, wider unglazed bay opens toward the delivery yard above an inside taproom work/dining table. Closed limewashed upper-facade panels, exposed oak uprights, tie beams and braces make the street face legible without another active light. The separately loaded dielectric pane and original masonry aperture are unchanged. Existing roofline verge, collar and king-post woodwork is retained instead of adding a false gable vent.

The pinned parent is the full town GLB from commit `854f405e`, with that GLB's adjacent `asset.manifest.json`; its exact hash is recorded in `authoring-receipt.json`. With caller-set paths, regenerate into an unused output directory using Blender 5.2:

```powershell
blender --background --factory-startup --python-exit-code 1 --python tools/author-bellwether-tavern-front.py -- . $parentTownGlb $outDirectory
```

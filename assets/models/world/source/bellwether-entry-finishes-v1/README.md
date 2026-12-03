# Bellwether market canvas and tavern door surround

The [surface selection](layout.json) is the editable finish source. It assigns the travelling-supply canopy, alternating eave scallops and flax windbreak to the existing earth-toned opaque row. Four scallops retain their original linen. The west door return, door head and door-window pier share the existing masonry finish. Both assignments reuse the existing primitive and material inventory.

To regenerate, extract `asset.manifest.json` and `bellwether-tavern-v1.glb` from `assets/models/world/runtime/bellwether-tavern-v1` at commit `15457174` into a scratch directory. From the repository root, run Blender 5.2.0 LTS with the checked-in masters present. Supply a new output directory.

```powershell
blender --background --factory-startup --python-exit-code 1 `
    --python tools/author-bellwether-entry-finishes.py -- $PWD $pinnedTownDir $newOutputDir
```

The recipe verifies the baseline SHA-256, nearest-matches the selected master vertices within 25 μm, then checks the ordered triangle attribute and node-role inventory. Compare the output with the [authoring receipt](authoring-receipt.json) before staging the two files into `assets/models/world/runtime/bellwether-tavern-v1`.

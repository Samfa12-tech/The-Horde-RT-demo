# Bellwether market store

The north loading doorway is the opening the player photographed from the market. Its stone frame now opens onto the packing floor. The mapped east door serves the lower loading yard. A slope inside the building connects its original sill to the surveyed floor at −11.65 m. The rear window admits daylight over the packing bench. At night a clay oil cup lights the ledger and goods.

The recipe reuses the store's seven-board door, hooped casks and tied parcels, and the provisions house's pottery and burner. The stock sits on furniture with physical contact. The smaller pieces share the display mesh and its existing materials. The stove and serving furniture in the tavern are authored separately.

The adjacent receipt identifies the exact market parent GLB and manifest, surveyed sources and output. To reproduce it, run the market-prop recipe first, then pass the resulting town GLB to Blender with a fresh output directory.

```powershell
blender -b --factory-startup --python-exit-code 1 --python tools/author-bellwether-store-room.py -- . (Join-Path $marketOutput 'bellwether-tavern-v1.glb') $storeOutput
```

`store-room.blend` contains the editable joinery, shell and contents. The floor, physical structure and small stock each have a separate exported mesh. The runtime loads their merged town GLB alongside the existing market contact proxies.

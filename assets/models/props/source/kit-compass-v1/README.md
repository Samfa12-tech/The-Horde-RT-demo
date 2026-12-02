# Portable spherical compass v1

Original 1:1 metre-scale Blender/GLB authoring package for a passive compass HUD and later physical item. `CompassCage` is stationary; `CompassBall_Rotatable` turns about local `+Y`. Local/world north is `-Z`, which is also the fixed player-facing/index direction at rest. Quarter turns are N=0, E=+90, S=+180, W=+270 degrees. The forward index therefore receives a different large symbol and silhouette at every cardinal heading. No glass or transparent material is used. Geometry is authored directly in engine-style `+Y`-up coordinates and exported with `export_yup=False`; raw-accessor validation proves the top loop remains the positive-Y extreme and the vermilion N mark remains on negative Z.

Regenerate the source and GLB beside the recipe:

```powershell
blender --background --factory-startup --python-exit-code 1 --python author_portable_compass.py -- .
```

The proof renderer keeps camera, case and lighting fixed. Four headings at 56 px are the minimum HUD readability check; any frame count produces one full clockwise revolution suitable for atlas packing:

```powershell
blender --background --factory-startup --python-exit-code 1 --python render_compass_atlas.py -- portable-spherical-compass-v1.blend proofs-56 4 56
blender --background --factory-startup --python-exit-code 1 --python render_compass_atlas.py -- portable-spherical-compass-v1.blend atlas-32 32 128
```

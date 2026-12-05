# Bellwether House A interior layer

B03 House A is the named optional domestic interior beside the wash garden.
This layer opens the east household door inward, keeps both measured east
windows and every existing service anchor, and furnishes the room with a raised
bed, open cedar chest, reused House B sorting table and jars, stool, and shelf.
It reuses the town's existing stone, timber, clay, and iron materials. The old
exterior step and treads are replaced by a continuous terrain-fitted ramp; the
original `Household doorstep` ground triangles remain unchanged underneath it.
The service flame and light stay at their canonical anchors, with no new emitter
slot.

Blender 5.2 re-export (use a fresh output directory):

```powershell
$root = 'C:\Users\sam_s\Documents\the Horde RT Demo'
$parent = '<the Bellwether town GLB with SHA 00af0dfcc7b0dd2ffabcb35d79a16e9948adc0445b3df370c53280c478a329b3>'
$output = '<fresh output directory>'
blender --background --factory-startup --python-exit-code 1 `
  --python tools/author-bellwether-garden-interior.py -- $root $parent $output
```

The recipe writes a composed GLB and manifest, an editable `garden-interior.blend`,
separate structure/detail/floor layers, a generated geometry header, and an exact
parent/source receipt. The source blend and header here correspond to the pinned
parent above.

The layer removes 418 structural triangles and adds 262 (net −156 contacts). It
adds sixteen walkable triangles, two for the room floor, two for the doorway
threshold, and twelve for the ramp, level landing and sloped shoulders. The ramp runs from the existing doorstep
at x=46.22 to x=43.32, the threshold plane, with upward engine-space normals.
The receipt records ramp samples and the symmetric outside-to-room motor route.
Game-side forward/back validation must use the exact composed runtime build.

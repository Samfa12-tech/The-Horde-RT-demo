# Bellwether Church B02 interior

B02 uses the connected-map south entrance at engine X=76.3, Z=73.2. The source
stone doorway posts and lintel are rebuilt with transformed vertices/polygons
and moved from the original north facade to that entrance; the south wall is
cut around the frame. The old riser is replaced by a compact apron sampled from
the Garden apron town's existing `BellwetherWalkable` surface at six toe points
(x=74.9,75.1,75.65,76.3,76.95,77.7; z=75.0). Its narrow middle and tapered
shoulders stay off the graveyard road at z=75.35/75.39. A level landing spans
z=73.2..73.5 outside the foundation to support the capsule at the doorway. The
original keeper/daybook station and all four bell-tower apertures remain.

The nave has six benches beside a 2 m central aisle, a modest altar and cross,
and one visible votive. Pew contacts use compact eight-triangle patches; visible
seats, legs, cross and carvings append as render-only detail. The votive anchors
use the existing nearest-room emitter slot. No new material, service or light
slot is introduced.

Regenerate with Blender 5.2 from the repository root and use a fresh output
folder. The recipe requires the final Garden apron town with SHA
`d88c973e8f337ad6001bed95e3680b6150094f63a5b562156a7dca97fd6edead`:

The checked-in blend/header/receipt describe the V5 church layer. Its standalone
town GLB SHA-256 is `b705f4d46d84245ca4eb591f44cf9edab94fe4253fbc1b45f2dfcecc4ef4ffc`.
The parent composes this layer before the Smith and Mill interiors.

```powershell
$root = 'C:\Users\sam_s\Documents\the Horde RT Demo'
$parent = '<exact garden-apron bellwether-tavern-v1.glb>'
$output = '<fresh output folder>'
blender --background --factory-startup --python-exit-code 1 `
  --python tools/author-bellwether-church-interior.py -- $root $parent $output
```

The resulting GLB can be the next interior layer's parent. Physical triangles
are prepended ahead of the existing visual suffix, church detail is appended
after previous decorative suffixes, and fourteen HordeTownStone ground triangles
are appended without changing earlier walkable faces. The receipt records the
parent/source pins, per-material inventory, candle and keeper anchors, and
outside-to-nave return stations.

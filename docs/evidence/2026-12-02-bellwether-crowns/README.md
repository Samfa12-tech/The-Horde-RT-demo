# Bellwether middle-distance crowns

The same market camera shows fuller, connected silhouettes at the centre and
right skyline. Both captures used the same Bellwether runtime geometry except
for its two shared middle-detail forest masters.

![Matched market views with original and fuller pine and alder crowns](market-matched.jpg)

Both original images were 960×540 at 100% render scale and recorded successful
RT swapchain presentation on the NVIDIA GeForce RTX 5050 Laptop GPU. The
active Vulkan raygen was `diagnostic_high_generic_dielectric` with SHA-256
`10f1dab186de2eb14d1fb52bcece5c1dd166b8d48d7086f38d4a654de7876a00`.
Executable SHA-256 was
`32d8cb0b03de195e16bcd974b0fe0a7de384193125d2164223d883f40e456fde`.
This is a matched appearance check with short capture windows.

- Original RT PNG SHA-256 `8f6b3ff75390d82fc30dfa50c627bbad4fb83d1176d1e2d5451efca3633e2c2f`
- Revised RT PNG SHA-256 `57b7e9775a6a77cb64505e1907290da0e54e74c3b738cd1ee12c5bc813c07a57`

| Runtime master | Original SHA-256 | Revised SHA-256 | Revised bytes | Triangles / vertices |
| --- | --- | --- | ---: | ---: |
| Pine middle | `74b83325e9a80bdf2fcc8f7a413a08f430ee6e2f8965d0afeb4587f49742008f` | `5e20957014bbc18c9c4564bba9b9b73bf942c2030d2e8cf03fc06f95cbb3bde7` | 1,172,276 | 1,474 / 1,071 |
| Alder middle | `1d79ab1901272a0633f50f9da60eddabd7685d9b957e1a3dcc97175faaf8bba3` | `b68ce3437e473f2c4811090dc9326e0f099f7de77d038a2836c521e3d3f497ab` | 1,200,292 | 1,390 / 1,017 |

Blender 5.2 imported and previewed the original and revised meshes. GLB
inspection checked closed outward topology, finite geometry, normals, tangents,
UVs, opaque materials and embedded images. Trunk and root geometry and exact
root-tip sets were preserved. The runtime asset roster and original owned
masters are kept in the repository. The middle-detail masters are shared across
the forest. Placement, contact rules and material-family assignments remain
as authored. The altered canopy coverage may change GPU traversal cost.

Reproduce the pinned runtime bytes with
`python tools/admit-forest-surroundings.py --check`. Rebuild the source
comparison using Blender in background mode with
`--python assets/models/world/source/bellwether-woodland-v1/crown-v2.py -- <fresh-output-directory>`.

## 2 December verification

The original 1.6.2 asset-policy failure was stale exact-byte pins: the prior
`alder-middle.glb` SHA-256 was
`1d79ab1901272a0633f50f9da60eddabd7685d9b957e1a3dcc97175faaf8bba3`, while
the revised runtime file is `b68ce3437e473f2c4811090dc9326e0f099f7de77d038a2836c521e3d3f497ab`.
With the old specification, `Assert-Horde162Assets` rejects that first changed
forest entry as `1.6.2 runtime byte/hash mismatch:
models/world/runtime/forest-surroundings-v1/alder-middle.glb`. The pine middle
file and runtime roster also have new exact identities. The current policy pins
all three updated identities.

On the current checkout, `pwsh -NoProfile -File
tests/Horde162AssetPolicyTests.ps1` passed all 238 positive and negative
admission, staging and archive cases. `python
tools/admit-forest-surroundings.py --check` passed the fixed eight-file private
forest runtime identity, regenerating both revised masters from the preserved
owned woodland source. No release packaging, device action or asset rewrite was
performed during these checks.

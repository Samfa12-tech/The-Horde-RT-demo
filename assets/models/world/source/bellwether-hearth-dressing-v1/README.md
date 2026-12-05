# B01 hearth dressing candidate

This source layer gives the existing east-facing tavern firebox a segmented
stone arch, projecting mantel, iron fireback and hanging cooking pot. Five
split billets sit on the north shoulder of the hearth, outside the fire
envelope and the player's approach. It reuses the existing stone, hearth-char
and tavern-timber material rows; it adds no emitter, texture, light or runtime
material row. A solid smoke hood is intentionally omitted so the separately
authored faint interior wisp can remain visible below the existing lintel.

The arch, jambs, fireback and suspended pot contribute 392 render-only
triangles. The projecting mantel (28 triangles) and five billets (100) remain
physical contacts. The importer omits only the known middle suffix of each
hearth material's appended triangle range, then admits its final contact tail;
the original source triangle prefixes remain contact geometry byte-for-byte.

The parent is the private Bellwether town GLB at commit
`3795a3c4afa33a84cd2b4d083ca16c3fc1df9801`, SHA-256
`c768c4e0137912fd6e6fa6598425eda817cd10f1c4dcd48f493400b95a197fe5`, with
its adjacent manifest. Extract both files to a temporary parent directory and
pass their paths to the recipe. The recipe writes an editable Blender master,
combined render patch, split visual/contact patches, manifest and merged town
to a fresh private output directory. It also refreshes the tracked source
master, patches, receipt and generated collision-span header. It refuses the
canonical runtime destination and keeps the parent's seven material rows and
eight primitives.

```powershell
$parent = Join-Path $env:TEMP "bellwether-hearth-parent"
New-Item -ItemType Directory -Path $parent
@'
import hashlib, subprocess, sys
from pathlib import Path
commit = "3795a3c4afa33a84cd2b4d083ca16c3fc1df9801"
destination = Path(sys.argv[1])
expected = {
    "bellwether-tavern-v1.glb": "c768c4e0137912fd6e6fa6598425eda817cd10f1c4dcd48f493400b95a197fe5",
    "asset.manifest.json": "8643ae03a098bd766e6aa5017a96e164e5b02ea7ee10cea99a93a4fe4a13ef77",
}
for relative in (
    "assets/models/world/runtime/bellwether-tavern-v1/bellwether-tavern-v1.glb",
    "assets/models/world/runtime/bellwether-tavern-v1/asset.manifest.json",
):
    name = Path(relative).name
    pointer = subprocess.check_output(["git", "show", f"{commit}:{relative}"])
    data = (subprocess.check_output(["git", "lfs", "smudge", "--", relative], input=pointer)
            if name.endswith(".glb") else pointer)
    if hashlib.sha256(data).hexdigest() != expected[name]:
        raise SystemExit(f"Pinned parent hash mismatch: {name}")
    (destination / name).write_bytes(data)
'@ | python - $parent
blender -b --factory-startup --python-exit-code 1 --python tools/author-bellwether-hearth-dressing.py -- . (Join-Path $parent "bellwether-tavern-v1.glb") (Join-Path $parent "asset.manifest.json") <fresh-private-output-directory>
```

The recipe receipt records source dependencies, authored triangle counts, the
candidate town hash, and the material/primitive inventory. The cooking pot's
horizontal centre distance from the flame is measured at 0.783 m, leaving a
0.138 m margin outside the combined 0.645 m flame/pot radius. The original GLB's
position, normal, tangent, UV and index prefixes are checked byte-for-byte in
the merged candidate. The manifest retains seven materials and eight
primitives, and the generated collision span records the exact per-material
visual-only region and physical contact tail.

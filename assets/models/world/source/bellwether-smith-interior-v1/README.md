# Bellwether smithy

Enter through B06's west door from the smith yard. The interior contains a forge, anvil, workbench, quench tub and tool rack. The existing outdoor work area, way in and service anchors stay in place. The native floor and short threshold apron use four stone triangles. The doorway, forge base and workbench perimeter provide collision separately from the smaller visible tools.

The editable scene is `bellwether-smith-interior.blend`. To compose it onto the church town, run Blender 5.2 with `--background --factory-startup --python-exit-code 1 --python tools/author-bellwether-smith-interior.py -- <checkout> <parent-town-glb> <new-output-directory>`. The [layout](layout.json) records the approach and the [receipt](authoring-receipt.json) pins the input, output, geometry counts and lamp position.

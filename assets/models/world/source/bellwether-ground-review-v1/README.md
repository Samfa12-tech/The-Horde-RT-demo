# Bellwether worn-ground review source

This source identifies authored route faces by regenerating the named route
ribbons from `bellwether-route-joins-v1` and `bellwether-working-square-v1`,
then matching triangle positions to the frozen parent town. The complete
matching ribbon faces use the admitted chapter damp-sand material. Every other
source face stays town stone, including the whole tavern ramp, market and well
pavers, house thresholds, and non-route floors. This makes the surface
continuous along each ribbon instead of painting individual coarse terrain
triangles.

The candidate keeps all 4,935 walkable triangles, source vertex positions, and
the total index count unchanged. It adds no contact or obstacle faces and
keeps the town at 56,866 triangles. Of 2,087 triangles emitted by the pinned
route recipes, 2,057 have counterparts in the frozen parent and receive the
earth material. The other 30 have no parent triangle counterpart; the recipe
does not add them. The receipt verifies the complete source/candidate
triangle-position multiset.

Use the checked-in recipe and layout to generate the intermediate ground GLB, manifest and editable Blender study. The [street-dressing recipe](../bellwether-village-life-v1/README.md#regeneration) consumes that intermediate. Both commands accept fresh output directories and the frozen parent from revision `e80f022d`. The receipt identifies the route inputs, intermediate hashes and the 1 mm matching tolerance.

In the ordinary game, `BellwetherShell.cpp` maps the damp-sand surfaces to Earth contact. Paving and protected thresholds retain stone contact. The ground regression checks all 4,935 walkable face keys against the original town and checks the native foot-surface classification at the road and ramp.

# Bellwether woodland and verges

Pine and alder copses beyond the west garden and store and behind the south outbuilding break up the open slope visible from the market and tavern approach. The [terrain survey](../../../../../docs/references/horde-1.7/d37f1638/docs/design/world/connected/02a-bellwether-terrain-1-8.webp) fixes the land and building positions. The [use plan](../../../../../docs/references/horde-1.7/d37f1638/docs/design/world/connected/02b-bellwether-use-1-8.webp) keeps the central approach and southeast road open.

The [survey placements](placements.h) record species, east and north metres, yaw, scale and crown detail. The native woodland preparation fits each root into the registered terrain with the same ground and render geometry used elsewhere in the chapter. The placements reuse the existing pine and alder masters, materials and ray-tracing ownership. 17 trees with clear views from the village use the middle-detail crowns on the fitted far trunks. The rendered lower trunk faces supply contact. Admission also checks the existing world contact limit with room for the two refill basins.

The west slope carries a second line of trees beyond the gardens. Twelve pines and six alders stagger in depth below the lane from the relic stall to House A. The slope and building footprints follow the terrain survey. The new grove reuses the same four material families and adds 7,048 rendered triangles and 180 lower-trunk contact triangles. The [Nevesk chapel approach](https://nshade.artstation.com/projects/Xg399l) was a reference for framing lit buildings with woodland.

Forty-seven fern clumps grow in pockets behind the market wall, along the store track and at the foot of the southern trees. Smaller groups sit outside the tavern delivery wall and the common. They reuse the existing woodland fern master at several scales and rotations. The native pass checks each root against the existing solid geometry and samples the rendered footprint against the registered ground to keep stone paths clear. These soft plants share the existing material families and use no obstacle faces.

Four trees frame the entrance road and the open ground beyond the working frontages. Eight additional fern clumps follow the quieter shoulders of the approach, the church bank and the mill meadow.

### Fuller middle-distance crowns

`crown-v2.py` runs in Blender 5.2 with a fresh output directory after `--`.
It derives pine and alder candidates from the existing owned woodland masters
using their embedded project materials. The upper branch groups and closed
sprays create fuller silhouettes at middle distance. Both candidates retain
the exact trunk and root geometry, two primitives and the original triangle
counts of 1,474 and 1,390 respectively. The recipe emits matched Blender
views and the source and derivative hashes. The runtime admission tool
rebuilds these two derivatives from the preserved source masters.

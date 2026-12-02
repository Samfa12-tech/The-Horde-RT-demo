# Bellwether street work and planted yards

The north frontage of the provisions house has a sheltered sorting board and split fuel under the wall. At the garden house, linen hangs on a sagging line beside the kitchen greens. A loaded two-wheel delivery cart stands on the yard side of the tavern ramp. Framed infill breaks up the blank masonry between the shop windows and below the cottage sills. The two market pitches display produce and folded cloth at their existing counters.

Three separately shaped trees mark the kitchen croft, common and mill bank. Twenty-four planted strips mark parcel edges and working plots, including three short brassica rows and a return hedge at the west kitchen plot. The garden has broad, low greens, the working yards have broken banks of dock and hedge plants, and taller narrow rushes mark the approach to water. These soft plants use folded, opaque geometry in the existing alder material. Short grasses reclaim irregular patches at the shoulders of five lanes and parts of their centres, where cart wheels pass on either side. Tree trunks, wash poles, counters and the cart enter ordinary solid contact.

At the church’s southwest return, a pegged oak rail and chamfered limestone end piers follow the outside of the bend. A peaked oak waymarker carries a dark bell on pale flax on both faces, angled toward the west-flank approach and the writing ledge. The posts are seated into the lower ground, and their tops follow the grade of the upper footway. The rail uses the existing town stone, oak, flax and dark iron finishes.

The square fingerpost carries the same bell on a fifth board pointing northwest toward the church road. At the fork, the timber backing extends past the post on the square-facing side. A second copy of the original carved CHURCH lettering faces travelers approaching from the well. The two additions use the existing solid mesh and materials and add 468 triangles.

## Visual references

The topographic survey sets the ground, buildings, access and drainage. The owner's *Moonlit Village Hub Map* supplies the visual direction for a road framed by households, a working square around the well and a recognisable tavern. [Terrain](../../../../../docs/references/horde-1.7/d37f1638/docs/design/world/connected/02a-bellwether-terrain-1-8.webp) · [Land use and sightlines](../../../../../docs/references/horde-1.7/d37f1638/docs/design/world/connected/02b-bellwether-use-1-8.webp)

| Reference | Application in Bellwether |
| --- | --- |
| [Josef Šenfeld’s Troskowitz gallery, Kingdom Come: Deliverance II](https://josefsenfeld.artstation.com/projects/AZg9vX) | Compare the square, crossroads and meadow at player height. Give the central road room for traffic and concentrate the detail around the fronts where people work. |
| [Blizzard environment team's Scosglen and Kyovashad studies, Diablo IV](https://news.blizzard.com/en-gb/article/23788294/diablo-iv-quarterly-updatemarch-2022) | In Scosglen the drying nets, docks and slipways explain what the inhabitants do. Here the equivalent is grain at the sorting window, cart handles facing into the delivery yard, washing at the house and osiers and rushes by the mill. |
| [Medieval shop from Horsham, Weald & Downland Living Museum](https://www.wealddown.co.uk/buildings/medieval-shop-from-horsham/) | The original shop sold across a shuttered street opening. Bellwether's provisions house uses its existing window, a trestle board and a cloth weather hood as a single work area. |
| [Wharram Percy, Historic England](https://historicengland.org.uk/listing/the-list/list-entry/1011377) | The recorded hollow way, lesser tracks and enclosed household plots informed the hierarchy of worn through-roads, narrower paths and planted margins. |

The church-side flagstones follow the inside of the west ramp to the writing ledge. The apron shares the original deck vertices along its inner seam. Its outside stones meet the surveyed grass, with the retaining faces moved under the verge. The wall, rail and opposite edge keep their original collision.

## Regeneration

Use Blender 5.2 and the original town directory at revision `e80f022d`. Keep the original directory available for its garden GLB and manifest. Generate the worn-ground version of the town first, then supply both directories to the street-dressing recipe. Choose a fresh directory for its output.

```powershell
blender --background --factory-startup --python-exit-code 1 --python assets/models/world/source/bellwether-ground-review-v1/author_bellwether_town_ground.py -- --root . --parent-town "$originalTown/bellwether-tavern-v1.glb" --output $gradedTown
blender --background --factory-startup --python-exit-code 1 --python tools/author-bellwether-village-life.py -- . $originalTown $gradedTown $output
```

The editable master contains individual meshes for the street work and one planting mesh per bed or tree crown. Runtime export batches the geometry into the existing town and garden owners. Placement is in engine metres. The receipt records the parent hashes, recipes, geometry counts and final exports.

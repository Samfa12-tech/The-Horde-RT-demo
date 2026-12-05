# Bellwether playtest follow-up

The December 4 player loaded an existing hearth save. Their notes identified specific objects and views in the running game. [Original observations, camera positions and menu fixes](../2026-12-04-windows-playtest/README.md)

| Player observation | Change and evidence |
| --- | --- |
| Cloth appeared to reflect the sword. | Turning off diffuse indirect lighting removed the sharp outline. Changing ambient occlusion alone kept it. The diffuse probe now samples the world and roof. The cropped direct-light control kept the same pixels, including the broad shadow on the cloth. The ordinary Windows showcase subsequently passed its mirror, claimed-lantern and combat checks. [Cloth controls](cloth.jpg) |
| Ground looked grainy. | Terrain filtering now follows the projected texture footprint on both hardware RT backends. At the marked market camera, mean adjacent-pixel luminance differences in two grassy regions fell from 35.39 and 37.14 to 7.35 and 5.95. The wall control changed from 16.84 to 16.87 on the same 0–255 scale. [Matched terrain views](terrain.jpg) |
| The keeper was hard to see. | The keeper's table candle now lights her side of the room. Mean luminance in the wider keeper-side sample rose from 8.01 to 12.85 at the matched daylight camera. [Hearth comparison](hearth.jpg) |
| The well furniture and market wares looked unfinished. | The well now has a staved pail and a shaped lid. The counter has braced supports, and its wares include a shallow open bowl with a rolled rim and handles. The new display geometry retains the original prop collision and linen surface. [Player-height views](market.jpg) |
| The building beside the market looked sealed. | The B07 packing room opens onto the market and loading lane. It has a workbench, ledger, casks, shelves and an oil lamp. The B03 garden house has a bed, open chest, table and oil cup. Its graded doorstep has a level landing before the foundation and tapered shoulders beside the wash path. The B04 provisions room and B01 tavern remain accessible. [B07 source](../../../assets/models/world/source/bellwether-store-room-v1/README.md) · [House A source](../../../assets/models/world/source/bellwether-garden-interior-v1/README.md) |
| Residents could stand silently after completing their business. | Talk can now return a named, spatially attributed caption from each of the six resident roles when no higher-priority service, story or reading interaction is available. These fallback lines are unvoiced. The mill handoff test reaches the artificer through the ordinary interaction radius and receives her reply after the service. |
| Replies in the chat took too long. | A live responder can acknowledge the current comment and begin waiting for the next one in a single call. Typed feedback skips PowerShell startup. Regression checks cover delivery, retry and duplicate suppression. The original saved-note-to-reply times were 56.6–85.6 seconds for the early art notes. Latency with a human player on the new link still needs measurement. [How to join a live playtest](../../../tools/playtest-link/README.md) |

## Quarter resolution on Android

Set **Render resolution** to **25%** in Graphics, apply and keep the setting. Select **Temporal** under **Upscaling on next launch**, then relaunch. The internal width and height each use a quarter of the output dimensions, rounded to whole pixels. Temporal reconstruction uses successive frames, motion and depth. Linear is still the default.

On the S26 Ultra the fixed-output track traces 320 × 180 into 1280 × 720. In ordinary portrait play the measured surface was 1440 × 2971 and the game traced 360 × 743. The bigger output matters because temporal reconstruction also works across the output pixels. The official 640 × 360 test is still a separate route. [Paired phone measurements and ordinary portrait check](../2026-12-04-quarter-scale/android.json)

## Church, smithy and mill

The church's original stone door frame now opens onto an aisle between six benches. A votive lights the altar. The smithy's west door opens from the working yard onto an indoor forge, bench, tool rack and quench tub. The mill's west landing leads past stacked grain sacks to the grinding stones, hopper and meal bin. The record keeper, outdoor forge and mill repair bench retain their existing positions. The mill wheel still uses the repair state from the campaign.

The first daylight mill view showed the grinding machinery almost entirely in silhouette. A guarded lamp now illuminates the runner and spout. The household table lamp and the other interiors use the same local-light selection. The game advances one nearby interior flame and offers it to the existing four-light presentation budget. [Matched mill and household lighting](room-light.jpg)

The final town has SHA-256 `b987cc7175f1f2d91d5415e80aaae34759882b20acb687286542764d252ce09b`. A previous church landing let the player enter but interrupted the existing route from the record keeper to the graveyard. Sampling the original paving across the toe and keeping it clear of the cross street preserved both walks. Native Release checks passed on the return through all three entrances, the keeper-to-door crossing, the dry graveyard road, the original 4,947 walkable triangle keys and the reserved flask collision capacity. All three player-height Windows RT fixtures walked to their interior camera and presented. [Interior views](civic-interiors.jpg) · [Exact build, camera and backend receipt](candidate.json)

The desktop lantern opens the private Windows Release build from commit `0e23e16f`. Ordinary Continue loaded a copy of Slot 1 at the hearth at (84.52, 107.68) on the RTX 5050 Laptop. The launcher update preserved the original saves and settings byte for byte. The focused chapter dialogue, fire and forest/resident integration checks passed. The Release resident integration took 34.24 seconds. An earlier Debug run on a superseded town hit its 360-second time limit. These are test durations.

All 238 package admission, staging and archive cases passed. The final ARM64 APK matched the town and contact-proxy assets in the Windows package and passed v2 signature and 16 KiB alignment verification. The phone disconnected before final installation. The physical quarter-scale timings above belong to the earlier identified APK.

## Remaining player checks

The first-time 1.8 acceptance run starts at the copied 1.7 lookout, finds the tavern unaided, talks to residents, uses a service, finds the way back and reloads. The focused market, room, movement and reconstruction checks have narrower coverage. A new player still needs to judge wayfinding and the keeper's gesture at normal speed on this candidate.

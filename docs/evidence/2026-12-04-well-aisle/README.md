# First visit at the covered well

On the private Windows candidate from `0e23e16f`, a first-time visual tester loaded a copy of the historical schema-1 lookout slot. They followed the downhill road into Bellwether, explored the market and a house, and read the tankard directions at the fingerpost. They recognized the tavern ramp from its raised side. After several unsuccessful attempts to get around the well table, they asked for help and stopped before entering the tavern. [Recorded walking trace](first-visit-route.jpg)

The operator then turned the preserved player due east. A 0.6-second forward input moved them 1.17 m. In the native capsule check, however, the first five-centimetre step toward the market failed at both recorded stances, (78.4511, 127.5896) and (78.6105, 127.5663). The well and the end of the table left a gap that was difficult to leave without lining up. The test used normal input and the existing movement limits.

The table now runs along the west side of the well. Its 31 visible pieces and 14 original contact components moved together. All four feet meet the surveyed grade. Both recorded stances now have room to turn out onto the existing stone apron. The capsule crosses the apron to the market-side ramp approach in both directions. The well, ramp, paths and resident positions retain their surveyed coordinates.

The close player view also showed pieces of the previous pail in the drinking bowl. Two handle pieces (12 faces each) and two hoops (48 faces together) remained in the rendered town. Those 72 faces now belong to the support proxy. Re-exporting from the previous candidate reproduced all four runtime files byte for byte. At the same daylight well checkpoint, the original camera was so close to the table that its modelled-arm visibility check failed after writing the image. The corrected view passed that check and presented on the RTX 5050 Laptop. [Matched player-height RT views](well-aisle.jpg) · [Source and exact export steps](../../../assets/models/world/source/bellwether-town-prop-details-v1/README.md)

## Reaching the hearth

A second route-naive tester used the same copied lookout save, settings and RT backend with the relocated table. They read the fingerpost, crossed the square, opened the south door and spoke to Kit and the keeper. After visiting the dealer they identified the tavern again by its half-timbered facade, ramp and well, returned on foot and reloaded an earned tavern save with Kit's compass.

This visitor tried to rest before leaving. The HUD told them to stand still at two positions 2.68 m and 1.81 m from the earned rest mark. Both were outside the existing 1 m interaction radius. Asking the dealer about prices produced a line of dialogue without a sale. After loading the tavern save, the visitor saw the available Rest action, used it, and reloaded with 3/3 hearts, 2/2 flask charges and the compass. This establishes service persistence after reload. The visitor's first uninterrupted trip did not include recovery.

The subsequent Windows and Android hint identifies the standing place between Kit's chair and the keeper. The save position, one-metre reach, clearance check and two-second recovery keep their previous rules.

## Completed Windows visit

A third visual agent, unfamiliar with the route, played the ordinary Windows build from `02168bbf6e9cd9c301820cab3a1ab71f9a5f49b4`. They used the same copied historical lookout save and settings as the first two visitors. The game presented hardware RT on the RTX 5050 Laptop, driver 621.47, at 1232 × 803, 100% scale, Higher shadows and a 30 FPS cap. All three sessions used isolated slots and left the owner's files intact.

The visitor followed the downhill road and read the tankard sign by the well. At the hearth they identified Kit in the chair and the standing keeper by her gesture as her line played. Resting took the player from two hearts and an empty flask to three hearts and two charges. The player walked to the square and used the well and ramp to find the tavern again. They opened Load and selected the earned Slot 1. Kit's compass, the restored resources and the next conversation prompt were present on reload. The operator clarified how to select a visible menu label in the test controller after the player had returned. The player received no navigation or service directions from the operator. [Recorded sequence and exact build](visit.json)

The visual agent completed the Windows route on this candidate. Human judgment of the first visit and an ordinary trip on the final handset build remain open. [Keeper speaking](keeper-at-hearth.jpg) · [Earned slot after reload](earned-slot-reload.jpg)

## Android graphics profiles

The 1.8 Bellwether package, private playtest and candidate profiles include the portable Temporal reconstruction option by default. The player starts with Linear and can choose Temporal for the next launch. An explicit build override remains available. The ordinary 1.8 Release configuration produced `TEMPORAL_UPSCALING=true` in Java and `HORDE_RT_ANDROID_TEMPORAL=ON` in the ARM64 CMake cache. The opt-out produced false and OFF. The private Playtest and Candidate defaults, the standard benchmark settings and Release graphics-preference tests also passed. [Earlier S26 Ultra timings and portrait play](../2026-12-04-quarter-scale/android.json)

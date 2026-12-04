# December 4 Windows playtest

The player opened the desktop lantern, loaded Slot 1 at the Bellwether hearth and sent written observations from the chat panel, with game views and RT telemetry. The original Windows executable had SHA-256 `9ff300e62d26c49bb1cf5ff23ddfe089bad07f67bdc30426e97b9de8f0efa13a`. The original town was `c768c4e0137912fd6e6fa6598425eda817cd10f1c4dcd48f493400b95a197fe5`. Slot 2 held the earlier lookout checkpoint. The saved views and local run receipts are in `C:\Dev\playtests\horde-bellwether-current\live-playtest-20261204`.

| Player observation | Investigation |
| --- | --- |
| F8 ended the companion. | The game-window lookup threw before microphone capture began. After the fix, the reopened session carried the player's typed notes, views and replies. A separate test with both hotkeys occupied exercised Enter, Send and End chat. |
| Play on the title looked like Continue. | Play opened New Game and offered to replace an occupied slot. The revised Windows title exposes Continue and New Game separately. |
| Back and Escape appeared to do nothing in Graphics. | Two copied-save runs reproduced a static-mesh capacity error on restoring the tavern. The earlier furniture selection leaked into the new scene. Clearing the automatic selection on teardown let both controls restore the hearth on an isolated Release build. |
| The relic dealer stood silent after the silver sale. | The sold receipt consumed the interaction. A follow-up caption now comes from the dealer. The sale and its reward keep their original checkpoint and can only be claimed once. |
| RT or upscaling options were hard to find. | Graphics now offers a renderer for the next normal launch and indicates which choices this build and device can use. On the RTX 5050 Laptop an isolated SDK build consumed an FSR Quality selection and presented through FSR 3.1.6, reconstructing 821×535 to 1232×803. |
| Ground was grainy, especially on the phone. | A matched Windows RT market fixture changed only the three terrain texture arrays. Substituting two-level-coarser terrain detail reduced mean horizontal/vertical neighbour luminance difference from 35.39 to 17.43 and 37.14 to 17.97 in two grass regions (0–255). An adjacent wall stayed at 16.84. This isolates a texture contribution in a still. Motion and phone checks, and a distance-aware filter which keeps near detail, remain open. |

The player also asked for a substantial working hearth, more light on the residents, better-shaped well furniture and market wares, and inhabited buildings. The marked south-ramp ground view was at (82.13, 123.99), the dealer at (60.86, 130.31), and the apparently closed house at (58.53, 143.41). Inspect the sharp silhouettes on the russet hanging cloth against independent shadow and reflection controls before changing its material.

## Local playtest candidate

The desktop shortcut opens Windows SHA-256 `ab8751275379654c66bf3a344d3a34095007952dbc4561fa5b77d2e1a96ee2bd` with town `1248c440855a7c35c96ce27278abdb1197007954464b66771d8a96dae3d6800d`. Continue loaded a copy of the original Slot 1 in ordinary Windows play. Returning from Graphics with Back and then Escape kept the player at (84.52, 107.68), yaw −1.4 and pitch −0.22. Resume presented the hardware RT scene with two hearts and the compass. Switching the launcher to this candidate preserved both original saves and settings byte-for-byte.

The stone arch, mantel, pot and split firewood use the existing material rows. Of the 520 added render triangles, 128 provide collision for the mantel and wood. Admitting all 520 as physical triangles in the first attempt left too little room for the flask collision data and prevented loading an occupied slot. A matched 960×540 Windows RT diagnostic view of the revised room measured mean luminance 14.60 versus 10.75 in the earlier build. The fire and floor are easier to see. The keeper remains in shadow. [Hearth comparison](hearth-comparison.jpg) · [Terrain filtering experiment](terrain-filter-control.jpg)

The private arm64 APK has SHA-256 `fe407b24b68d1643eef6648b8557fc5a2e9358e0df5a99f55cc96ac07ec88c92`. Its town and manifest match the checked Windows payload, and it contains 25 resident files and 26 private voice cuts. Its v2 signature and 16 KiB alignment passed. The Android contextual controls suite passed all 17 tests on the host. A physical phone run remains open.

A separate host run restored the same copied Slot 1 into the candidate’s Release simulation with the final terrain and walked from the hearth to the west counter using ordinary 60 Hz gameplay inputs. Talk produced `hub.dealer_after_sale` at (62.10, 129.20). The purse stayed at two coins and the checkpoint revision stayed unchanged. The dealer’s on-screen presentation still needs a player check.

This playtest began at the hearth. It did not exercise the uninterrupted first-time route from a copied 1.7 lookout save or establish an Android performance result.

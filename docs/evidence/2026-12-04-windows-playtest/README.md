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

This playtest began at the hearth. It did not exercise the uninterrupted first-time route from a copied 1.7 lookout save or establish an Android performance result.

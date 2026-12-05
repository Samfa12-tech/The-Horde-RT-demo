# Bellwether 1.8 ordinary packages

## 5 December integration check

Game source `81fe18cbee09574f6f0cbbd39124acee0742f190` passed all six
required GitHub jobs and all 271 local Windows Release CTest registrations.
The local run took 487.76 seconds with two CTest workers. The shader policy
check took 63.70 seconds after reusing its CMake trees and Gradle JVM. Its
300-second limit and 27 Gradle cases stayed in place.
[CI run](https://github.com/Samfa12-tech/The-Horde-RT-demo/actions/runs/47498525075)

On the RTX 5050 Laptop, the executable extracted from the ordinary Windows ZIP
presented a native 1920 × 966 hardware RT frame. From the normal Continue menu,
slot 1 restored the copied hearth save at X 84.52, Z 107.68. Interacting
started Kit's `hub.kit_introduce` line. The original and copied saves
retained their SHA-256. The game exited cleanly. The S26 Ultra was
disconnected, so the ordinary handset round trip and Home-return comparison
are still pending.

| Artifact tested | SHA-256 |
| --- | --- |
| Windows ZIP | `1a03d8581fd463940fa8a3f27a3e9f3c4bc2c5ea169d73497919796fabcf5d08` |
| Windows executable | `d1231ed2c94c33da108461b8f219bea09a81342b12d08b63903b74f9f73b4fe1` |
| Android installable preview | `1114d8eb55f9ebe9104f5628bf93733653a1738b88d7960ceb4ee30887b3121e` |
| Android unsigned Release | `a2e3c9874ac3d7cffe9cf9a67933f6c5b05c2e1b7404c65eac2d40a8f9ac6220` |

The standalone archive check passed on these three files. It checked the
packaged compass, asset and notice inventories, Windows executable resources,
Android manifest and native alignment. The preview and Release APKs matched across all 297 game assets and four
native libraries. Every ABI identified the game source above. Android's
compiled resource table maps the compass to `res/Gt.png` in these APKs.
The packaged atlas matched the pinned 1024 × 1024 image in every visible
pixel. AAPT2 cleared the RGB channels under fully transparent pixels.
[Integration and archive validation](https://github.com/Samfa12-tech/The-Horde-RT-demo/pull/90)

## 4 December results

### Windows graphics

The ordinary package now includes portable temporal reconstruction. A fresh
settings profile uses native hardware RT. Players can select the renderer for
their next launch from Settings and choose the internal resolution in Graphics.

Candidate `60edf9a7453b13e9750dbf0c1b1a2092cca0e00e` presented the hearth
on the RTX 5050 Laptop, driver 621.47. Both runs used the ordinary Continue
menu and an isolated copy of the earned tavern slot. Native rendered at
1232 × 803. Temporal reconstructed 1344 × 676 into a 1920 × 966 window at
70% scale. Both restored the same position and preserved the source and
copied saves. [Native hearth](native-hearth.jpg) · [Temporal hearth](temporal-hearth.jpg) · [Executable, save and extents](windows-play.json)

During package qualification, experimental build `4b251440` accepted
`--path-tracing` on the RTX 5050 Laptop. The window opened, but the scene
remained black. After 180 seconds the Vulkan report still showed zero dispatch
dimensions and no presented RT frame. The harness waited for a first frame
before confirming the game owned foreground. The entry screen deliberately
suspends rendering when it loses foreground. This run leaves the cause open.
The ordinary package offers the verified native and temporal modes. Path
tracing remains available in its separate experimental build.

### Installable Android preview

The previous packager named the generic Debug APK the 1.8 preview. That file had zero resident meshes and zero voice recordings. It also omitted the flask model and the revival foundation. The ordinary Release APK passed the five-resident and 26-voice admission check on the same checkout. The old preview failed it. Its SHA-256 was `1fa59c32febe8a6da7d4eb62a21d44e5d67be62fadde91f3aa3bf20decd0d9e8`.

The preview now inherits the Release game's Java and native configuration. It retains the development signature, application ID `com.samfa12.hordelanternrt.debug` and version `1.8.0-debug`. Android displays it as **Horde RT Bellwether 1.8 Preview**. The packager rejects any difference between the game assets and native libraries in the preview and the ordinary Release APK. The new preview passed that comparison, the pinned foundation and resident checks, APK signature verification and 16 KiB ZIP alignment.

On the final candidate all 297 packaged asset files and four ABI-specific game libraries matched byte for byte. The installable preview and the unsigned Release APK were retained locally. The handset was disconnected. [SHA-256 hashes and native build identities](android.json)

### Android compatibility reporting

The published 1.7.0 source and the initial 1.8 source both constructed the startup compatibility dialog with its verification service unavailable. Copy and Save were available. In the 1.8 Release regression, Send still stayed disabled after local preparation, separate send consent and review of the private submission.

The same check passed after connecting the normal startup dialog to the existing verification service. The player can see the private submission before choosing Send. Twenty Release JVM checks passed across the compatibility dialog, private report flow and submission controls. They cover local export, consent, review and simulated submission states. Checking the phone UI and actual authorized delivery remains open. The test did not submit a report. The hardware RT requirement is unchanged. [Field report and acceptance criteria](https://github.com/Samfa12-tech/The-Horde-RT-demo/issues/89)

### Full package gate

The Release build completed. The full host run passed 263 of 271 CTest registrations. Four more registrations passed individually. The campaign test now checks for Kit's authored greeting and still requires the keeper conversation to remain unavailable when she is absent. All 192 session assertions passed. Three Git-dependent checks passed with their original commands and working directories in fresh CTest processes. In the broad run, this CTest version lost empty inherited Git configuration values between child processes.

Four registrations remain open. The shader containment scanner and its controls reject the portable temporal resolve shader at byte offset 3154288. All 2872 words match the checked-in TemporalPresentShader.inc, SHA-256 `b99cf03ed8a14ae57b6f8b699e4f3189441eddf1b8db1b24d74bbc09fcfb46bf`. The scanner still requires explicit admission of the intended shader set and rejection of unexpected modules. The chapter terrain journey check disagrees with the expected count of authored views. The host phase analysis fixture supplies extents that the fixed-resolution Bellwether track rejects. The ordinary packager stopped before creating the Windows ZIP. Handset play, the human first visit and the full ordinary package gate remain pending.

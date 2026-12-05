# Horde Lantern RT

Horde Lantern RT is a historical-gothic first-person game for **Android and Windows**, built on a native Vulkan hardware ray-tracing engine. Fight through the tomb, claim the lantern and help Kit reach the forest lookout. The 1.8 development game continues into the village of Bellwether.

## Play and current development

- **Download 1.7.0.** The latest public release is the Windows ZIP and signed Android APK (version code 11), published on 3 November 2026. It includes the Keeper finale, Kit’s rescue, the forest route to the lookout and three save slots. [GitHub downloads](https://github.com/Samfa12-tech/The-Horde-RT-demo/releases/tag/v1.7.0) · [itch.io](https://samfa12.itch.io/the-horde) · [Release notes](docs/SHOWCASE_ALPHA_1_7_0_RELEASE_NOTES_DRAFT.md)
- **Bellwether 1.8.0 is on `main`** (Android code 12). Continue from a 1.7 lookout save, follow Kit to the tavern, speak with residents and use village services. The merged candidate passed all 271 local host checks. On Windows RTX, Continue restored a copied tavern save and an interaction started Kit’s introduction. On Android, the preview and unsigned Release packages passed archive validation. The full village trip and short/long Home-return comparison on the Galaxy S26 Ultra are still pending for this candidate. [Integration receipt](https://github.com/Samfa12-tech/The-Horde-RT-demo/pull/90) · [1.8 acceptance checklist](docs/ROADMAP.md#december-audit-and-acceptance-order)
- **Playtest with Codex.** Use the playtest launcher to type or speak feedback alongside the game and share its view and telemetry. The guide covers Windows and a connected Android phone. [Launchers and controls](tools/playtest-link/README.md#start-a-playtest)
- **Benchmarks and sharing.** Standard temporarily applies fixed settings and a fixed viewport, then restores your saved choices. Custom uses your selected settings in the scripted course. Results can be sent privately or published with separate explicit consent on the [community results website](https://samfa12.com/games/the-horde/benchmark-stats/). Community submissions are unverified and unranked; benchmark frame-duration figures are not a gameplay FPS guarantee.
- **Defaults preserve personal choices.** Fresh/reset 1.7 Android uses 33% render scale, Mobile water/fire, Mist Off and particles Low; Windows particles default to Standard. The resolution slider spans 25–100%. Explicit saved choices are retained. Published 1.6.2's 50%/Mist On defaults and older 75% recommendations are historical.
- **Performance limits remain.** No sustained mobile 30 FPS claim is made. The [experiment ledger](docs/PERFORMANCE_EXPERIMENT_LEDGER.md) records measured results by scene, device and graphics settings. Hardware RT remains required at every setting.
- **Previous release: 1.6.2 / Android code 10.** [Frozen GitHub downloads](https://github.com/Samfa12-tech/The-Horde-RT-demo/releases/tag/v1.6.2), source `db62032d`, and [historical publication evidence](docs/evidence/2026-10-09-release-publication/README.md) remain available.

## Hardware and controls

Real Vulkan hardware RT is required: acceleration structures, hardware ray queries, buffer device address and required texture/features. The preferred Pipeline backend additionally requires RT-pipeline/SBT support; RayQueryCompute uses genuine BLAS/TLAS-backed hardware queries. There is **no raster, software-traversal or fake-RT fallback**. Unsupported devices show diagnostics.

Exact Samsung SM-S948B and Windows RTX 5050 Laptop builds have recorded evidence. Other phones, drivers and releases have different coverage: consult the [device compatibility record](docs/ANDROID_RT_DEVICE_COMPATIBILITY_RECORD.md), not a chipset name or Android packaging minimum. Build/host tests do not certify physical RT or sustained performance.

Use the in-game **Controls** screen for the selected build. Android supports touch movement/look and contextual actions; Windows supports keyboard/mouse. Controller mappings and the specific owner-tested Backbone BB-51 scope are in the [controller record](docs/ENGINEERING_1_6_2_ANDROID_CONTROLLER_2026_10_08.md).

## Build and run

For the standard Windows Debug build, use the Visual Studio 2022 x64 toolchain, CMake and the Vulkan SDK. From the repository root:

```powershell
.\tools\restore-report-webview2.ps1
cmake --preset windows-x64-debug
cmake --build --preset windows-x64-debug
ctest --preset windows-x64-debug
```

The WebView2 restore verifies the pinned native SDK; configure does not download it. Run the resulting `HordeLanternRT.exe` with its required runtime assets. Offline report export remains available without web verification.

To build the standard Android Debug APK from the repository root:

```powershell
cd android
.\gradlew.bat assembleDebug --console=plain
```

For the **full Bellwether build**, use the 1.8 packaging instructions. Supply the pinned 1.7 foundation, resident models and voice overlay to package the staffed, voiced village for both platforms. To check existing packages, run `tools/test-alpha-packages.ps1` against the ZIP, preview APK and Release APK. [Build inputs and validation commands](docs/AGENT_VALIDATION.md#private-bellwether-playtest-packages) · [Signing and release safeguards](docs/OWNER_RELEASE_SAFETY_CHECKLIST.md)

## Documentation

Gameplay changes shared by Windows and Android start in the
[simulation](src/gameplay/simulation). Bellwether's
[dialogue](src/gameplay/dialogue) and [routes](src/gameplay/traversal)
live beside it. For a visual change, start with the [scene](src/scene)
and [hardware RT renderer](src/vulkan/raytracing). For a build or test
that needs an asset in CI, update the [per-job inventory](.github/ci-lfs-assets.json).

| Start here | Contents |
| --- | --- |
| [Experiment ledger](docs/PERFORMANCE_EXPERIMENT_LEDGER.md) | What worked, what did not, what is deferred, exact cohorts and evidence availability |
| [Roadmap](docs/ROADMAP.md) / [source inventory](docs/ROADMAP_SOURCES.md) | Approved scope, later chapters, plans and historical records |
| [Bellwether package and playtest evidence](docs/evidence/2026-12-04-ordinary-packages/README.md) | Windows native and temporal hearth views, Android preview contents and outstanding device checks |
| [Current 1.7 index](docs/design/HORDE_1_7_CURRENT_DESIGN_INDEX.md) | Implemented, gated and unfinished work; scoped acceptance |
| [Project decisions](PROJECT_DECISIONS.md) / [agent instructions](AGENTS.md) | Product and engineering contracts |
| [1.7.0 validation](docs/SHOWCASE_ALPHA_1_7_0_RELEASE_VALIDATION_2026-11-03.md) | Published artifacts, exact validation scope and remaining limitations |
| [1.6.2 validation](docs/SHOWCASE_ALPHA_1_6_2_RELEASE_VALIDATION_2026-10-09.md) | Frozen public package evidence and limitations |
| [Historical README archive](README_HISTORY_2026-10-30.md) | Complete pre-cleanup README: older controls, architecture, commands and release history, not current guidance; [historical 1.6.0 release evidence](docs/SHOWCASE_ALPHA_1_6_0_RELEASE_VALIDATION_2026-08-30.md) |

## Licence

Original Horde engine/game code is [MIT licensed](LICENSE). This is a mixed-licence repository: assets, media, branding, campaign content, Pocket Audio Core and other separately licensed material are **not** covered by that grant. Read [licence scope](LICENSE_SCOPE.md) and [asset licences](ASSET_LICENSES.md).

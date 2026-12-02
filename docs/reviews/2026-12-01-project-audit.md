# Horde Lantern RT · Game and engine audit

**1 December 2026** · Read-only review of the native Android and Windows project. The checkout was clean when inspected. The baseline is `bb715f48` on `codex/bellwether-kit-wayfinder`, nine commits ahead of `main` at `de997cf1`. Both remote heads were checked. GitHub tested PR #84 through the merge ref `353fa702`. Public 1.7.0, private 1.8.0, and the compass branch have different capabilities and evidence. [Pull request][pr] · [Public release][release]

## Executive assessment

**Fix the compass branch first, then give the next development effort to the return trip through Bellwether.** The project already has a distinct game loop. The player leaves the tomb with the lantern, helps Kit reach shelter, learns where to go and gains access to village services, and can return to a changed campaign state. An ordinary round trip from an old lookout save exercises the hardest parts together, including orientation, conversation, save upgrades, hardware RT, mobile responsiveness and recovery after interruption. It is a better test of progress than adding another building or starting the next dungeon. [Player brief][route] · [1.8 acceptance criteria][gate]

**The engine is worth retaining.** Both platforms use the same gameplay authority. Both rendering backends use hardware acceleration structures and shared scene data. There are useful boundaries for input, persistence, GPU resources, audio and presentation. The biggest engineering costs now arise at the boundaries. Platform entry points have grown large, asset lists repeat across tools, and a campaign schema change can affect many fixtures. Rendering one successful frame also tells us little about sustained ordinary play. [Engine contracts][contracts] · [Build targets][targets] · [RT dispatch][dispatch]

| Order | Decision | Evidence | Work size |
|---|---|---|---|
| 1 | Restore confidence in compass acquisition, save compatibility and packaging before merging the reviewed branch. | Failing PR jobs, incompatible example fixture, missing atlas in selective asset lists | Small–medium |
| 2 | Review Bellwether on a representative Shipping phone build over an uninterrupted out-and-back trip. | Owner-reported route problems, slow displayed intervals on a prior staffed-hearth run, incomplete current coverage | Medium |
| 3 | Investigate the Windows RayQueryCompute exit independently of phone performance. | Same recorded failure signature on public 1.7 and private 1.8 on one RTX/driver combination | Medium investigation |
| 4 | If mobile optimisation resumes, investigate direct fire visibility first. | Handset stage timings and per-category shader sampling at the staffed hearth | One bounded experiment |
| 5 | Reduce recurring engineering work where the next feature touches it. | Duplicated content metadata, scene recipe dependencies and platform code concentration | Incremental |

Work sizes describe the relative scope of the proposal. Hardware results below belong to the recorded builds, settings and routes.

## What exists today

| Surface | Verified scope | Important boundary |
|---|---|---|
| Public game | 1.7.0 / Android code 11. Tomb combat and Keeper finale, rescue and forest route to the lookout, flask, three save slots and encounter retry. | Public downloads stop before the playable village. [README][readme] · [Release][release] |
| Private 1.8.0 / code 12 | Bellwether arrival and hearth, five residents, 26 archived voice takes in the cited package pair, errands and preparations including the record keeper, west-lane sale and fitting, mill and shore. Prior Windows and Android artifacts have distinct route receipts. | Physical routes cover subsets. Release acceptance, uninterrupted moving performance and parts of listening review remain open. [Package contents][pair] · [Roadmap][overview] |
| Compass branch | Kit can give a persistent cardinal compass near him. A recorded Windows build loaded a schema-7 hearth save and wrote schema 22. Its four heading frames were checked. A physical Android development checkpoint displayed it. | The receipt predates the audited HEAD. Android turning response, Shipping performance and the combined save suite have separate evidence. [Compass receipt][compassreceipt] · [Handoff][handoff] |
| Future campaign and engine product | Abbey and Foundry are designed for either order, with Court following both. Ray-traced light is intended to change what the player can discover and do. A separately packaged engine remains a proposal. | These are future milestones. Reuse should first be demonstrated by a second playable consumer of an existing capability. [Roadmap][overview] · [Engine direction][engineproduct] · [Light mechanics][lightpillar] |

## Correctness and platform reliability

### 1. The compass change breaks the combined campaign-save check

The base commit on main passed all six jobs. **Five of six jobs failed on the completed PR run.** The sanitizer, Vulkan CPU-host, GCC, Clang and MSVC jobs all failed `horde_rt_campaign_session_tests`. GCC, Clang and MSVC also failed `horde_rt_forest_surroundings_native_tests`. The logged failures include the partial hearth autosave, church register restoration and mill autosaves. Android Debug passed 619 Java tests with zero skipped. These results exercise different paths. The early log messages identify campaign assertions. No player-save loss or sanitizer memory diagnostic was established by these runs. [Completed PR run][run] · [Base run][mainci] · [MSVC][msvcjob] · [GCC][gccjob] · [Clang][clangjob] · [Sanitizer job][sanjob] · [Vulkan host job][vulkanjob] · [Android job][androidjob]

There is a concrete explanation for several failures. The simulation correctly raises a compass-owned save to schema 22, and validation rejects a compass-owned record labelled with an older schema. One session fixture still expects the exact earlier hearth schema. Later cases copy completed play and forcibly assign older archive or mill schemas. A newly acquired compass makes those constructed records invalid before they can test archive or mill behavior. That can explain a cascade. There is a separate route signal. In the overtaking scenario, both the inspected GCC and MSVC logs recorded **zero compass grants** by the point at which it expected a quiet hearth handoff. Trace where the player was, when Kit settled, and whether the fixture waited for the player to reach him after he sat down. That observation warrants its own investigation even if every schema expectation is repaired. [Validation invariant][checkpoint] · [Checkpoint construction][capture] · [Hearth assertion][hearthassert] · [Archive fixture][archivefixture] · [Mill fixture][millfixture] · [Handoff assertion][forestassert]

**Recommendation.** Keep one genuine pre-compass record per relevant starting state. Build legacy test cases from those inputs. For contemporary records, assert the resolved conversation, item ownership and reload destination, along with the schema the state actually requires. Exercise old hearth and roadside saves both near and away from Kit, then acquire, save, reload and continue one unrelated errand. Keep the invalid combination as an explicit rejection test. Completion means the full campaign session and forest route pass on the PR and an ordinary earned slot reloads with both the item and prior progression intact.

### 2. The compass atlas can escape the checks in a clean build

The local atlas is a valid **1,129,906-byte, 1024 × 1024 PNG** matching the receipt. Git stores a **132-byte LFS pointer** at that path. I compared the path with every explicit Android CI fetch pattern and its checkout list. Neither list selects it. The HUD test checks visibility and heading state. Drawing silently returns when decoding fails. Windows embeds the same Android-path file as raw data. The CI run did not retain an APK for inspection, so the bytes inside that APK are unverified. [CI asset selection][cifetch] · [HUD drawing][draw] · [HUD test][hudtest] · [Windows resource][resource] · [Asset receipt][compassreceipt]

**Recommendation.** Put the atlas in the selective fetch and checkout inputs. Check the source PNG header, dimensions and pinned hash before packaging. In the assembled APK and Windows executable, decode the embedded image and check dimensions plus distinguishable north/east frames. The package check should catch both pointer text and accidental inclusion of a plausible but wrong sheet. This is a small addition with a direct player-visible result.

### 3. Windows RayQueryCompute has a documented foreground stability problem

On an **RTX 5050 Laptop GPU, driver 610.47**, the public 1.7 ZIP and a private 1.8 ZIP both exited during title-screen idle. The recorded stack and fault offset matched in `nvgpucomp64.dll`. The older public run recorded about six presented seconds before failure. A private Pipeline control stayed up for 40 seconds and closed normally. Separate positive Query captures and a brief successful load establish narrower behaviors. The underlying cause remains open. [Crash and control receipt][query] · [Roadmap disposition][crashroadmap]

**Recommendation.** Give foreground stability its own row in the Windows compatibility record. On the next suitable candidate compare ordinary menu dwell, movement, then save/reload on the two backends, with exact driver/build identities and elapsed time. A second driver or adapter would narrow the scope. Keep Pipeline preferred on capable hardware. Preserve the hardware-query path needed on other devices. The appropriate long-term response depends on whether the failure follows the driver, hardware or application path.

### 4. “Continue” can select an older record after a same-second save

Saves record whole wall-clock seconds. Windows and Android prefer a manual save when its nonzero timestamp ties the autosave. Thus a manual save at state A followed within the same second by autosave B can display and load A. Both files can still be valid. Existing coverage explicitly endorses manual priority for dated ties. This is a source-derived ordering edge and a tradeoff in the current design, with no observed player incident. [Timestamp writer][savetime] · [Shared selector][selectsave] · [Android selector][androidselect] · [Existing tie test][tietest]

**Recommendation.** If “Continue” should mean the latest completed save, use a durable per-slot write sequence to order newly written records. Preserve today’s rule as the fallback for old files whose order is unknowable. Check manual→auto, auto→manual and a clock adjustment, with both the displayed record and the loaded checkpoint asserted. This can wait behind the currently failing save suite.

### 5. A failed Windows compass load can suppress it for the rest of that HUD size

`LoadAtlas` stores `tileSize_` before GDI allocation and WIC decode succeed. Failure can clear the drawing context while retaining that size. The next `Present` with the same size skips the load and returns false because it has no context. The caller hides the compass. This is a source-confirmed failure path with no observed failure in the cited walkthrough. [Atlas ownership][winatlas] · [Display caller][wincaller]

**Recommendation.** Commit the cached size after successful decode and object selection. Give transient failures a bounded retry and permanent resource failures a one-time diagnostic. Verify that a failed first decode followed by a successful one makes the compass appear without resizing the window.

## Performance and capacity

| Question | What the project actually measured | Where to spend effort |
|---|---|---|
| How does the staffed hearth present on Android? | On 24 November, a warmed 33% Pipeline view on SM-S948B recorded **141.67 ms median / 166.67 ms p95** across 154 displayed intervals in 22.19 s. A separate Android compass receipt reports **77.12 ms mean GPU time** in Diagnostic/Mobile at 475 × 980. These metrics and builds answer different questions. [Display intervals][hearthperf] · [Compass checkpoint][compassreceipt] | Measure ordinary Shipping play on the current representative route. Record displayed median/p95, long stalls, GPU time, settings, backend, thermal state and return visits. Keep stationary, moving and sustained results distinct. |
| Which part of the renderer deserves a trial? | On a separately instrumented 23 November handset route, dispatch accounted for about 99% of the staffed-room GPU interval across three visits, with 2,460 joined frames. On 28 November, direct fire-emitter visibility accounted for **72.85–74.53% of sampled shadow ticks**. That percentage is within shadow work. [Stage timings][stageperf] · [Shadow attribution][fireperf] | Attribute queries per emitter and receiving surface. The shader already skips zero diffuse **and** specular. Count any additional provably zero-contribution case before implementing a branch. Compare ordinary shaders in control–candidate–control order, with fixed scale, lighting, ray budgets, camera and comparable thermals. Check image parity and the full route. [Current lighting loop][firecode] |
| What affects returning from Home? | A prior S26 Ultra test cut two same-process short returns from roughly 19–20 s to **1.24 / 1.12 s** by retaining idle device/pipeline state. After the 15 s window expired, return took **20.55 s**. The earlier driver cache seed was only 32 bytes. [Lifecycle evidence][home] | Measure a quick interruption, a longer interruption and cold launch separately. Record input-ready and first-present times plus memory while backgrounded before considering a retention policy change. The live pipeline reuse is the demonstrated improvement. The 32-byte seed provides little basis for proposing disk persistence as a cure. |
| Is scene dressing free if the BLAS count holds? | In the December Windows matched market view, the taproom change added 2,240 net solid triangles. Counts stayed at 33 BLAS, one TLAS and 43 TLAS instances. Recorded host-visible bytes rose **342,016**, and device-local bytes rose **478,976**. A November 29 inventory had 3,580 spare obstacle faces after the flask reservation, before those December edits. [Matched scene inventory][windowsviews] · [Earlier collision inventory][market] | Attach current material, memory, triangle and collision headroom to the next authored change. Measure the combined scene and optional content. Keep GPU allocations, CPU collision storage and startup peaks as separate budgets. |
| Is there recurring CPU work worth trimming? | `UpdateDynamicInstances` copies the material vector each frame, applies overrides, then copies its contents to a mapped GPU buffer. The current ABI allows 52 material entries. This is source-visible allocation/copy work with an unmeasured frame-time contribution. [Frame material copy][materials] · [Upload][upload] · [ABI][abi] | Only if CPU recording is material on a measured route, try pre-sized scratch storage with the same fence/ownership rules and identical overrides. Compare allocation count and CPU recording time. This changes CPU work. It targets a different interval from the measured hearth shader cost. |

The project has a useful list of negative results. The deferred primitive-index read was pixel-identical and yielded no repeatable phone gain. An earlier binary-shadow trial improved the Windows route yet ran slower on the handset. Following these findings saves work and protects image quality. [Experiment ledger][fireperf] · [Cross-platform trial][negative]

## Game design, visuals and audio

**Make the tavern legible from both directions.** In the December Windows comparison the lit upper window is a much stronger landmark from the market and square. The earlier lookout capture shows several similarly dark roofs and a less distinct road beyond the gate. In the portrait hearth capture the compass and health controls stand out clearly, while the seated figure and chair have little separation against the wall. Those are observations from the saved images. Walking visibility, hand motion and actual handset brightness still need ordinary play. [Taproom comparison][streetimage] · [Lookout comparison][lookoutimage] · [Phone hearth][phoneimage]

A practical test is to start from a copied 1.7 lookout save, ask a returning player to find Kit without coaching, do one errand, then approach the square from the opposite lane and return to him. Note the first wrong turn, when the tavern becomes identifiable, when the resident becomes recognisable, and whether the player can explain the compass heading. Where needed, adjust the existing road edge, doorway silhouette, resident pose or contrast from an existing practical light. Test one change at a time before adding markers or more emitters. This follows the owner’s playtest feedback while preserving the moonlit art direction. [Owner playtest brief][route]

**Check the opening combat alongside the late hub.** The shared combat timeline calibrates downward and upward contact to 100 ms and 50 ms into the stroke on a frontal 1.2 m skeleton witness. That precision makes a useful baseline. A moving target viewed on a slowly presenting display is a different test. For the next combat-feel pass, use one skeleton and one sword, with frontal, oblique and retreating approaches. Compare the visible blade, warning, accepted hit or parry, sound and feedback event on the same exchange. This will distinguish a contact rule problem from a late-presented cue before anyone retunes damage or timing. [Shared combat timeline][combat] · [Owner’s combat direction][combatroad]

**Give the preparations a visible payoff.** The ward lesson, lantern fitting and mill or shore preparation give Bellwether reasons to exist. Choose one existing service per test trip. Have the player explain what they gained, revisit the provider after a reload and recover the next lead in Directions. For a later dungeon, a small trial in which the player positions the reflector, sees a blocked or opened optical path, earns progress and returns with it would test the game’s distinctive use of RT. Keep puzzle truth in shared world-space simulation so settings and display noise cannot alter the answer. [Directions and progression][directions] · [Optical design][lightpillar]

**Make the compass readable on demand.** The Android view is intentionally passive and excluded from accessibility traversal. For players who struggle to read the illustrated card at HUD size, try showing a coarse textual heading when they open the existing Directions panel. Check whether someone can orient from the river fork with the device held naturally. An on-demand heading also avoids a spoken update on every turn. This is a design option, pending the basic handoff and turn-response checks. [Compass view][accessible] · [Directions][directions]

**Listen on the primary device.** The team already has process-output evidence for Windows speech against the default score, a volume control check, and caption fallback for lines without an admitted take. A useful next check is one full conversation on the handset speaker at the hearth and one exterior conversation near the mill. Record missing first syllables, loss of intelligibility, subtitle timing, competing action prompts, and which line to adjust. Preserve the existing voices and change the mix only where a listener identifies a problem. [Windows dialogue measurements][audio] · [Voice and caption scope][notes]

## Codebase, assets and organisation

| Observed structure | Recommendation and example |
|---|---|
| **Good architectural seams already exist.** Shared 60 Hz simulation, coherent input publication, fixed semantic feedback transport, campaign persistence and the simulation-to-render adapter give Android and Windows a common model. Pocket Audio Core has a pinned ownership boundary. [Contracts][contracts] · [CMake targets][targets] | Grow those interfaces with the game. For example, let the simulation own a newly earned expedition state and have each platform render its prompt. Test a second chapter using the same capability before considering a standalone engine package. |
| **Four large implementation files concentrate ownership.** `DiagnosticWindow.cpp` has 14,938 lines, `PresentableTinyRtScene.cpp` 11,561, `MainActivity.java` 10,011 and `android_probe_bridge.cpp` 9,166. The Windows entry point includes capture and campaign-validation implementations in the same translation unit as ordinary gameplay. On Android, compass visibility is conditioned by several separate menu/lifecycle flags. [Windows inclusions][includes] · [Android HUD policy][hudpolicy] | Extract one responsibility on the next relevant change. On Windows, give a capture runner an explicit interface to scene control. On Android, lift one HUD presentation policy into a small testable input model, keeping lifecycle and surface ownership in their current thread. Verify pause, death, overlays and resize through the ordinary entry points. File length alone does not justify a rewrite. |
| **Audio asset admission repeats facts across languages.** A single tavern take’s hash is stored in Gradle and C++, its ID appears in the Java roster, while the 1.8 PowerShell release policy already reads the owner intake. [Gradle pins][pins] · [Native pins][nativepins] · [Java roster][javaroster] · [Release policy][releasepolicy] | Use the admitted manifest to derive platform roster data at build time. Keep an independent final package verifier and per-platform file requirements. First prove identical output for the existing five residents and 26 takes, including caption-only and intentionally missing optional recordings. |
| **Art recipes have an implicit library.** Of 43 tracked `author-bellwether-*.py` scripts, 35 reference `author-bellwether-mill-works.py` and 31 reference the mill-crossing recipe. Tavern windows and house fronts execute those files through `runpy` to get shared functions. Parent hashes and source surveys already protect provenance. [Tavern recipe][recipe] · [House fronts][houses] | For the next prop or frontage, extract only the GLB and geometry helpers those two consumers need. Preserve old recipe inputs and immutable receipts. Compare output hashes where the toolchain is deterministic, then check materials, collision and camera-matched RT output. |
| **Evidence is valuable but dominates navigation.** Of 13,424 tracked paths, 10,445 are under `docs/evidence`. Unique Git blobs in that subtree account for about **267.72 MiB** of uncompressed Git object contents at this revision. This excludes external LFS payloads and measures neither clone transfer nor reclaimable disk space. The performance ledger still opens by describing 1.7 as unfinished, while the README has its publication receipt. [Ledger opening][ledger] · [Release summary][readme] · [Storage policy][storage] | Put a short current-status table at the top of the existing roadmap or ledger. List feature, source/package identity, platform/backend, ordinary or fixture route, and remaining question. Link receipts from it. Preserve archives, failed runs and unique captures. New readers should reach the current answer without reconstructing the history. |

**World streaming and reuse.** The region planner already distinguishes preparation, residence and retirement, budgets preparation bytes and keeps geometry pinned when its ray contribution is unknown. Use a future Abbey doorway as a small second consumer. Approach, turn back during preparation, return through the doorway and inspect a reflection or shadow cast by geometry outside the camera. Record peak bytes and the ownership fence before declaring the region disposable. That would test both reuse and the visual contract at a real gameplay boundary. [Region contract][regions] · [Renderer contracts][contracts]

**Release and reporting.** The guarded packager checks pinned assets, and the licence scope distinguishes original engine code from game assets and Pocket Audio Core. An engine distribution would need its own clean manifest and a redistributable example scene. The existing benchmark already supports separate private and public consent. Keep its build identity, settings and metric labels intact when comparing hardware. Screenshots and submissions should keep their existing opt-in path. [Licence scope][licence] · [Asset provenance][licenses] · [Package verification][releasepolicy] · [Benchmark modes][readme] · [Submission contract][perms]

The automated suite is substantial. The audited inventory contains 190 C++ files under `tests` and 78 Java test files under Android’s test tree. The workflow includes Android build/lint, three host compilers, selected sanitizers and Vulkan-enabled CPU fixtures. It caught an interaction that the focused compass check missed. For the next feature, spend the additional test budget on a cross-feature journey, an artifact-level check and one representative device interaction. [Workflow][workflow] · [Validation guide][validation]

## Suggested order of work

| Milestone | Concrete exit condition |
|---|---|
| **Resolve the reviewed branch** | Legacy and compass-owned saves both pass the full session suite. One ordinary acquired compass survives a reload and a second errand. The atlas decodes from the delivered APK and Windows resources. |
| **Accept the hub’s return loop** | Copied lookout save → Kit → tavern → one service → return from another direction → reload. Capture wrong turns, prompt mistakes and speech overlap, plus ordinary frame presentation on the exact Android and Windows builds. Keep physical hand-play evidence distinct from scripted coverage. |
| **Isolate the two platform risks** | Independently record the Windows Query idle/movement outcome by driver, and the Android full-route display/thermal baseline. Where further phone optimisation is authorised, keep or reject one fire-visibility hypothesis against that baseline. |
| **Make the next feature cheaper** | Use one manifest-derived roster or shared authoring helper in real production work with identical existing content. Later, use one compact dungeon mechanic to prove the next reusable engine capability. |

**Review boundary.** The audit used source inspection, Git tree and LFS metadata, asset-header/hash checks, existing CI logs, recorded device and package receipts, and visual inspection of saved player-view images. It did not execute a build, test, game, device install or benchmark. The project checkout was read-only. The report is the only deliverable written. Historical performance numbers remain attributed to their original artifacts.

[pr]: https://github.com/Samfa12-tech/The-Horde-RT-demo/pull/84
[release]: https://github.com/Samfa12-tech/The-Horde-RT-demo/releases/tag/v1.7.0
[mainci]: https://github.com/Samfa12-tech/The-Horde-RT-demo/actions/runs/46605023112
[sanjob]: https://github.com/Samfa12-tech/The-Horde-RT-demo/actions/runs/46605404823/job/142496797123
[androidjob]: https://github.com/Samfa12-tech/The-Horde-RT-demo/actions/runs/46605404823/job/142496796599
[vulkanjob]: https://github.com/Samfa12-tech/The-Horde-RT-demo/actions/runs/46605404823/job/142496797073
[gccjob]: https://github.com/Samfa12-tech/The-Horde-RT-demo/actions/runs/46605404823/job/142496797118
[clangjob]: https://github.com/Samfa12-tech/The-Horde-RT-demo/actions/runs/46605404823/job/142496797188
[msvcjob]: https://github.com/Samfa12-tech/The-Horde-RT-demo/actions/runs/46605404823/job/142496797343
[run]: https://github.com/Samfa12-tech/The-Horde-RT-demo/actions/runs/46605404823
[route]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/docs/ROADMAP.md#L111-L117
[gate]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/docs/ROADMAP.md#L290-L306
[contracts]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/docs/AGENT_ENGINE_CONTRACTS.md
[targets]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/CMakeLists.txt#L210-L261
[dispatch]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/src/vulkan/raytracing/PresentableTinyRtScene.cpp#L11022-L11059
[readme]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/README.md#L5-L15
[pair]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/docs/evidence/2026-11-28-bellwether-ordinary-pair/receipt.json
[overview]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/docs/ROADMAP.md#L35-L47
[compassreceipt]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/docs/evidence/2026-12-01-kit-compass/receipt.json
[handoff]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/src/gameplay/simulation/GameSimulationDialogue.cpp#L856-L876
[engineproduct]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/docs/ROADMAP.md#L346-L357
[lightpillar]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/docs/ROADMAP.md#L359-L369
[checkpoint]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/src/gameplay/campaign/CampaignCheckpoint.h#L105-L112
[capture]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/src/gameplay/simulation/GameSimulationCampaign.cpp#L222-L245
[hearthassert]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/tests/CampaignSessionTests.cpp#L145-L151
[archivefixture]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/tests/CampaignSessionTests.cpp#L375-L389
[millfixture]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/tests/CampaignSessionTests.cpp#L435-L453
[forestassert]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/tests/ForestDressingTests.cpp#L1705-L1725
[cifetch]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/.github/workflows/shared-simulation-host.yml#L45-L102
[draw]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/android/app/src/main/java/com/samfa12/hordelanternrt/KitCompassView.java#L75-L89
[hudtest]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/android/app/src/test/java/com/samfa12/hordelanternrt/KitCompassHudTest.java#L49-L83
[resource]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/src/platform/windows/HordeLanternRT.rc.in#L7
[query]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/docs/evidence/2026-11-28-windows-rayquery-entry/receipt.json
[crashroadmap]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/docs/ROADMAP.md#L290-L294
[savetime]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/src/gameplay/campaign/CampaignPlaySession.cpp#L96-L102
[selectsave]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/src/gameplay/campaign/CampaignSlotSelection.h#L8-L21
[androidselect]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/android/app/src/main/java/com/samfa12/hordelanternrt/CampaignMenuState.java#L56-L65
[tietest]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/tests/CampaignPlaySessionTests.cpp#L852-L860
[winatlas]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/src/platform/windows/WindowsCompassHud.cpp#L44-L85
[wincaller]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/src/platform/windows/DiagnosticWindow.cpp#L3597-L3613
[hearthperf]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/docs/PERFORMANCE_EXPERIMENT_LEDGER.md#L35-L40
[stageperf]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/docs/PERFORMANCE_EXPERIMENT_LEDGER.md#L66-L78
[fireperf]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/docs/PERFORMANCE_EXPERIMENT_LEDGER.md#L42-L46
[firecode]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/shaders/raytracing/include/rt_lighting.glsl#L1114-L1148
[home]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/docs/ANDROID_RT_DEVICE_COMPATIBILITY_RECORD.md#L5225-L5258
[windowsviews]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/docs/evidence/2026-12-01-bellwether-taproom-windows/receipt.json#L3-L94
[market]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/docs/evidence/2026-11-29-bellwether-market/receipt.json#L157-L165
[materials]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/src/vulkan/raytracing/PresentableTinyRtScene.cpp#L9936-L9959
[upload]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/src/vulkan/raytracing/PresentableTinyRtScene.cpp#L10061-L10071
[abi]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/src/vulkan/raytracing/RtSceneAbi.generated.h#L12-L22
[negative]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/docs/PERFORMANCE_EXPERIMENT_LEDGER.md#L89-L97
[streetimage]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/docs/evidence/2026-12-01-bellwether-taproom-windows/street-views.jpg
[lookoutimage]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/docs/evidence/2026-11-29-bellwether-arrival-readability/player-views.jpg
[phoneimage]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/docs/evidence/2026-12-01-kit-compass/phone-hearth.jpg
[directions]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/src/gameplay/campaign/LookoutObjective.h#L113-L204
[audio]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/docs/evidence/2026-11-29-bellwether-dialogue-level/receipt.json
[notes]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/docs/SHOWCASE_ALPHA_1_8_0_RELEASE_NOTES_DRAFT.md
[includes]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/src/platform/windows/DiagnosticWindow.cpp#L10651-L10661
[hudpolicy]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/android/app/src/main/java/com/samfa12/hordelanternrt/MainActivity.java#L6080-L6099
[pins]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/android/app/build.gradle#L185-L222
[nativepins]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/src/audio/BellwetherVoiceFixture.h#L19-L28
[javaroster]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/android/app/src/main/java/com/samfa12/hordelanternrt/ChapterVoiceAssets.java#L54-L67
[releasepolicy]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/tools/horde-1.8-release-asset-policy.ps1#L1-L25
[recipe]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/tools/author-bellwether-tavern-front.py#L23-L29
[houses]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/tools/author-bellwether-house-frontages.py#L16-L26
[ledger]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/docs/PERFORMANCE_EXPERIMENT_LEDGER.md#L1-L14
[storage]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/docs/AGENT_VALIDATION.md#L137-L150
[workflow]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/.github/workflows/shared-simulation-host.yml
[validation]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/docs/AGENT_VALIDATION.md#L7-L19
[combat]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/src/gameplay/CombatTimeline.h#L6-L25
[combatroad]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/docs/ROADMAP.md#L336-L340
[regions]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/src/world/streaming/RegionStreaming.h#L18-L69
[licence]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/LICENSE_SCOPE.md
[licenses]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/ASSET_LICENSES.md
[perms]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/src/reporting/PlaytestSubmission.h#L27-L55
[accessible]: https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/bb715f482371db407370c75080698c62db02db08/android/app/src/main/java/com/samfa12/hordelanternrt/KitCompassView.java#L30-L49

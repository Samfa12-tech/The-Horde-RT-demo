# Windows Bellwether replay

The hidden Windows Debug replay passed all 39 checks in **300.125 seconds** with the **315-second limit** intact. The complete timing control passed the same checks in 336.078 seconds and missed the limit. The two runs used the same copied Lookout seed and runtime asset bytes, the RTX 5050 Laptop GPU with driver 621.47, and Vulkan RayTracingPipeline at 1232×803 for both dispatch and output. The original audit recorded 335.359 seconds on a different exact build and asset roster. [Hashes and receipts](windows-route.json) · [Original audit](../2026-12-02-compass-audit/receipt.json)

The hidden runner originally presented an extra frame every ten fixed steps during the return to service resident imports between waypoints. The revised runner presents those extra frames every 15 ticks, or one quarter-second of simulation. It keeps the initial 60-tick cadence, all 60 Hz simulation steps, and all explicit waypoint, checkpoint, readiness and capture presentations. Ordinary gameplay uses its existing frame scheduling. The wall-time change measures a smaller automated presentation workload.

| Measurement | Ten ticks | Fifteen ticks |
| --- | ---: | ---: |
| Wall time from process launch through exit | 336.078 s | 300.125 s |
| Moving fixed steps | 38,789 | 38,789 |
| Moving fixed-step CPU wall time | 86.261 s | 84.876 s |
| Stationary fixed steps | 8,783 | 8,783 |
| Stationary fixed-step CPU wall time | 57.967 s | 56.648 s |
| Periodic presentation calls | 3,922 | 2,670 |
| Periodic presentation wall time | 107.113 s | 75.682 s |
| Explicit presentation calls, including readiness polls | 401 | 407 |
| Explicit presentation wall time | 12.651 s | 12.950 s |
| Sampled frame CPU cycle / player skin | 119.338 / 92.403 s | 88.237 / 66.640 s |
| Sampled GPU RT time | 52.795 s | 38.175 s |
| Inclusive walks | 196.212 s | 164.837 s |
| Inclusive simulation waits, including dialogue | 68.083 s | 65.484 s |
| Campaign pump, including load preparation | 24.039 s | 23.660 s |
| Longest campaign pump call | 17.962 s | 17.657 s |
| Inclusive presented-readiness polls | 19.872 s | 19.569 s |
| Native menu commands | 0.355 s | 0.352 s |
| Catalogue poll sleeps | 0.279 s | 0.280 s |
| Capture drain, readback and PNG write | 4.417 s | 4.476 s |

Walk and dialogue wait totals include the fixed steps and presentations they call. Readiness polls include campaign pump and presentation work. Player skin is part of the sampled CPU cycle, and GPU timestamps can overlap CPU wall time. The first Lookout presentation came at 59.078 and 57.109 seconds respectively. The runner uses staged fixed input and captures on a hidden HWND. These timings describe that test workload.

Both runs retained foreground continuity and completed all 45 resident handoffs in the same order with the same source and destination and a prefetched resource every time. Resident handoff median, p95 and longest rose from 7.94, 19.07 and 23.92 ms to 8.70, 23.08 and 39.16 ms. All 41 named PNG files match byte for byte across runs, including the roost alert and settled hen files that share the same image. All 13 joined capture receipts record successful RT presentation at matching simulation ticks, extents, TLAS instance counts and 60 Hz skin cadence. Their cumulative skin update counts reflect the differing presentation workloads. The identical captures cover the scripted witnesses, including the rag reload, both eastern services and the paid mill-stamp return.

Three later attempts are excluded from the comparison because foreground continuity failed. The two village-life attempts ended after 21 and six recorded checks. The isolated unchanged baseline ended after 31 checks during the rag return, with the player 0.318 m from an intermediate station and foreground loss also recorded. The same station had already been reached earlier in that run. Both complete replays passed the rag delivery using the original route. The failed attempt did not establish a collision defect.

The native Windows campaign menu suite passed all 67 checks. The rebuilt Bellwether shell suite passed native placement, material and rollback. The private run folders retain the copied seed and binary, raw timestamped logs, capture images and joined frame receipts under `C:/Dev/playtests/horde-bellwether-current/windows-315-acceptance`.

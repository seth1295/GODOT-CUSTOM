# Native Voxel Tools 05: Windows acceptance

Native build revision: e2d413744a4954d7ce646837f0db86cd5151bd48. Foundation: 769437e83d11b24d989ca587ce0c66596ef9626a. The full editor and matched debug template were built with module_mono_enabled=no and four compile workers. Source-only review and packaging changes after this build are non-native.

## Verified

* 99/99 original native tests completed in Forward+ Vulkan on the RTX 2080. All 14 editor acceptance cases, both export cases and the single warmed benchmark suite passed. Five intentional diagnostics are pinned to the exact upstream negative test and message; all other errors or missing result markers fail.
* Original 200 m x 200 m pad, 1025 x 1025 source elevation, original photographic soil and native 10/20/25 cm voxel profiles. The 49-point 10 cm collision comparison had 2.594 mm maximum error, 0.891 mm RMSE. Original walk/sprint/jump, dig/fill, player exclusion, cross-chunk trench, intact cavity roof, traversal, standing on fill, fresh restart and reset passed.
* Paired SDF/material transactions exercised 27 distinguishable IDs across the three block axes. 13 writer and 6 fresh-process checks passed, including actual streaming eviction, unavailable read and recovered data. All 16/16 saved blocks from the original GDExtension QA SQLite were byte-identical when decoded and reserialized.
* Real Island 09 NativeTerrain archive: 320 samples at LOD 0/1; Float32 error 0.00000000 m and SDF16 maximum 0.00761199 m (format bound 0.00763063 m). Both were compared bit-for-bit to the format oracle. Heightfield and voxel spacing are independent.
* Actual mixed-LOD image: 319 visible meshed blocks, 134 transition blocks, 15 distinct nonzero masks, 0 recomputed disagreements; calibrated uncovered pixel count 0 in the central 800 x 450 region (1600 x 900). This tests one site and camera, not every conceivable LOD view.
* The original upstream GPU-vs-CPU normals test initially found an actual CPU RGB / RGBA atlas mismatch. Corrected to opaque RGBA8 without weakening the comparison; the enhanced byte-layout check and original comparison passed. Earlier unsuccessful diagnostic run preserved in evidence/runtime-e6ac25202.
* The actual non-Mono Windows export booted and repeated the 20 cm surface-fidelity checks, excavation/fill, collision and player safety. Standard PE32+ imports and the zero CLR directory were checked in addition to opening the executable. The engine does not load a Voxel Tools extension DLL.

## Warmed performance

One 1600x900 Forward+ Vulkan process, no vsync. Each pitch ran the same sinusoidal camera route following 15 s warm-up, then at least 45 s measured with repeated alternating material edits. Frame times are wall times, not isolated GPU timings. Separate startup/restart functional tests do not contribute.

| Pitch | Frames | Measured s | Mean FPS | P50 ms | P95 ms | P99 ms | Worst ms | Edits | VRAM MiB |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 10 cm | 3513 | 45.00 | 78.06 | 12.71 | 15.47 | 18.80 | 42.62 | 23 | 460.3 |
| 20 cm | 3823 | 45.01 | 84.94 | 11.94 | 13.99 | 17.41 | 33.99 | 23 | 456.2 |
| 25 cm | 4047 | 45.00 | 89.93 | 11.11 | 13.33 | 16.27 | 38.65 | 23 | 453.4 |

Power and unrelated background workloads were not measured or controlled. No permanent fidelity or power changes were made. These observations apply to this editable pad and machine, not full-island production workloads.

## Handover

Windows handover: D:\GROK\GODOT-CUSTOM-05\handover\NativeVoxel05-e2d413744. Open play/VoxelTools05.exe with its adjacent PCK to play, or point engine/godot.windows.editor.x86_64.exe at the project in D:\GROK\GODOT-CUSTOM-05\engine\misc\voxel_tools_05\demo. The full editor, template, console companions, playable export, actual logs, captures, checksums, build revision, per-test results and benchmark metrics are in the handover. See REVIEW.json for the machine-readable manifest and exact PE dependencies.
The checked-in README.md and DATA-FORMAT.md/CONSUMERS.md cover source provenance, reproduction, stage mapping, calling conventions, lifecycle and compatibility. NOTICES.md identifies original third-party work. Generated binaries, caches, elevation archives and photographic images remain outside Git.

**Limits:** no global island simulation, new geological catalogue, integrated water/physics simulation or seamless distant heightfield renderer is implied. The terrain stores paired SDF and IDs; external owners coordinate scheduling and cross-store transactions. Single-writer LOD0 patch transactions do not provide a world-wide ACID snapshot. Bounded legacy-fixture tests do not establish all versions/platforms or arbitrary custom serializations.

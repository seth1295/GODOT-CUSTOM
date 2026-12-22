# Commission 09: measured acceptance

## What ran

The Windows editor and non-Mono debug export template both identify as Godot **4.8.stable.custom_build.8b7f0ad3b**. Native build commit: 8b7f0ad3b0441aa8ab42e121178d4210b567b0e5. This includes accepted GODOT-CUSTOM main 9f6a8f0a75a009644046246d05b30eb2ea1221fc (including native voxel support from 05). The source lab was d22ddc6d0bd7704a8b5a91c335e37163c0737bfe. Commit fe68a45f9 changes a GDScript constructor in a test fixture, not compiled engine code. The editor opened the normal demonstration project; the Windows-exported executable loaded the same scene and rendered it on an RTX 2080 with Forward+ Vulkan at 1280 x 720, without .NET. Both exited successfully.

| Check | Measured result |
|---|---|
| Original environment tests | 15 of 15 passed |
| Comparison to original GDScript simulation | 3,613 component/field checks; zero failures |
| Clock and resource persistence | Fixed-tick and save/resume checks passed |
| Inherited registrations | Native voxel set/get round trip, Botanica catalogue and terrain/ocean registration checks passed. This is a smoke test, not a repeat of the full 05 suite. |
| Sky and cloud rendering | 30 native captures, each matched to the same case/preset in the source lab. Across the 30 pairs, the largest full-image mean absolute RGB-channel error was **0.304 on a 0-255 scale**. This average does not rule out isolated larger differences and is not a physical accuracy metric. |

[Side-by-side source and native exported frames](review/sky-pairs.jpg) show sunrise, night, heavy rain and thunderstorm. Both retain the silhouetted ridge against the bright sunrise horizon, the stars and very dark ground at night, and the reduced ridge contrast under rain. [Comparison per image](review/capture-comparison.csv).

## Performance

[All 30 measured rows](review/benchmark_native.csv) are from one launch of the **export**: ten different environments x three quality settings, 5 seconds of warmup and at least 20 seconds measured per configuration. Frame percentiles use wall-clock intervals and are distinct from viewport GPU timings. The suite completed in 786.266 seconds. No settings were lowered and the machine's power settings were left as found. The owner reported low-power operation; these timings are provisional, not targets or a matched A/B speed comparison.

| High-quality case | GPU mean (ms) | Frame interval p95 (ms) |
|---|---:|---:|
| Clear | 14.291 | 32.612 |
| Sunrise | 29.392 | 55.118 |
| Overcast | 26.873 | 68.222 |
| Night | 11.041 | 18.646 |
| Thunderstorm | 21.117 | 34.591 |

Per-configuration mean GPU time ranged from 9.921 ms (low/night) to 29.392 ms (high/sunrise). Cloud shells, streaking and near-horizon banding remain limitations of the original representation. The native port does not add global atmospheric microphysics. See [API, source mapping, reproduction and limits](README.md).

## First-import exception

The first pristine preflight import completed asset scanning but terminated during editor teardown with a null singleton in EditorNode::is_cmdline_mode (Windows 0xC0000005). Warm re-import, a fresh copy of the same project, a fresh empty control, and the final staged import all exited 0. The isolated first exit is recorded, **not claimed fixed**. Negative and positive logs are both in the handover.

## Handover and incremental builds

Local complete handover: D:\GROK\GODOT-CUSTOM-09\handover\NativeAtmosphere09-8b7f0ad3b. Run export\NativeAtmosphere.exe to launch the packaged demo. The folder includes matched editor/console and template/console, exported exe/PCK, project source, logs, raw full-resolution captures, per-case timing CSV, run.json and SHA256SUMS.txt. Large binaries and captures are not committed.

The build worktree is D:\GROK\GODOT-CUSTOM-09\engine. Its bin\obj, .sconsign5.dblite and bin outputs remain intact. Editor and debug template used platform=windows arch=x86_64 optimize=speed debug_symbols=no module_mono_enabled=no angle=no d3d12=no accesskit=no voxel_sqlite=yes, maximum four compile workers. The editor used voxel_tests=yes, template_debug voxel_tests=no. The optional shared content cache was read-only; it did not acquire the new objects. Incremental builds must use SCons to re-evaluate the dependency database against the new revision/configuration; the published binaries have not been validated with any subsequent module changes.

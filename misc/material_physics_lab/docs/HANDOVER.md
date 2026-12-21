# MaterialPhysicsLab — local build and verification
Starting canonical engine: 5d4f0dbdf33bc019e39ab6d6b0b6a0a4785fb8a2, integration/botanica-native-terrain. Workspace D:\GROK\MaterialPhysicsLab. Intended PR base is that integration branch, not main. The source worktree is engine; output binaries, archives, fixture DBs and scenes prepared for manual use reside outside it. This document describes the procedure, not a claim that each gate has already passed.

From a visible PowerShell in the lab workspace:
```powershell
python .\engine\misc\material_physics_lab\scripts\build_verify.py --root D:\GROK\MaterialPhysicsLab --phase native
python .\engine\misc\material_physics_lab\scripts\build_verify.py --root D:\GROK\MaterialPhysicsLab --phase package
```
For the original inherited-engine check, run --phase baseline against the untouched pinned worktree after building its .NET editor. Structured status goes into qa\job-status.jsonl; each command has a separate labelled log. Development build flags: platform=windows arch=x86_64 module_mono_enabled=yes d3d12=no accesskit=no optimize=speed debug_symbols=no -j4. Editor and both templates must use identical source revision and module configuration. Native solver tests build serially with MSVC. No sim-accuracy/mesh/lighting settings change based on results from one power state.

Only report stages with affirmative evidence:
1. qa\base-commit.txt, baseline-compile.exit (zero), baseline-inherited.log with INHERITED_OK after loading live Minamo, Botanica, the real Island09 provider and actual Voxel Tools.
2. qa\feature-commits.txt and git status --short, actual branch + revisions. Source paths modules\material_physics and misc\material_physics_lab.
3. qa\native-tests.log. Includes conserved mixtures, suspended motion and restart, support-limited clay vs loose sand, pressure, conductance, controlled sediment shear, compaction, parallel/serial, cold pages, SQLite CAS, abnormal separate-process shutdown, pile fixtures and per-domain benchmarks. A pile forming is not by itself a validation of a material model against laboratory data. Report the measured surface/runout and remaining discrepancies.
4. qa\feature-inherited.log and qa\typed-csharp.log. Real gameplay QA must additionally print MPL_TYPED_REAL_LEASE=True and MPL_REAL_EVICT_RELOAD. Check the output rather than just the process exit code.
5. qa\real-island-edit.log, real-island-reload.log, real-stations-edit.log, real-stations-reload.log. Real archive in place, real editable voxel/collision and physical/geometry ownership. Original immutable archive is not copied or written.
6. qa\captures\review-* contains original before/after PNGs and per-frame metrics. Two live.avi sequences are requested. Inspect actual imagery and the metrics, not generation status alone. The geology shown on Island09 is controlled material assignment keyed to existing catalogue IDs for this standalone test, not a full environmental coupling.
7. Windows templates/editor/console/GodotSharp and attribution go into dist. dist\SOURCE-REVISION.txt, both export logs, both unambiguous managed smoke outputs, and runnable examples under out\debug and out\release. A debug game alone is not a delivered engine. Keep the full GodotSharp folder beside the editor executables.
8. Submission: open a PR only once reviewable on the actual canonical integration target and approved source is available remotely. Never merge automatically. If publishing fails, report the exact remote failure and commit IDs, retain the branch.

Manual tools: Mouse captures view, WASD moves, F2 changes inspection flight/walking, left/right excavate/deposit, M+click wets, C+click compacts, ] selects deposit class, Tab advances the ten stations, V probes material state, F5 saves. Data and diagnostics are real; debug text and rendered marker never own material mass. No modifications to other labs, immutable terrain or survival game.

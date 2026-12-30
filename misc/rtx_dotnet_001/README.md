# Assignment 001 — NVIDIA RTX / Godot .NET integration

**Status: incomplete engineering checkpoint; not acceptance-ready.** No integrated
RTX binary, C# runtime validation, export or rendering performance is claimed.

## Source provenance

- Required baseline: c41a7292e9860d577225f68284f19adb23ff41cb (4.8 stable).
- Baseline root: 1c7d4f56cb595d1539953e0bf9349c55721eb1ac (parentless snapshot).
- NVIDIA source: https://github.com/NVIDIA-RTX/godot/tree/nvidia-pt-dlss
- Pinned tip: 49a825dc52c0f1892ff5ce5cdbbe7572c638d41a (4.8 dev).
- NVIDIA upstream foundation: c3e6b2c09354 (2026-06-23).
- NVIDIA commits dated 2026-11-02:
  - 86615303daef76ee05351149e230aa22b2583605: infrastructure and miscellaneous; not imported.
  - 9b854bebc2d267fa0f8f252dee1b9719ee425f48: dependencies; imported with additive notices.
  - 49a825dc52c0f1892ff5ce5cdbbe7572c638d41a: renderer; source port reconciled and compiled in targeted probes, see checkpoint 02.
- Git merge-base returns exit 1: there is no shared reachable commit ancestry.
  Do not merge with --allow-unrelated-histories or replace the renderer wholesale.

## Workspace and source port

Canonical D:\GROK\NativeWorldEngine is read-only for this assignment.
Independent clone D:\GROK\RTX-DotNet-Assignment001, branch
integration/nvidia-rtx-dotnet. The NVIDIA remote was fetched only in this clone.
An experimental detached worktree D:\GROK\RTX-DotNet-Assignment001-port
was used to reconcile the three-way source port. Initially 264 files applied
cleanly and 30 were unmerged (historical renderer-conflicts.txt). All conflicts
and two moved test/editor paths have now been resolved; see checkpoint 02.

The baseline is 4.8 stable, requires .NET 10 and already contains RD ray-tracing
primitives. NVIDIA's fork is 4.8 dev and its Mono global.json specifies .NET 8.
Use the baseline's .NET 10 bindings and preserve the existing RD interfaces.
Preserve the opt-in Minamo transparent back/front face pass in
render_forward_clustered.cpp (30 added lines and one removed baseline line).
RTX must be optional, and raster Forward+ and Compatibility must continue to
render when the feature is disabled or the runtime/device does not support it.

### Material physics scope discrepancy

The baseline has no modules/material_physics directory. Its separate branch
origin/feature/material-physics-export-validation at 5a1b144b10 contains 12
module files and tested managed export work, but is not an ancestor of baseline
main. That branch lacks the subsequently merged native voxel/atmosphere modules.
Importing its entire tree or reverting to it would remove accepted modules.
The five original material-physics commits were cherry-picked with provenance.
A native voxel adapter now compiles; live terrain verification remains required.
No existing baseline module was removed.

### Dependency and licensing record

The dependency source patch applies except thirdparty/README.md context; the
FAST noise attribution and Streamline section were inserted without replacing
the existing file. The baseline COPYRIGHT.txt was extended with EA's BSD-3
clause and NVIDIA Streamline MIT/Expat entries. Original source notices and
vendor whitespace are retained. Streamline header version is 2.10.0. No
proprietary binaries have been copied or redistributed. Before packaging,
obtain the compatible official Streamline SDK runtime; record hashes and its
separate DLSS/NGX redistribution terms. Do not assume MIT headers license the
DLSS binaries. Optional Aftermath must remain disabled unless dependencies and
their licensing are explicitly validated.

References:
- https://github.com/NVIDIA-RTX/Streamline
- https://github.com/NVIDIA-RTX/Streamline/blob/main/docs/ProgrammingGuide.md
- https://docs.godotengine.org/en/stable/engine_details/development/compiling/compiling_with_dotnet.html

## Windows .NET build

Observed workstation: RTX 2080, 8192 MiB VRAM, driver 621.14, Python 3.12,
SCons present, .NET SDK 10.0.400. Use MSVC x64 and Windows SDK as selected by
SCons. The existing 05/09 documented configuration uses four compile workers,
Vulkan, no D3D12, ANGLE or AccessKit. Keep identical configuration for matched
baseline and integrated comparisons. D3D12 is an explicit optional build flag
and needs its own dependency and rendering tests.

Run from the independent source root (not canonical):
```powershell
python misc/rtx_dotnet_001/build_windows.py --dry-run
python misc/rtx_dotnet_001/build_windows.py --scons-preflight
python misc/rtx_dotnet_001/build_windows.py --stage all
# Integrated source build with optional Streamline:
python misc/rtx_dotnet_001/build_windows.py --stage all --streamline
```

The driver enables Mono, native voxel SQLite and editor tests, generates glue
with the exact built editor, invokes the baseline assembly builder, and builds
matching debug and release templates. It uses private NuGet caches and a local
package feed under .rtx-build, and uses the editor self-contained marker.
No global NuGet source is registered. For an isolated C# QA project, supply a
project-local NuGet.Config mapping Godot.* packages to that local feed and other
dependencies to nuget.org. Verify restored package versions and generated
native classes before testing. Use identical version-status options at each
stage. All commands, exits and logs are recorded under .rtx-build/logs.
The driver command plan and SCons dry-run passed. Targeted native compilation
has also passed; full editor linking, bindings and managed restore remain unverified.

## Verification gates before final acceptance

1. Reconcile all candidate conflicts; port moved editor/test files to their
   actual locations; review upstream miscellaneous changes individually.
2. Confirm dependency/shader compiler builds and verify API feature flags,
   GPU capability, unavailable runtime fallback and conventional rendering.
3. Port material physics against current native voxel interfaces; preserve
   prior documentation and credits. Verify both existing and newly exposed
   ClassDB APIs in generated C# assemblies.
4. Compile editor and both templates; create a minimal engine QA C# project,
   compile and run, invoke native classes, export debug/release, run independently.
5. Replay Minamo tests/demo, Botanica, NativeTerrain, Voxel Tools suite
   (misc/voxel_tools_05/run_acceptance.py), atmosphere demo/tests and material
   physics acceptance. Preserve negative diagnostics and raw exit codes.
6. Benchmark baseline and integrated builds on the same RTX 2080 with identical
   scenes, camera paths, resolution, driver, power mode, render settings,
   warmup and sampling windows. Record CPU and GPU frame times separately,
   RAM/VRAM, frame interval percentiles, renderer mode and hardware capability.
   Compare integrated RTX off/on independently from raster baseline.
7. Capture genuine editor, C# run, RTX/native module demos and independent
   Windows export screenshots/videos. Archive raw evidence, build commands,
   manifest, version IDs and checksums into one final QA ZIP.
8. Keep the PR draft until all required tests and review artifacts exist.
   Do not merge or start gameplay work.

## Historical checkpoint 01 results

- Dependency applicability check excluding the adapted README: exit 0.
- Original renderer patch applicability and three-way checks: exit 1.
- Source preservation comparison versus baseline across Minamo, Botanica,
  NativeTerrain, Native Atmosphere, Voxel, Mono and custom Forward+ source:
  git diff --exit-code returned 0 on the deliverable branch.
- Windows build script command plan: exit 0.
- Streamline guard on the dependency-only branch: correctly rejects request.
- SCons editor graph dry-run with Mono enabled: exit 0 (not a compiler run).
- Full build, runtime tests, C# bindings/export, native regression tests,
  visual QA and performance benchmarks: NOT RUN. Prior 05/09 and material
  physics measurements are historical, not new acceptance evidence.


## Checkpoint 02 - source reconciliation and compilation

- Renderer port source commit: 9df6e29ee1c30c4f5afc669d093274d526c088db
  (cherry-picked onto the delivery branch). NVIDIA donor 49a825dc; original
  author L Sikkes. All 30 unmerged paths resolved; moved editor and visual
  shader tests adapted. Git whitespace check passed.
- Retained stable feature enum values, texture streaming, contact shadows,
  multiview, shader graph interfaces, Minamo water passes and conventional
  renderer fallback. Appended RTX flags rather than replacing stable ones.
- RTX-enabled .NET SCons dry-run passed. Actual targeted probes produced
  Vulkan driver, path tracing renderer and visual shader objects; the first
  RenderingDevice compile failed on enum declaration order. After correction,
  RenderingDevice, Forward+, engine startup and shader specialization sources
  compiled successfully. These are object-level results, not an editor link.
- Material physics restored from five original commits (through 5a1b144b10).
  Standalone original mechanics suite: 48 passed, zero failed; forced journal
  interruption and recovery passed. Native adapter and registration objects
  compiled. Historical material-physics export claims are not revalidated here.
- Native material physics callers must pass VoxelLodTerrain to lease, commit
  and replay. The adapter uses checked read_material_patch and
  commit_material_patch, TYPE IDs and metre SDF, converting to/from voxel units
  in the solver. It stages bounded ZXY reads, checks origin/spacing/alignment,
  and retains pending journal state if a patch commit fails. Multi-patch writes
  are not globally atomic; the owner must serialize terrain edits and replay
  pending journal operations. Legacy VoxelTool callers retain the INDICES
  path. Use a new world signature for native data; do not mix old databases.
  The lab now uses TYPE and a fresh native signature. Do not execute historical
  lab staging scripts that copy the old GDExtension into a project.
- Evidence is stored under the delivery workspace .rtx-build/logs and
  .rtx-build/material-core. Checkpoint ZIP is not final QA.
- Remaining gates: full editor and template build/link, managed assemblies,
  official Streamline runtime and license checks, RTX on/off and fallback
  runtime tests, live material-physics and all inherited module regression
  tests, managed demo/export, screenshots/video and matched benchmarks.
  D3D12 and Aftermath are disabled in the current Windows Vulkan configuration.

## Checkpoint 03 - QA preparation

The full Windows x64 integrated .NET editor build is executing in the detached
port worktree at f840fdcbcd26adf2de03112e31bada2908b12de8. Its full build log
is in that worktree at .rtx-build/logs/editor.log. A linked editor is not yet
available. The official pinned Streamline 2.10.0 archive was downloaded,
checksummed and reviewed for license/notice inventory. It remains local;
no proprietary DLLs are committed or executed. Operator acknowledgement of
the SDK terms is required before staging. No redistribution clearance claimed.

QA fixtures and reproducible test runners are under misc/rtx_dotnet_001/qa;
see its README for the exact commands, measured counter definitions, and
limitations. Three Python command plans (render, managed, runtime staging)
and the pinned runtime archive contents were validated. No runtime render,
GDScript/C# execution, exporter, regression or visual test is claimed from
these plans. The detached baseline at c41a7292 is reserved for a subsequent
identically configured build and is not used while integrated compilation runs.

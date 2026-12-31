# Assignment 001 QA fixtures (not acceptance evidence yet)

All fixture projects are engine-only and synthetic. No IslandGame gameplay.
Run after the exact integrated editor and templates have linked, using the
isolated worktrees and explicit artifact paths. Never benchmark while other
agents are building, recording, gaming, or using the GPU.

## Vendor runtime

The official Streamline **2.10.0** production SDK matches the pinned imported
header version. Source: https://github.com/NVIDIA-RTX/Streamline/releases/tag/v2.10.0.
The release archive was downloaded to the private delivery workspace:

```
.rtx-build/vendor/streamline-2.10.0/streamline-sdk-v2.10.0.zip
SHA256 b0cc810c86b0335d4fd76a02d35fff53e528d2fb66c29860565130f76c9383b0
```

The archive includes Streamline MIT notices and separate DLSS/NGX and Reflex
terms. The RTX SDK agreement allows incorporation of object code into an
application with additional functionality, subject to its conditions; do not
distribute the SDK standalone, relicense proprietary runtime code, or omit
required notices/terms. The supplement requires NVIDIA notification before
commercial release involving DLSS or NGX. The original notice text was
extracted locally to the vendor notices directory. No legal acceptance or
commercial distribution approval is asserted by this engineering record.
An authorized operator must review/accept terms before staging/using runtime
DLLs. Keep all SDK archives and runtime DLLs out of Git and final evidence ZIP.
Verify production binary signatures with Get-AuthenticodeSignature and retain
the result locally before launching. Do not use development plugins.

```powershell
python misc/rtx_dotnet_001/qa/stage_streamline.py --archive .rtx-build/vendor/streamline-2.10.0/streamline-sdk-v2.10.0.zip --destination D:/GROK/RTX-DotNet-Assignment001-port/bin --plan-only
# Only after authorized SDK terms acknowledgement:
# repeat with --license-acknowledged instead of --plan-only
```

Path tracing is implemented in the renderer, independent of DLSS runtime
availability. Test without vendor DLLs first; then compare supported DLSS modes
with the production DLLs staged. Feature support must be measured on the target
GPU, not inferred from the presence of DLLs. RTX 2080 is not a DLSS frame-generation
acceptance target; record unsupported capabilities explicitly.

## Matched rendering

The independent baseline worktree is D:/GROK/RTX-DotNet-Assignment001-baseline.
When all other builds are idle, run this from that checkout. The exact baseline
has no Streamline or material physics switches.

```powershell
python -u -m SCons platform=windows arch=x86_64 target=editor module_mono_enabled=yes optimize=speed debug_symbols=no angle=no accesskit=no vulkan=yes opengl3=yes d3d12=no voxel_sqlite=yes voxel_tests=yes tests=yes -j4
```

For the GDScript benchmark, no managed assemblies are needed in the baseline
unless its startup requires them. Record the exact executable hash. Do not
launch the baseline editor against the canonical or gameplay project.


Create/build the detached baseline at c41a7292 using identical platform,
architecture, optimize, native module and editor/test flags; baseline lacks
Streamline and material physics. Keep the integrated renderer off/on as two
additional configurations. Use the actual GUI exe (not the console launcher)
for valid process memory accounting.

```powershell
python misc/rtx_dotnet_001/qa/run_render.py --baseline D:/GROK/RTX-DotNet-Assignment001-baseline/bin/godot.windows.editor.x86_64.mono.exe --integrated D:/GROK/RTX-DotNet-Assignment001-port/bin/godot.windows.editor.x86_64.mono.exe --out .rtx-build/render-QA
```

Default: three repetitions, rotated order; fixed 3440x1440 fullscreen, Vulkan Forward+,
30 seconds of warmup and 60 seconds of measurement after the first completed draw, static and orbiting camera, same geometry
and lighting, one compatibility-renderer smoke. Preserve raw frame data and
screenshots. Compare p50/p95/p99, not just FPS. GPU profiling is enabled in all
matched cases; its overhead is part of this workload. CPU render and setup
times are separately measured, not total process CPU time. Working set/private
bytes are Windows process metrics; engine RAM/VRAM numbers are renderer/engine
accounting, not system-wide or WDDM per-process dedicated VRAM. nvidia-smi
before/after records whole-device state. Do not conflate these counters.
A path-tracing request and hardware capability alone do not pass RTX QA: a
Pathtracer dispatch marker from the actual renderer profiling path is required.
Review captured images for correctness independently of numerical gates.
If monitor resolution or scaling changes the captured size, the run fails.

## Managed and export smoke

After editor, glue, managed assemblies and both templates are built with
build_windows.py in the port worktree:

```powershell
$port='D:/GROK/RTX-DotNet-Assignment001-port'
python misc/rtx_dotnet_001/qa/run_managed.py --editor "$port/bin/godot.windows.editor.x86_64.mono.console.exe" --template-debug "$port/bin/godot.windows.template_debug.x86_64.mono.exe" --template-release "$port/bin/godot.windows.template_release.x86_64.mono.exe" --feed "$port/.rtx-build/nuget-source" --out .rtx-build/managed-QA
```

Uses an isolated project, local Godot package mapping and private NuGet
cache. Typed MaterialPhysicsWorld construction plus registered native class
and generated managed type checks; visible rotating mesh, viewport PNG,
debug and release export, independent executable runs. This is smoke only:
perform the actual editor UI project-creation check, all module-specific
acceptance scenes, live RTX/DLSS demos, full editor-window screenshots and
real-time video capture separately. Do not use offline frame rendering as
a substitute for real-time videos or include benchmark recording overhead.

## Status of these tools

Python syntax/command plans tested. SDK archive checksum and allowlisted layout
tested. GDScript/C# compilation and engine execution require the linked editor
and generated managed assembly; not yet validated. All failures are recorded
and must be resolved before final QA. No final acceptance is claimed.

## Completed compact delivery QA

See [DELIVERY_QA.md](DELIVERY_QA.md) for measured results, exceptions and handoff. The compact suite uses run_compact.py; the longer full comparison is not required for this delivery.

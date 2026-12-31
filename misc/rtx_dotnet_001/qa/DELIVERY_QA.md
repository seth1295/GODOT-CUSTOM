# Assignment 001 ? delivery QA

Engine source build: de4b63425466f9c85d3e6cb75e7cc464a734e38c.
Delivery branch: integration/nvidia-rtx-dotnet. PR #4; no merge.

## Completed checks

Windows x64 .NET editor, debug and release export templates built; managed import, execution and standalone exports: 8/8 passed.
Material core: 48/48; native material patch: 19/19. Ten inherited regression stages passed before the remaining voxel suite was interrupted.
Compact renderer QA: seven integrated configurations passed in 257.11 seconds; 3440 x 1440 fullscreen, 8-second minimum warmup, 20-second minimum measurement, static and orbit segments, 100% foreground focus.

| Mode | Average FPS | Result |
|---|---:|---|
| streamline-rtx | 62.9 | PASS |
| streamline-dlss | 169.0 | PASS |
| streamline-ray-reconstruction | 17.4 | PASS |
| streamline-raster | 587.4 | PASS |
| no-vendor-rtx | 66.6 | PASS |
| no-vendor-raster | 403.4 | PASS |
| compatibility | 734.7 | PASS |

These FPS figures describe the synthetic QA scene only; DLSS output resolution is native fullscreen but its internal rendering resolution is scaled. The figures do not establish a before/after performance improvement.

## Scope exceptions and limitations

- Owner directed final packaging only and waived the pre-RTX baseline comparison and interrupted voxel regression. Neither is represented as passing.
- Earlier short-duration renderer evidence is superseded by the compact suite; failed and interrupted logs are retained.
- A pre-existing intermittent editor teardown crash was observed during cold managed import; later runs passed. No teardown fix was made.
- Viewport screenshots and raw measured frame data are included. Real-time video recording was not completed; no substitute or fabricated video is included.
- No new engine build, benchmark, IslandGame or UV changes are part of this handoff.
- Proprietary NVIDIA runtime DLLs are staged locally and are excluded from Git and the evidence archive. Distribution remains subject to the applicable NVIDIA terms.

## Evidence

Final local archive: .rtx-build/Assignment001-final-QA.zip. Includes prior build evidence, managed and material logs, interrupted regressions, final renderer logs/raw samples/screenshots, QA source and per-file SHA-256 manifest.

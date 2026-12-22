# Native editable voxel terrain (commission 05)

This work adds the source-module form of Zylann's Voxel Tools to GODOT-CUSTOM. It does not install the editor extension, duplicate its classes, rebuild the pad, or replace the NativeTerrain authority.

## Source, coordinates and ownership

* Feature branch `feat/05-native-voxel-tools` starts at merged foundation `769437e83d11b24d989ca587ce0c66596ef9626a`. Original MazeWorld project `ff8cb12ba0a7c1a138853422317b16320e5556c4`; original engine and project are read-only references.
* `modules/voxel` contains the actual runtime, editor, unit tests, class docs and icons from Zylann's `godot_voxel` release `v1.7x`, exact upstream commit `75d3c6d996ed2331c80edcd8c3ebc947afc0f041`. The pinned upstream tag is independently recorded in MazeWorld/Pass02/revision.txt. Codeload compressed archive SHA-256: `da3fa20acfb0ba5e1a8a9b9edb39f27c276118ef2029c9d317c519ca6bc0b003`. No upstream Git history, extension binaries, unrelated projects or CI were imported.
* The demo uses the original eroded 200 × 200 m, 1025 × 1025 sample surface. Source spacing is 200/1024 = 0.1953125 m. Use `prepare_reference.py` to verify that source and stage the original 10/20/25 cm sampled fields and photographic material maps. It copies existing files, never reruns erosion or modifies the source.
* `VoxelLodTerrain` owns the editable field; one `VoxelStreamSQLite` owns edited-block persistence for that world. A `VoxelGenerator` only produces fallback base data. `VoxelGeneratorGraph` remains the native generator used by the original pad. Transvoxel and async streaming/meshing/collision are native, not implemented in demo scripts. Meshes/ocean surfaces, caller snapshots, and generator returns are not independent edit stores.

## Native integration APIs

`VoxelGeneratorNTBase.configure(opened_archive, metres_per_voxel, world_origin_metres, default_material_id)` is an optional adapter for the existing `NTIslandStore`. Open the archive and configure once **before sharing** the generator with any terrain. Configure on the main thread; do not concurrently re-open or reconfigure the underlying store. Attach it via `terrain.generator`. It maintains no parallel height cache and never writes to the archive. `NTIslandStore.block_heights` supplies aligned X/Z samples with the original source LOD policy, then native CPU generation constructs `(world_y - height)/voxel_spacing` in local lattice units. This is an implicit height field, not exact Euclidean signed distance on steep slopes. The adapter assumes aligned, upright world axes; the terrain's uniform scale and origin must agree with the adapter parameters. Do not infer material strata from the default ID; a geological generator or edits supply actual geological IDs. Absent/nonfinite height samples do not become solid terrain. Geometry edits remain authoritative over the base.

World access is available as methods on the actual terrain; there is no wrapper owning duplicate terrain. Use the scene/main thread for calls, route gameplay/system edits through a single writer and serialize conflicting updates at the application boundary.
* `read_material_patch(origin: Vector3i, size: Vector3i) -> Dictionary`: LOD0 local integer lattice coordinates, half-open box. Returns `ok`, `error`, origin/size, `spacing_metres`, packed `sdf_metres` and `material_ids` arrays on success. Index = `(z*size.x+x)*size.y+y`. Reads both channels in one region read lock. Returns `ERR_BUSY` if resident LOD0 data is unavailable; callers must stream/retry, not infer air or ask the base archive what a dug cave contains. The synchronous per-call bound is 64 samples per axis; the world is not limited to 64.
* `sample_world_material(world_position: Vector3) -> Dictionary`: same gate. Transforms to the closest local lattice sample, returning `sdf` in metres, `occupied` (strictly negative), and `material_id`. Not a raycast or a trilinear interpolator. Geometry collision uses the native collider; use normal physics rays after regeneration. Uniform orthogonal grid transforms are supported; shear/nonuniform scale is rejected, not silently converted to a scalar distance.
* `commit_material_patch(origin,size,sdf_metres,material_ids) -> Error`: validates bounds/residency/shape/IDs/finite distances before changing terrain. The whole SDF+TYPE patch is copied under the native spatial write lock. Only these two channels are replaced: other channels and voxel metadata are preserved. Identifiers use the native TYPE channel (16 bits by default), not a material shader or a newly invented catalogue. SDF quantization/saturation follows the terrain's configured channel depth; not an arbitrary-precision distance database. The method is a single commit, **not** a persistent multi-operation ACID transaction or an optimistic compare-and-swap. A caller yielding between snapshot and commit must arbitrate concurrent writes; durable coordination across separate physical/water stores remains that integration's responsibility.
* `volume_invalidated(world_bounds: AABB, voxel_origin: Vector3i, voxel_size: Vector3i)`: issued on the scene thread for a published edit. Invalidation bounds describe changed data, not a finished new collider; edits from native shovel/VoxelTool also trigger it. Defer dependent physics queries until collision actually updates. Camera LOD switches do not themselves constitute edits. Separate worlds use separate stores.
* `save_modified_blocks() -> VoxelSaveCompletionTracker` is the original native interface. Await completion and check `is_aborted()` before treating edits as flushed. Keep `save_generator_output=false` to preserve sparse editing. Never open two live writable instances on the same region database. The native module retains upstream block serialization/SQLite format; texture weights, indices and geological IDs are distinct, and fresh DB filenames alone are not evidence of compatibility.

## Build and reproduce

Full Windows non-Mono engine builds use SCons `platform=windows arch=x86_64 target=editor module_mono_enabled=no voxel_sqlite=yes voxel_tests=yes optimize=speed debug_symbols=no angle=no d3d12=no accesskit=no -j4`. Build `target=template_debug voxel_tests=no` with otherwise matching native modules. No global edits to Mono or shared build products. The editor's upstream C++ tests run with `--run_voxel_tests`. Standalone native registration works without loading a DLL from res://addons. Configure time and output sharing according to the measured acceptance record, not estimated low-power performance.

From this directory: `python prepare_reference.py`; point the delivered editor at `demo/project.godot`. WASD/Shift/Space for walking/sprinting/jumping. Left/right mouse excavates/deposits; F5 saves. The shipped launcher/project defaults to playable, not a hidden test. Test tools live under `tests/` and are not imported as gameplay logic. The upstream MazeWorld regression mode is kept to replay original acceptance, with isolated application name and results under `user://native05-results`. Do not point reset/test modes at player saves.

## Source-to-native feature matrix

| Delivered reference | Native equivalent / acceptance probe |
| --- | --- |
| Original Float32 terrain + bounded native graph | VoxelGeneratorGraph, 3 existing RF height fixtures; original file hashes, 49 collision-ray comparisons |
| Transvoxel, threaded multi-LOD terrain, actual collision | VoxelLodTerrain, VoxelMesherTransvoxel; original trench/tunnel traversal, native Transvoxel test, warmed mixed-LOD validation |
| Shovel dig/fill, player exclusion | Original game controller & thin brush code calling native VoxelTool; original repeated edits / overlap rejection / collider changes |
| Photographic soil with proper mixed-LOD secondary vertices | Original 4k albedo/normal/roughness/AO + original transition shader; mixed-mask probe and captured overhead coverage |
| Sparse edits, SQLite save/reset | Native VoxelStreamSQLite and save completion tracker; original save/restart + new paired-channel restart and actual LOD0 eviction |
| Material identity, queries, edits | Native SDF/TYPE channels and read/commit API; 27 distinct materials on shared XYZ chunk crossing, malformed input, quantization |
| NativeTerrain base elevations | VoxelGeneratorNTBase; helper samples actual Island 09 at 0.5 m voxel pitch and LODs 0 and 1 |
| Editor and runnable non-.NET export | Actual ClassDB registration + matched Windows editor/template/export logs and review evidence; not established by source presence alone |

The matrix defines what is tested, **not** a claim that every test has passed. See the evidence record for exact results and outstanding limitations.


Local compatibility patch: CPU detail normal tiles store RGBA8 with opaque alpha to match both the native atlas and the GPU tile layout; octahedral tiles retain RG8. The upstream GPU/CPU comparison is retained, including its original numerical tolerance, and additionally checks the CPU byte layout. Historical save formats and resolution profiles are unchanged.

## Verified Windows delivery

See [VALIDATION.md](VALIDATION.md) for the measured results, exact handover location and limitations. [review/windows-native.json](review/windows-native.json) records the checks, precision bounds, executable dependencies, sizes and SHA-256 digests. Run run_acceptance.py with each of --phase editor, --phase export, --phase benchmark, supplying the --editor executable, --template debug executable, --archive Island09 directory and --out evidence/runtime. Reproducing the delivered legacy test needs its original historical QA fixture. Run package_review.py --help for packaging after validation.

# Provenance and licences

- Godot and existing fork: MIT plus the existing engine notices. Preserve LICENSE.txt and COPYRIGHT.txt.
- Zylann / Marc Gilleron, godot_voxel: MIT, text retained in modules/voxel/LICENSE.md. The native engine registration, Transvoxel implementation, editor tools, icon assets and original regression tests are from the pinned release, not claimed as an original solver.
- Included upstream library sources retain their original notices: FastNoise Lite (MIT in header), FastNoise2 (MIT, thirdparty/fast_noise_2/LICENSE), LZ4 (BSD-2-Clause, thirdparty/lz4/LICENSE), meshoptimizer (MIT, thirdparty/meshoptimizer/LICENSE.md), and the SQLite amalgamation (public-domain dedication in the upstream sources). See the vendored files for their complete notices and local upstream modifications. Standard Godot third-party notices also apply.
- Soil PBR photographs: Poly Haven, Dirt, CC0 (https://polyhaven.com/a/dirt). Original source files are delivered externally from MazeWorld, not regenerated. Copies staged through prepare_reference.py have recorded checksums. Heightfield/QA/game scripts: user's MazeWorld project; its original source remains intact.
- GODOT-CUSTOM integration code is distinguishable in the commits following the pinned native vendor import.


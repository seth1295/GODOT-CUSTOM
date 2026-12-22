# Native atmosphere and weather (commission 09)

This Godot source module ports the **AtmosphereLab** simulation at `d22ddc6d0bd7704a8b5a91c335e37163c0737bfe`. Its engine starting point is GODOT-CUSTOM main `769437e83d11b24d989ca587ce0c66596ef9626a`. It adds neither another terrain/ocean authority nor a climate or hydrology solver.

## Run it

Build the normal Windows editor and a matching debug export template, both non-Mono, on the same revision. See `tools/verify.py`. Open `modules/native_atmosphere/demo/project.godot`; the Viewer scene contains a native **AtmosphereWeather** subresource. Select the root node and expand **Weather** in the Inspector to see and edit inputs. Play the scene; controls include WASD/Q/E, F1–F3 quality, M for environmental maps, latitude/longitude, local hour, climate and storm sliders.

Use a **single clock** per shared resource. Either attach `AtmosphereClock` to one live scene node and assign the resource, or advance it from the existing world clock. Do not do both. The provided native clock advances on fixed physics ticks, never in editor preview. It does not own water, terrain or vegetation. Celestial/field queries are usable without a SceneTree, GPU, script singleton, external service or .NET.

## Native interface and persistence

* `configure_seed(int64)`: original seed semantics; Godot's bundled FastNoiseLite noise seed narrows to 32 bits as before. Scalar properties: seed, latitude, longitude, utc (Unix seconds), elapsed (simulation seconds), severity and target_severity (0–1), tropical, fog_bias, rain_scale. Advection is a two-component metre offset.
* `advance(seconds)` applies the original exponential transition, midpoint advection and clock step. Negative dt is ignored. Repeatable for identical state/steps. Different step sizes do not imply identical advection. Assign the same fixed step for replay.
* `terrain(x,z) -> height_metres` and `coast_provider(x,z) -> Vector3(inward_east,signed_inland_distance_metres,inward_south)` are optional read-only callables. The default height is 0; the lab's fallback coast context approximates marine conditions, not real coastline geometry. Attach terrain/coastal subsystem callbacks at integration. Do not call a non-thread-safe script callback off-thread; one owner advances state, readers do not race writes.
* `celestial()`: sun_direction, moon_direction (normalised east/up/south vectors); solar_elevation_deg and solar_azimuth_deg; moon_fraction; day_length_h; season (signed forcing); utc_unix_s. Latitude and longitude are degrees. +X east, +Y up, −Z north; world coordinates in metres, altitude relative to sea level.
* `sample(position[, celestial_snapshot])`: temperature_c, relative_humidity [0,1], pressure_hpa, wind_mps (mean vector), gust_mps (perturbation), turbulence_mps, rain_mm_h, cloud_coverage [0,1], visibility_m, fog [0,1], solar_irradiance_w_m2, season, utc_unix_s. A supplied snapshot must be from the current state, not an earlier time. Hydrology owns volumes and may integrate rain as mm = rate × seconds / 3600. Wind, temperature, humidity, solar and rain are consumable by ocean/vegetation/agriculture, not integrated into those systems here.
* `make_weather_map(center_xz,span_metres,size)` returns an RGBA8 field sampled at the terrain surface (R cloud, G rain/100 clamped, B humidity, A 1). The demo requests a 64² map as before. It is a **render input**; full-precision local world queries do not sample it. Larger maps cost O(size²) and invoke terrain/coast callbacks per element. Weather authority has no render-resolution dependency.
* `make_shader(PASS_SKY/PASS_CLOUD_DEPTH/PASS_TERRAIN)` constructs the original GPU shader directly from source compiled into the engine, including the shared cloud-volume code. These are ordinary Godot shaders/materials. No project-specific include path or CPU replacement is needed. `shader_parameters(eye,quality,flash)` supplies current native state for the sky/depth materials. Presentational light nodes, camera, geometry, HUD and rain particles belong to the demo.
* Standard Godot ResourceSaver serialises the inspector fields (including utc, elapsed, advection, seed and both severities). Native noise is regenerated from seed; callable providers are not persisted. Rebind them before sampling after a load; duplicate a shared Resource only when genuinely separate weather is intended.

## Source-to-native matrix

| Original source/behaviour | Native equivalent | Verification |
| --- | --- | --- |
| Weather.gd seed, time, moving fronts, storm relaxation, winds, orography, coastal breeze, rain and fog | AtmosphereWeather + optional AtmosphereClock | `tests/qa.gd` (15 original checks), `tests/parity.gd` vs the preserved test-only script |
| Solar and lunar vectors, phase, season, polar day and night | `celestial()` | Equatorial equinox, polar seasons, vectors, multiple latitudes & times |
| Terrain and coast callbacks | Native registered callable properties and world-unit contract | Original Island height/coast fixture; windward/leeward check |
| Cloud map + cloud shadow sampling | Native `make_weather_map()`, original terrain shader | QA and playable Forward+ demonstration |
| Molecular/aerosol scattering, absorption, horizon, Earth shadow; sun/moon/stars | Native-supplied original sky shader | Sunrise/sunset/night and 3 preset sweeps |
| Lower/upper clouds, aerial perspective, depth overlay, rain, storms/lightning, light colour and exposure | Original GPU shell/scattering and depth passes; original demo environmental cues | 10 scenarios × 3 matched visual presets; observer map/camera panels |
| Save/resume and fixed-step reproduction | Registered serialisable Resource with unpersisted callbacks | Save/load and next sample against uninterrupted state |
| Managed runtime dependency | None added. Normal Godot editor, non-Mono Windows export; no editor-only runtime API | Build logs and exported scene smoke test |

## Validation procedure

Python 3 and SCons are **development** tools, not runtime requirements. From the engine root (visible terminal):

```
python modules/native_atmosphere/tools/verify.py build --out ../09-evidence
python modules/native_atmosphere/tools/verify.py test --out ../09-evidence
python modules/native_atmosphere/tools/verify.py benchmark --out ../09-evidence
```

The build uses x86-64, four compile workers maximum, normal editor + debug template, no Mono, Forward+ Vulkan. Optional `--cache` reads an existing SCons cache but does not write to it. Test copies the demo to the evidence directory, performs native/import/parity checks, opens the editor, exports with the matched template, and runs the Windows export on Vulkan. Packaged content excludes tests/reference scripts. Benchmark runs ten original cases at 1280×720 and low/medium/high quality in **one exporter process**, with 5 s warmup and at least 20 s wall-clock measurement per case. Reports mean frame, viewport CPU/GPU time and wall-clock p50/p95/p99. Current capture reads are after measurement, not in the samples. Display artefacts, output and timings must be inspected before claiming success; see the accompanying results for actual evidence. Historical AtmosphereLab used 0.8 s warmup and 1.2 s measurement on an RTX 2080. Do not interpret differences between unmatched measurement windows as a clean A/B speedup.

## Limits and provenance

This preserves the source's single-scattering molecular/aerosol integration and approximate ozone absorption; exposure follows solar elevation, and aerial perspective is exponential fog, not a spectral 3D lookup volume. Clouds are half-resolution, two-shell ray marches with an experimental depth overlay, no temporal reconstruction, physical global microphysics or independent full-volume in-cloud compositing. Static apparent stars and approximate lunar ephemeris are retained; no real catalogue or high-precision astrometry. Moisture and rainfall use a seeded, heuristic field, not a conserved atmospheric water model. Weather authority has not been validated for concurrent mutation or real forecasting. No graphics quality reductions, content replacements or new third-party code are part of the port. Godot and its bundled FastNoiseLite retain their existing licence notices. The original lab identified its shaders and code as original project work and assigned no new public licence. See original provenance file `DEPENDENCIES.md` in AtmosphereLab; no third-party atmosphere implementation was imported.

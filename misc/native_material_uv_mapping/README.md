# Native material and UV mapping — Assignment 002

## Contract

A texture slot defaults to inherited UV coordinates and shared sampler settings.
Explicit UV1/UV2 uses the raw selected mesh coordinate; transform order is
component-wise XY scale, counterclockwise rotation in radians, then XY offset.
Shared UV transforms and triplanar modes remain unchanged for inherited slots.
Slot filtering uses the existing six filter presets, with -1 inheriting; repeat
uses -1 inherit, 0 clamp, 1 repeat. The height sampler retains linear filtering.
The API is bound through ClassDB and indexed resource properties, including the
generated .NET binding path. No extra dependency or asset modification is required.

## Rendering

Forward+, Mobile and Compatibility use the same material generator. Explicit
normal maps reconstruct the tangent frame using transformed UV derivatives and
surface position; independent detail/bent normals are reoriented into the
primary frame. A degenerate or absent mapping falls back to the inherited frame.
Height/parallax displaces the other mappings on the same underlying UV channel,
with a guarded inverse transform; different channels remain independent.

RTX HG0 maps albedo, normal, roughness, metallic, AO and emission. The existing
128-byte material table is unchanged: an optional 192-byte prefix in the existing
UBO pool holds six 32-byte records (basis, offset, channel, sampler ID). Custom
UBOs follow this prefix. Materials with inherited settings skip the mapping
lookups and allocation. Matching packed texture addressing reuses the sample.
RTX reconstructs the tangent frame from triangle edges, UV attributes and
inverse-transpose normal transforms; primary material results feed the existing
DLSS Ray Reconstruction guides. Any-hit and ray-query alpha addressing use the
albedo mapping and sampler. Mapped height, detail and backlight request the
existing custom hit-group evaluator instead of silently dropping those maps.

## glTF

Base color, normal, MR, AO and emission preserve independent coordinates,
including the omitted texCoord=0 convention and KHR_texture_transform override.
Export writes independent transforms, retains already packed MR textures when
possible, separates AO from MR when appropriate, and rejects incompatible MR
maps/samplers rather than silently misrepresenting them. Independent core
texture animation-pointer offset/scale/rotation import is mapped to native
properties, with both MR slots synchronized; export uses roughness as the
canonical packed MR animation track.

## Lightmap ownership

UV2 referenced by a material is reserved for material data. The automatic scene
importer, both direct unwrap entry points and LightmapGI collection reject a
conflicting lightmap operation. Mesh instances' active material overrides are
considered by the baker. The mesh remains usable by other GI methods.

## Boundaries and follow-up

- The accepted RTX renderer does not shade all native raster material effects:
  rim, clearcoat, anisotropy, subsurface/transmittance, screen refraction and
  bent-normal shading remain renderer feature gaps. Opted-in maps for these
  effects are exposed and sampled in raster, with an explicit RT warning.
  The mapping work does not invent a replacement BRDF or a screen-space RTX
  approximation. Ray-query shadows do not evaluate full parallax/custom
  fragments; they use mapped albedo and the existing alpha-query approximation.
- Native sampler presets do not encode per-axis wrap, mirrored repeat, arbitrary
  min/mag filter pairs or every mip filter combination. Import reports these
  approximations. Point sprites retain POINT_COORD semantics. Arbitrary custom
  shader sampling and unsupported glTF material extensions are not rewritten.
  glTF metallic/roughness with different mappings cannot be expressed as one
  core texture; independent channel images of different sizes require resampling.
  Animating metallic independently of roughness is likewise not a glTF core
  packed MR representation.
- Eight UV channels are a separate architecture phase: extend ArrayMesh surface
  format/version and serialization with opt-in extra streams (not CUSTOM0-3
  aliases), GLTF accessors/import/export, compression format and decoding,
  renderer vertex layouts and shader built-ins, skinning/instancing and RTX
  geometry offset tables. Reserve an explicit lightmap channel independent of
  material channels. Keep existing UV1/UV2 storage and shader paths unchanged
  for older meshes. This avoids forcing a larger vertex stride on legacy assets.
- Source-level validation only, per director's updated order: no independent
  engine compilation, shader compilation, managed SDK generation, native test
  execution, screenshots, performance measurements, or runtime verification.
  The combined engine 0.0.1 build is responsible for those acceptance stages.
  Run the native [NativeMaterialUV] tests and the real StudioHQ reference import,
  glTF round-trip, raster/RTX/alpha/RR checks there. Do not treat Python reference
  or static checks as proof of rendered behavior.

## Reproducible source checks

From the checkout root:

    python misc/native_material_uv_mapping/verify_source.py
    python misc/native_material_uv_mapping/verify_reference.py ../inputs/building.glb

The provided reference building is local validation data and is not part of
this repository or PR.

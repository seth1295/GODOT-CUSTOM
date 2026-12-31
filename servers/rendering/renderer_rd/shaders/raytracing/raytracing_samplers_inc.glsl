#ifndef RT_MATERIAL_SAMPLER_SET
#define RT_MATERIAL_SAMPLER_SET 0
#endif

// 12 material samplers (filter/repeat combinations, matching samplers_inc.glsl).
layout(set = RT_MATERIAL_SAMPLER_SET, binding = 16) uniform sampler SAMPLER_NEAREST_CLAMP;
layout(set = RT_MATERIAL_SAMPLER_SET, binding = 17) uniform sampler SAMPLER_LINEAR_CLAMP;
layout(set = RT_MATERIAL_SAMPLER_SET, binding = 18) uniform sampler SAMPLER_NEAREST_WITH_MIPMAPS_CLAMP;
layout(set = RT_MATERIAL_SAMPLER_SET, binding = 19) uniform sampler SAMPLER_LINEAR_WITH_MIPMAPS_CLAMP;
layout(set = RT_MATERIAL_SAMPLER_SET, binding = 20) uniform sampler SAMPLER_NEAREST_WITH_MIPMAPS_ANISOTROPIC_CLAMP;
layout(set = RT_MATERIAL_SAMPLER_SET, binding = 21) uniform sampler SAMPLER_LINEAR_WITH_MIPMAPS_ANISOTROPIC_CLAMP;
layout(set = RT_MATERIAL_SAMPLER_SET, binding = 22) uniform sampler SAMPLER_NEAREST_REPEAT;
layout(set = RT_MATERIAL_SAMPLER_SET, binding = 23) uniform sampler SAMPLER_LINEAR_REPEAT;
layout(set = RT_MATERIAL_SAMPLER_SET, binding = 24) uniform sampler SAMPLER_NEAREST_WITH_MIPMAPS_REPEAT;
layout(set = RT_MATERIAL_SAMPLER_SET, binding = 25) uniform sampler SAMPLER_LINEAR_WITH_MIPMAPS_REPEAT;
layout(set = RT_MATERIAL_SAMPLER_SET, binding = 26) uniform sampler SAMPLER_NEAREST_WITH_MIPMAPS_ANISOTROPIC_REPEAT;
layout(set = RT_MATERIAL_SAMPLER_SET, binding = 27) uniform sampler SAMPLER_LINEAR_WITH_MIPMAPS_ANISOTROPIC_REPEAT;

// Slot sampler IDs 1..12 are clamp then repeat, each in BaseMaterial3D filter order.
#if defined(RT_STAGE_CLOSEST_HIT) || defined(RT_STAGE_ANY_HIT) || defined(USE_RAY_QUERY_SHADOWS)
vec4 rt_sample_slot_lod(uint tex_idx, vec2 uv, uint mode, float lod) {
	switch (mode) {
		case 1u: return textureLod(sampler2D(bindless_textures[nonuniformEXT(tex_idx)], SAMPLER_NEAREST_CLAMP), uv, lod);
		case 2u: return textureLod(sampler2D(bindless_textures[nonuniformEXT(tex_idx)], SAMPLER_LINEAR_CLAMP), uv, lod);
		case 3u: return textureLod(sampler2D(bindless_textures[nonuniformEXT(tex_idx)], SAMPLER_NEAREST_WITH_MIPMAPS_CLAMP), uv, lod);
		case 4u: return textureLod(sampler2D(bindless_textures[nonuniformEXT(tex_idx)], SAMPLER_LINEAR_WITH_MIPMAPS_CLAMP), uv, lod);
		case 5u: return textureLod(sampler2D(bindless_textures[nonuniformEXT(tex_idx)], SAMPLER_NEAREST_WITH_MIPMAPS_ANISOTROPIC_CLAMP), uv, lod);
		case 6u: return textureLod(sampler2D(bindless_textures[nonuniformEXT(tex_idx)], SAMPLER_LINEAR_WITH_MIPMAPS_ANISOTROPIC_CLAMP), uv, lod);
		case 7u: return textureLod(sampler2D(bindless_textures[nonuniformEXT(tex_idx)], SAMPLER_NEAREST_REPEAT), uv, lod);
		case 8u: return textureLod(sampler2D(bindless_textures[nonuniformEXT(tex_idx)], SAMPLER_LINEAR_REPEAT), uv, lod);
		case 9u: return textureLod(sampler2D(bindless_textures[nonuniformEXT(tex_idx)], SAMPLER_NEAREST_WITH_MIPMAPS_REPEAT), uv, lod);
		case 10u: return textureLod(sampler2D(bindless_textures[nonuniformEXT(tex_idx)], SAMPLER_LINEAR_WITH_MIPMAPS_REPEAT), uv, lod);
		case 11u: return textureLod(sampler2D(bindless_textures[nonuniformEXT(tex_idx)], SAMPLER_NEAREST_WITH_MIPMAPS_ANISOTROPIC_REPEAT), uv, lod);
		case 12u: return textureLod(sampler2D(bindless_textures[nonuniformEXT(tex_idx)], SAMPLER_LINEAR_WITH_MIPMAPS_ANISOTROPIC_REPEAT), uv, lod);
		default: return textureLod(sampler2D(bindless_textures[nonuniformEXT(tex_idx)], SAMPLER_LINEAR_WITH_MIPMAPS_REPEAT), uv, lod);
	}
}
#endif

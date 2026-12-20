#include "minamo_optics.h"
#include "core/object/class_db.h"
#include "servers/rendering/renderer_rd/uniform_set_cache_rd.h"
void MinamoOptics::_bind_methods() {
  ClassDB::bind_method(D_METHOD("initialize", "source"),
                       &MinamoOptics::initialize);
  ClassDB::bind_method(D_METHOD("process_view", "textures", "size", "params",
                                "layers", "events", "steps"),
                       &MinamoOptics::process_view);
  ClassDB::bind_method(D_METHOD("release"), &MinamoOptics::release);
}
bool MinamoOptics::initialize(const String &source) {
  auto rd = RD::get_singleton();
  if (!rd || shader.is_valid())
    return false;
  String error;
  RD::ShaderStageSPIRVData stage;
  stage.shader_stage = RD::SHADER_STAGE_COMPUTE;
  stage.spirv = rd->shader_compile_spirv_from_source(
      stage.shader_stage, source, RD::SHADER_LANGUAGE_GLSL, &error);
  ERR_FAIL_COND_V_MSG(stage.spirv.is_empty(), false, error);
  Vector<RD::ShaderStageSPIRVData> stages;
  stages.push_back(stage);
  shader = rd->shader_create_from_spirv(stages, "Minamo medium and dispersion");
  if (!shader.is_valid())
    return false;
  pipe = rd->compute_pipeline_create(shader);
  RD::SamplerState sampler;
  nearest = rd->sampler_create(sampler);
  sampler.mag_filter = sampler.min_filter = RD::SAMPLER_FILTER_LINEAR;
  sampler.repeat_u = sampler.repeat_v = RD::SAMPLER_REPEAT_MODE_REPEAT;
  linear = rd->sampler_create(sampler);
  uniforms = rd->storage_buffer_create(752);
  flux = rd->storage_buffer_create(512 * 512 * 12);
  if (!pipe.is_valid() || !nearest.is_valid() || !linear.is_valid() ||
      !uniforms.is_valid() || !flux.is_valid()) {
    release();
    return false;
  }
  return true;
}
void MinamoOptics::process_view(const Array &textures, Vector2i size,
                                const PackedFloat32Array &params, int layers,
                                int events, int steps) {
  ERR_FAIL_COND(textures.size() != 4 || params.size() != 188 || layers < 3 ||
                layers > 4 || events < 0 || events > 16 || steps < 0 ||
                steps > 64);
  if (!pipe.is_valid() || size.x <= 0 || size.y <= 0)
    return;
  auto rd = RD::get_singleton();
  if (size != previous_size) {
    if (film.is_valid())
      rd->free_rid(film);
    RD::TextureFormat fmt;
    fmt.width = size.x;
    fmt.height = size.y;
    fmt.format = RD::DATA_FORMAT_R16G16B16A16_SFLOAT;
    fmt.usage_bits = RD::TEXTURE_USAGE_STORAGE_BIT;
    film = rd->texture_create(fmt, RD::TextureView());
    ERR_FAIL_COND(!film.is_valid());
    previous_size = size;
  }
  rd->buffer_update(uniforms, 0, 752, params.ptr());
  LocalVector<RD::Uniform> args;
  for (int i = 0; i < 7; ++i) {
    RD::Uniform u;
    u.binding = i;
    if (i == 0 || i == 4) {
      u.uniform_type = RD::UNIFORM_TYPE_IMAGE;
      u.append_id(i == 0 ? RID(textures[0]) : film);
    } else if (i >= 5) {
      u.uniform_type = RD::UNIFORM_TYPE_STORAGE_BUFFER;
      u.append_id(i == 5 ? uniforms : flux);
    } else {
      u.uniform_type = RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE;
      u.append_id(i == 1 ? nearest : linear);
      u.append_id(textures[i]);
    }
    args.push_back(u);
  }
  RID set = UniformSetCacheRD::get_singleton()->get_cache_vec(shader, 0, args);
  ERR_FAIL_COND(!set.is_valid());
  rd->capture_timestamp("Minamo optics begin");
  auto list = rd->compute_list_begin();
  rd->compute_list_bind_compute_pipeline(list, pipe);
  rd->compute_list_bind_uniform_set(list, set, 0);
  // The 20 metre caustic field is irrelevant to fully aerial views.
  bool shafts = params[1] < params[19] && steps > 0;
  for (int pass = shafts ? -2 : 0; pass < 2; pass++) {
    if (pass != (shafts ? -2 : 0))
      rd->compute_list_add_barrier(list);
    const int pc[4] = {pass, layers, events, shafts ? steps : 0};
    rd->compute_list_set_push_constant(list, pc, sizeof(pc));
    unsigned int groups = pass == -2 ? 64 : 128;
    rd->compute_list_dispatch(list, pass < 0 ? groups : (size.x + 7) / 8,
                              pass < 0 ? groups : (size.y + 7) / 8, 1);
  }
  rd->compute_list_end();
  rd->capture_timestamp("Minamo optics end");
}
void MinamoOptics::release() {
  auto rd = RD::get_singleton();
  if (!rd)
    return;
  for (auto r : {&pipe, &shader, &linear, &nearest, &film, &uniforms, &flux}) {
    if (r->is_valid())
      rd->free_rid(*r);
    *r = RID();
  }
  previous_size = Vector2i();
}

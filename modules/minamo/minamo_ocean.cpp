#include "minamo_ocean.h"
#include "core/object/class_db.h"
#include "servers/rendering/rendering_device.h"
#include <chrono>
using namespace minamo;
void MinamoOcean::_bind_methods() {
  ClassDB::bind_method(D_METHOD("configure", "resolution", "extended", "seed"),
                       &MinamoOcean::configure);
  ClassDB::bind_method(D_METHOD("add_weather", "time", "wind_speed", "fetch_m",
                                "direction", "swells"),
                       &MinamoOcean::add_weather);
  ClassDB::bind_method(D_METHOD("request_live_swell", "swell", "revision"),
                       &MinamoOcean::request_live_swell);
  ClassDB::bind_method(D_METHOD("advance_live_swell", "time"),
                       &MinamoOcean::advance_live_swell);
  ClassDB::bind_method(D_METHOD("live_swell_state"),
                       &MinamoOcean::live_swell_state);
  ClassDB::bind_method(D_METHOD("inject", "center", "time", "radius",
                                "amplitude", "wavelength", "speed", "life"),
                       &MinamoOcean::inject);
  ClassDB::bind_method(D_METHOD("sample_batch", "points", "time"),
                       &MinamoOcean::sample_batch);
  ClassDB::bind_method(D_METHOD("set_medium", "current", "density"),
                       &MinamoOcean::set_medium);
  ClassDB::bind_method(D_METHOD("set_squall", "start", "velocity", "radius",
                                "amplitude", "direction", "rain"),
                       &MinamoOcean::set_squall);
  ClassDB::bind_method(D_METHOD("view_state", "time", "origin_x", "origin_z"),
                       &MinamoOcean::view_state);
  ClassDB::bind_method(D_METHOD("gpu_init"), &MinamoOcean::gpu_init);
  ClassDB::bind_method(D_METHOD("gpu_step", "time"), &MinamoOcean::gpu_step);
  ClassDB::bind_method(D_METHOD("gpu_texture", "slot"),
                       &MinamoOcean::gpu_texture);
  ClassDB::bind_method(D_METHOD("gpu_release"), &MinamoOcean::gpu_release);
  ClassDB::bind_method(D_METHOD("inspect_layer", "layer"),
                       &MinamoOcean::inspect_layer);
}
bool MinamoOcean::configure(int n, bool extended, int64_t seed) {
  std::lock_guard<std::mutex> lock(guard);
  if (shader.is_valid() || live_enabled || n < 64 || n > 512 || (n & (n - 1)))
    return false;
  sea = std::make_unique<Surface>(n, extended, uint32_t(seed));
  return true;
}
bool MinamoOcean::add_weather(double t, double speed, double fetch,
                              double angle, const PackedVector3Array &swells) {
  std::lock_guard<std::mutex> lock(guard);
  if (!sea || live_enabled || !std::isfinite(speed + fetch + angle) || speed < 0 ||
      fetch <= 0 || speed > 150 || swells.size() > 8)
    return false;
  Weather w{speed, fetch, angle, {}};
  for (auto s : swells) {
    if (!s.is_finite() || s.x < 0 || s.y <= 0)
      return false;
    w.swells.push_back({s.x, s.y, s.z});
  }
  if (!sea->timeline.add(t, w))
    return false;
  if (sea->timeline.keys.size() == 1) {
    live_baseline = w;
    live_settled = {0, swells.size() == 1 ? swells[0] : Vector3()};
  }
  sea->cached = -1e100;
  return true;
}

bool MinamoOcean::request_live_swell(Vector3 swell, int64_t revision) {
  std::lock_guard<std::mutex> lock(guard);
  // The live slot is deliberately separate from a prerecorded weather timeline.
  // This operation takes the current single-preset wind sea as immutable input.
  if (!sea || (!live_enabled && (sea->timeline.keys.size() != 1 ||
                                 live_baseline.swells.size() != 1)) ||
      revision <= live_revision || !swell.is_finite() || swell.x < 0 || swell.y <= 0)
    return false;
  live_enabled = true;
  live_revision = revision;
  live_queued = LiveRequest{revision, swell};
  return true;
}

void MinamoOcean::live_invalidate() {
  sea->cached = -1e100;
  // Recycled vector addresses must not masquerade as the previously uploaded modes.
  uploaded[0] = uploaded[1] = nullptr;
}

void MinamoOcean::advance_live_swell(double t) {
  std::lock_guard<std::mutex> lock(guard);
  if (!sea || !std::isfinite(t) || t < live_time)
    return;
  live_time = t;
  if (!live_enabled)
    return;
  auto &timeline = sea->timeline;
  if (live_target && t >= live_end) {
    timeline.keys.erase(timeline.keys.begin());
    live_settled = *live_target;
    live_target.reset();
    live_invalidate();
  }
  // Never build or interleave another transition while one is active.
  if (live_target)
    return;
  if (live_preparing && live_modes.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
    auto ready_modes = live_modes.get();
    const auto ready_request = *live_preparing;
    live_preparing.reset();
    // A later edit superseded the in-flight worker; do not display stale settings.
    if (!live_queued) {
      constexpr double transition_seconds = 3.5;
      live_end = t + transition_seconds;
      timeline.keys.front().time = t;
      timeline.keys.push_back({live_end, std::move(ready_modes)});
      live_target = ready_request;
      live_invalidate();
      return;
    }
  }
  if (!live_preparing && live_queued) {
    live_preparing = *live_queued;
    live_queued.reset();
    if (live_preparing->swell == live_settled.swell) {
      live_settled = *live_preparing;
      live_preparing.reset();
      return;
    }
    Weather w = live_baseline;
    const auto s = live_preparing->swell;
    w.swells[0] = {s.x, s.y, s.z};
    // Build off-thread, with no RenderingDevice use and no pointer to Surface.
    live_modes = std::async(std::launch::async,
        [w, n = timeline.n, bands = timeline.bs, seed = timeline.seed]() {
          return build(w, n, bands, seed);
        });
  }
}

Dictionary MinamoOcean::live_swell_state() {
  std::lock_guard<std::mutex> lock(guard);
  Dictionary state;
  if (!sea || sea->timeline.keys.empty() || live_baseline.swells.size() != 1)
    return state;
  state["revision"] = live_settled.revision;
  state["settled"] = live_settled.swell;
  state["has_target"] = live_target.has_value();
  state["target_revision"] = live_target ? live_target->revision : live_settled.revision;
  state["target"] = live_target ? live_target->swell : live_settled.swell;
  state["mix"] = live_target ? sea->timeline.at(live_time).mix : 0.0f;
  state["queued"] = live_preparing.has_value() || live_queued.has_value();
  state["seconds"] = previous >= 0 ? previous : live_time;
  return state;
}
bool MinamoOcean::inject(Vector2 center, double t, double radius,
                         double amplitude, double wavelength, double speed,
                         double life) {
  std::lock_guard<std::mutex> lock(guard);
  if (!sea || !center.is_finite() ||
      !std::isfinite(t + radius + amplitude + wavelength + speed + life) ||
      radius <= 0 || wavelength <= 0 || life <= 0 || speed < 0)
    return false;
  if (sea->packets.size() >= 16)
    return false;
  sea->packets.push_back(
      {center.x, center.y, t, radius, amplitude, wavelength, speed, life});
  return true;
}
bool MinamoOcean::set_medium(Vector2 flow, double density) {
  std::lock_guard<std::mutex> lock(guard);
  if (!sea || !flow.is_finite() || !std::isfinite(density) || density <= 0)
    return false;
  sea->current = {flow.x, 0, flow.y};
  sea->density = density;
  return true;
}
bool MinamoOcean::set_squall(Vector2 center, Vector2 velocity, double radius,
                             double energy, double angle, double rain) {
  std::lock_guard<std::mutex> lock(guard);
  if (!sea || !center.is_finite() || !velocity.is_finite() ||
      !std::isfinite(radius + energy + angle + rain) || radius <= 0 ||
      energy < 0 || rain < 0 || rain > 1)
    return false;
  sea->squall = {center.x, center.y, velocity.x, velocity.y,
                 radius,   energy,   angle,      rain};
  return true;
}
Dictionary MinamoOcean::view_state(double time, double ox, double oz) {
  std::lock_guard<std::mutex> lock(guard);
  Dictionary result;
  if (!sea || !std::isfinite(time + ox + oz))
    return result;
  auto &s = sea->squall;
  result["squall"] =
      Vector4(s.x + s.vx * time - ox, s.z + s.vz * time - oz, s.radius, s.rain);
  result["gust"] = Vector4(s.vx, s.vz, s.energy, s.dir);
  PackedVector2Array shift;
  shift.resize(4);
  int i = 0;
  for (auto b : sea->timeline.bs)
    shift.set(
        i++,
        Vector2(std::remainder(ox - sea->current.x * time, b.length) / b.length,
                std::remainder(oz - sea->current.z * time, b.length) /
                    b.length));
  result["shift"] = shift;
  PackedFloat32Array phases;
  for (i = 0; i < 5; i++) {
    double theta = s.dir + .36 * sin(17. * i), k = .49 + .39 * i;
    phases.push_back(
        float(std::remainder(k * (ox * cos(theta) + oz * sin(theta)) -
                                 sqrt(gravity * k) * time + 13. * i,
                             tau)));
  }
  result["phases"] = phases;
  Array packets;
  for (auto &p : sea->packets) {
    double age = time - p.start;
    if (age < 0 || age > p.lifetime * 18)
      continue;
    Array pair;
    pair.push_back(Vector4(p.x + age * sea->current.x - ox,
                           p.z + age * sea->current.z - oz, age, p.radius));
    pair.push_back(Vector4(p.amplitude, p.wavelength, p.speed, p.lifetime));
    packets.push_back(pair);
  }
  result["packets"] = packets;
  return result;
}
static Vector3 to_vec(V v) { return Vector3(v.x, v.y, v.z); }
Array MinamoOcean::sample_batch(const PackedVector3Array &points, double t) {
  std::lock_guard<std::mutex> lock(guard);
  Array result;
  if (!sea || sea->timeline.keys.empty() || !std::isfinite(t) ||
      points.is_empty())
    return result;
  sea->update(t);
  for (auto p : points) {
    if (!p.is_finite()) {
      result.push_back(Variant());
      continue;
    }
    auto sample = sea->query(p.x, p.z);
    Dictionary row;
    row["height"] = sample.surface.disp.y;
    row["normal"] = to_vec(sample.normal);
    row["velocity"] = to_vec(sample.surface.velocity);
    row["displacement"] = to_vec(sample.surface.disp);
    row["residual_m"] = sample.error;
    row["submergence"] = std::max(0., sample.surface.disp.y - p.y);
    row["current"] = to_vec(sea->current);
    row["density"] = sea->density;
    row["rain"] = sea->squall.rain * sea->squall.envelope(p.x, p.z, t);
    row["disturbance"] = sea->disturbance(p.x, p.z, t);
    result.push_back(row);
  }
  return result;
}
static const char *kernel =
#include "fft.glsl.inc"
    ;
static const char *mip_source =
#include "mips.glsl.inc"
    ;
bool MinamoOcean::gpu_init() {
  std::lock_guard<std::mutex> lock(guard);
  RD *rd = RD::get_singleton();
  if (!rd || !sea || sea->timeline.keys.empty() || shader.is_valid())
    return false;
  String error;
  RD::ShaderStageSPIRVData stage;
  stage.shader_stage = RD::SHADER_STAGE_COMPUTE;
  stage.spirv = rd->shader_compile_spirv_from_source(
      stage.shader_stage,
      String(kernel).replace(
          "GRID 256", String("GRID ") + String::num_int64(sea->timeline.n)),
      RD::SHADER_LANGUAGE_GLSL, &error);
  ERR_FAIL_COND_V_MSG(stage.spirv.is_empty(), false, error);
  Vector<RD::ShaderStageSPIRVData> stages;
  stages.push_back(stage);
  shader = rd->shader_create_from_spirv(stages, "Minamo FFT");
  if (!shader.is_valid())
    return false;
  pipeline = rd->compute_pipeline_create(shader);
  stage.spirv = rd->shader_compile_spirv_from_source(
      stage.shader_stage, mip_source, RD::SHADER_LANGUAGE_GLSL, &error);
  if (stage.spirv.is_empty()) {
    release();
    ERR_FAIL_V_MSG(false, error);
  }
  stages.write[0] = stage;
  mip_shader = rd->shader_create_from_spirv(stages, "Minamo moments");
  if (!mip_shader.is_valid()) {
    release();
    return false;
  }
  mip_pipe = rd->compute_pipeline_create(mip_shader);
  if (!mip_pipe.is_valid()) {
    release();
    return false;
  }
  int n = sea->timeline.n;
  int layers = int(sea->timeline.bs.size()), pixels = layers * (n * n);
  RD::TextureFormat fmt;
  fmt.texture_type = RD::TEXTURE_TYPE_2D_ARRAY;
  fmt.width = fmt.height = n;
  fmt.array_layers = layers;
  fmt.usage_bits = RD::TEXTURE_USAGE_STORAGE_BIT |
                   RD::TEXTURE_USAGE_SAMPLING_BIT |
                   RD::TEXTURE_USAGE_CAN_COPY_FROM_BIT;
  Vector<RD::Uniform> uniforms;
  for (int i = 0; i < 7; i++) {
    RD::Uniform u;
    u.binding = i;
    if (i < 4) {
      u.uniform_type = RD::UNIFORM_TYPE_STORAGE_BUFFER;
      resources[i] = rd->storage_buffer_create(pixels * (i < 2    ? 16
                                                         : i == 2 ? 32
                                                                  : 4));
    } else {
      u.uniform_type = RD::UNIFORM_TYPE_IMAGE;
      fmt.format = i == 4 ? RD::DATA_FORMAT_R32G32B32A32_SFLOAT
                          : RD::DATA_FORMAT_R16G16B16A16_SFLOAT;
      fmt.mipmaps = i > 4 ? 1 + int(std::log2(n)) : 1;
      resources[i] = rd->texture_create(fmt, RD::TextureView());
    }
    if (!resources[i].is_valid()) {
      release();
      return false;
    }
    if (i >= 5) {
      auto &views = mip_views[i - 5];
      for (int lod = 0; (1 << lod) <= n; lod++) {
        views[lod] = rd->texture_create_shared_from_slice(
            RD::TextureView(), resources[i], 0, lod, 1,
            RD::TEXTURE_SLICE_2D_ARRAY, layers);
        if (!views[lod].is_valid()) {
          release();
          return false;
        }
        if (lod > 0) {
          Vector<RD::Uniform> pair;
          for (int k = 0; k < 2; k++) {
            RD::Uniform level;
            level.binding = k;
            level.uniform_type = RD::UNIFORM_TYPE_IMAGE;
            level.append_id(views[lod - 1 + k]);
            pair.push_back(level);
          }
          auto &set = mip_sets[i - 5][lod - 1];
          set = rd->uniform_set_create(pair, mip_shader, 0);
          if (!set.is_valid()) {
            release();
            return false;
          }
        }
      }
    }
    u.append_id(i >= 5 ? mip_views[i - 5][0] : resources[i]);
    uniforms.push_back(u);
  }
  bindings = rd->uniform_set_create(uniforms, shader, 0);
  if (!bindings.is_valid() || !pipeline.is_valid()) {
    release();
    return false;
  }
  return true;
}
void MinamoOcean::gpu_step(double t) {
  std::lock_guard<std::mutex> lock(guard);
  if (!bindings.is_valid() || !std::isfinite(t) || t == previous)
    return;
  auto rd = RD::get_singleton();
  auto &tl = sea->timeline;
  auto frame = tl.at(t);
  int n = tl.n;
  int layers = int(tl.bs.size());
  // Rebase long sessions in double precision, preserving conjugate phase.
  double base = floor(t / 128.) * 128.;
  for (int j = 0; j < 2; j++) {
    auto src = j ? frame.b : frame.a;
    if (uploaded[j] == src && epoch == base)
      continue;
    uploaded[j] = src;
    std::vector<Mode> rotated;
    if (base != 0) {
      rotated.assign(src, src + layers * (n * n));
      for (int i = 0; i < layers * (n * n); i++) {
        double k = hypot(i % n - n / 2, (i / n) % n - n / 2) * tau /
                   tl.bs[i / (n * n)].length;
        auto phase = std::polar(
            1.f, float(std::remainder(float(sqrt(gravity * k)) * base, tau)));
        rotated[i].a *= phase;
        rotated[i].b *= conj(phase);
      }
      src = rotated.data();
    }
    static_assert(sizeof(Mode) == 16);
    rd->buffer_update(resources[j], 0, layers * (n * n) * sizeof(Mode), src);
  }
  epoch = base;
  struct Params {
    int pass;
    float seconds, weight, dt, lengths[4], chop, reserved, decay, gain;
  } p{0,
      float(t - base),
      frame.mix,
      previous < 0 || t < previous ? -1.f : float(t - previous),
      {250, 37, 7.3f, 1861},
      sea->chop,
      0,
      .6f,
      1.6f};
  previous = t;
  rd->capture_timestamp("Minamo FFT begin");
  auto list = rd->compute_list_begin();
  rd->compute_list_bind_compute_pipeline(list, pipeline);
  rd->compute_list_bind_uniform_set(list, bindings, 0);
  for (; p.pass < 4; p.pass++) {
    if (p.pass)
      rd->compute_list_add_barrier(list);
    rd->compute_list_set_push_constant(list, &p, sizeof(p));
    rd->compute_list_dispatch(list, n, layers,
                              p.pass == 0 || p.pass == 3 ? 1 : 4);
  }
  rd->compute_list_end();
  rd->capture_timestamp("Minamo moments begin");
  for (int lod = 0; (1 << lod) < n; lod++) {
    // Each level reads the previous slice. End the list for RenderGraph
    // dependency tracking.
    auto cmd = rd->compute_list_begin();
    rd->compute_list_bind_compute_pipeline(cmd, mip_pipe);
    for (auto &sets : mip_sets) {
      rd->compute_list_bind_uniform_set(cmd, sets[lod], 0);
      const int groups = ((n >> (lod + 1)) + 7) / 8;
      rd->compute_list_dispatch(cmd, groups, groups, layers);
    }
    rd->compute_list_end();
  }
  rd->capture_timestamp("Minamo FFT end");
}
RID MinamoOcean::gpu_texture(int slot) {
  std::lock_guard<std::mutex> lock(guard);
  return slot >= 0 && slot < 3 ? resources[slot + 4] : RID();
}
// For offline parity tests only. Runtime queries never request a readback.
PackedByteArray MinamoOcean::inspect_layer(int layer) {
  std::lock_guard<std::mutex> lock(guard);
  if (!bindings.is_valid() || layer < 0 ||
      layer >= int(sea->timeline.bs.size()))
    return {};
  return RD::get_singleton()->texture_get_data(resources[4], layer);
}
void MinamoOcean::release() {
  auto rd = RD::get_singleton();
  if (bindings.is_valid())
    rd->free_rid(bindings);
  if (pipeline.is_valid())
    rd->free_rid(pipeline);
  for (auto &sets : mip_sets)
    for (auto &r : sets) {
      if (r.is_valid())
        rd->free_rid(r);
      r = RID();
    }
  for (auto &views : mip_views)
    for (auto &r : views) {
      if (r.is_valid())
        rd->free_rid(r);
      r = RID();
    }
  if (mip_pipe.is_valid())
    rd->free_rid(mip_pipe);
  if (mip_shader.is_valid())
    rd->free_rid(mip_shader);
  mip_pipe = mip_shader = RID();
  for (auto &rid : resources) {
    if (rid.is_valid())
      rd->free_rid(rid);
    rid = RID();
  }
  if (shader.is_valid())
    rd->free_rid(shader);
  shader = pipeline = bindings = RID();
  uploaded[0] = uploaded[1] = nullptr;
  previous = epoch = -1;
}
void MinamoOcean::gpu_release() {
  std::lock_guard<std::mutex> lock(guard);
  release();
}

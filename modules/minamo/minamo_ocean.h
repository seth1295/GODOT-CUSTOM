#pragma once
#include "core/object/ref_counted.h"
#include "surface.h"
#include <memory>
#include <mutex>
#include <optional>
class MinamoOcean : public RefCounted {
  GDCLASS(MinamoOcean, RefCounted);
  std::unique_ptr<minamo::Surface> sea;
  std::mutex guard;
  RID mip_shader, mip_pipe, mip_views[2][10], mip_sets[2][9];
  RID shader, pipeline, bindings, resources[7];
  const minamo::Mode *uploaded[2] = {};
  double epoch = -1, previous = -1;
  struct LiveRequest {
    int64_t revision;
    Vector3 swell;
  };
  minamo::Weather live_baseline;
  std::optional<LiveRequest> live_queued, live_preparing, live_target;
  LiveRequest live_settled{0, Vector3()};
  std::future<std::vector<minamo::Mode>> live_modes;
  double live_time = 0, live_end = 0;
  int64_t live_revision = 0;
  bool live_enabled = false;
  void live_invalidate();
  void release();

protected:
  static void _bind_methods();

public:
  bool configure(int resolution, bool extended, int64_t seed);
  bool add_weather(double time, double speed, double fetch, double radians,
                   const PackedVector3Array &swells);
  bool request_live_swell(Vector3 swell, int64_t revision);
  void advance_live_swell(double time);
  Dictionary live_swell_state();
  bool inject(Vector2 center, double time, double radius, double amplitude,
              double wavelength, double speed, double life);
  Array sample_batch(const PackedVector3Array &points, double time);
  bool set_medium(Vector2 flow, double density);
  bool set_squall(Vector2 start, Vector2 velocity, double radius, double energy,
                  double angle, double rain);
  Dictionary view_state(double time, double origin_x, double origin_z);
  bool gpu_init();
  void gpu_step(double time);
  RID gpu_texture(int slot);
  void gpu_release();
  PackedByteArray inspect_layer(int layer);
};

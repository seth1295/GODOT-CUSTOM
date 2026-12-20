#pragma once
#include "core/object/ref_counted.h"
// One instance per view. All methods must be executed on the RD render thread.
class MinamoOptics : public RefCounted {
  GDCLASS(MinamoOptics, RefCounted);
  RID shader, pipe, nearest, linear, uniforms, film, flux;
  Vector2i previous_size;

protected:
  static void _bind_methods();

public:
  bool initialize(const String &source);
  void process_view(const Array &textures, Vector2i size,
                    const PackedFloat32Array &params, int layers, int events,
                    int steps);
  void release();
};

#pragma once
#include "core/object/ref_counted.h"
#include "core/variant/variant.h"
#include "nt_core.hpp"
class NTIslandStore: public RefCounted {
 GDCLASS(NTIslandStore,RefCounted);
 nt::Archive archive; double error_pixels=6.,projection_pixels=528.;
 protected: static void _bind_methods();
 public:
 bool open_archive(const String &path,int64_t budget,int threads);
 double sample_height(double x,double z,int lod);
 Dictionary get_archive_info() const;
 Dictionary get_counters();
 void set_lod_error(double pixels,double projection);
 PackedInt64Array select_patches(double x,double z,double above,double radius,int q,double factor);
 void prefetch(double x,double z,int lod,double radius);
 Array patch_arrays(int64_t x,int64_t z,int lod,int mask,int grid);
 PackedFloat32Array block_heights(const Vector3i &origin,const Vector3i &size,int lod,double voxel_spacing,Vector2 offset);
};
// GODOT-CUSTOM: native queries and transactions against VoxelLodTerrain's existing store.
#include "voxel_lod_terrain.h"

#ifdef ZN_GODOT
#include "core/object/class_db.h"
#include "core/os/thread.h"
#include <cmath>
#include <limits>

namespace zylann::voxel {
namespace {
static constexpr uint32_t WORLD_MASK = (1u << VoxelBuffer::CHANNEL_SDF) | (1u << VoxelBuffer::CHANNEL_TYPE);
static constexpr int MAX_PATCH_AXIS = 64;

bool checked_patch(const VoxelLodTerrain &p, Vector3i origin, Vector3i size) {
	const Box3i bounds = p.get_voxel_bounds();
	for (int a = 0; a < 3; ++a) {
		if (size[a] < 1 || size[a] > MAX_PATCH_AXIS || origin[a] < bounds.position[a] ||
				int64_t(origin[a]) + size[a] > int64_t(bounds.position[a]) + bounds.size[a]) {
			return false;
		}
	}
	return true;
}

// One scalar spacing cannot represent a sheared/nonuniform grid. Fail explicitly.
real_t lattice_spacing(const VoxelLodTerrain &p) {
	const Basis b = p.get_global_transform().basis;
	const Vector3 x = b.get_column(0), y = b.get_column(1), z = b.get_column(2);
	const real_t s = x.length();
	if (!Math::is_finite(s) || s <= CMP_EPSILON || !Math::is_equal_approx(s, y.length()) ||
			!Math::is_equal_approx(s, z.length()) || !Math::is_zero_approx(x.dot(y)/(s*s)) ||
			!Math::is_zero_approx(x.dot(z)/(s*s)) || !Math::is_zero_approx(y.dot(z)/(s*s))) {
		return 0;
	}
	return s;
}

Dictionary reject(Error why) {
	Dictionary d;
	d["ok"] = false;
	d["error"] = int(why);
	return d;
}
}

Dictionary VoxelLodTerrain::read_material_patch(Vector3i origin, Vector3i size) const {
	if (!::Thread::is_main_thread()) return reject(ERR_UNAVAILABLE);
	if (!is_inside_tree() || !checked_patch(*this, origin, size)) return reject(ERR_INVALID_PARAMETER);
	const real_t spacing = lattice_spacing(*this);
	if (spacing <= 0) return reject(ERR_INVALID_PARAMETER);
	const Box3i box(origin, size);
	auto &storage = get_storage();
	if (!storage.is_area_loaded(box)) return reject(ERR_BUSY);
	VoxelBuffer tmp(VoxelBuffer::ALLOCATOR_POOL);
	const VoxelFormat fmt = storage.get_format();
	tmp.create(size, &fmt);
	if (!storage.copy_checked(origin, tmp, WORLD_MASK, false, true)) return reject(ERR_BUSY);
	const int count = size.x * size.y * size.z;
	PackedFloat32Array sdf;
	PackedInt32Array ids;
	sdf.resize(count); ids.resize(count);
	float *sd = sdf.ptrw(); int32_t *id = ids.ptrw();
	for (int z = 0, i = 0; z < size.z; ++z) {
		for (int x = 0; x < size.x; ++x) {
			for (int y = 0; y < size.y; ++y, ++i) {
				sd[i] = tmp.get_voxel_f(x,y,z,VoxelBuffer::CHANNEL_SDF) * spacing;
				const uint64_t raw_id = tmp.get_voxel(x,y,z,VoxelBuffer::CHANNEL_TYPE);
				if (raw_id > INT32_MAX) return reject(ERR_INVALID_DATA);
				id[i] = int32_t(raw_id);
			}
		}
	}
	Dictionary out;
	out["ok"] = true; out["error"] = int(OK); out["origin"] = origin; out["size"] = size;
	out["sdf_metres"] = sdf; out["material_ids"] = ids; out["spacing_metres"] = spacing;
	return out;
}

Dictionary VoxelLodTerrain::sample_world_material(Vector3 world) const {
	if (!::Thread::is_main_thread()) return reject(ERR_UNAVAILABLE);
	if (!is_inside_tree() || !world.is_finite() || lattice_spacing(*this) <= 0) return reject(ERR_INVALID_PARAMETER);
	const Vector3 v = to_local(world).round();
	const Box3i bounds = get_voxel_bounds();
	for (int i=0; i<3; ++i) {
		if (!Math::is_finite(v[i]) || double(v[i]) < bounds.position[i] ||
			double(v[i]) >= int64_t(bounds.position[i]) + bounds.size[i]) return reject(ERR_INVALID_PARAMETER);
	}
	const Vector3i local(v);
	Dictionary out = read_material_patch(local, Vector3i(1,1,1));
	if (bool(out["ok"])) {
		const PackedFloat32Array s = out["sdf_metres"];
		const PackedInt32Array m = out["material_ids"];
		out["sdf"] = s[0]; out["material_id"] = m[0]; out["occupied"] = s[0] < 0;
	}
	return out;
}

Error VoxelLodTerrain::commit_material_patch(Vector3i origin, Vector3i size,
		const PackedFloat32Array &sdf_metres, const PackedInt32Array &material_ids) {
	if (!::Thread::is_main_thread()) return ERR_UNAVAILABLE;
	if (!is_inside_tree() || !checked_patch(*this, origin, size)) return ERR_INVALID_PARAMETER;
	const real_t spacing = lattice_spacing(*this);
	if (spacing <= 0) return ERR_INVALID_PARAMETER;
	const int count = size.x * size.y * size.z;
	if (count != sdf_metres.size() || count != material_ids.size()) return ERR_INVALID_PARAMETER;
	const Box3i box(origin,size);
	auto &storage = get_storage();
	if (!storage.is_area_loaded(box)) return ERR_BUSY;
	const VoxelFormat fmt = storage.get_format();
	const uint32_t bits = VoxelBuffer::get_depth_bit_count(fmt.depths[VoxelBuffer::CHANNEL_TYPE]);
	const uint64_t max_id = bits >= 32 ? uint64_t(INT32_MAX) : (uint64_t(1) << bits) - 1;
	const float *s = sdf_metres.ptr(); const int32_t *m = material_ids.ptr();
	for (int i=0; i<count; ++i) {
		if (!std::isfinite(s[i]) || !std::isfinite(float(s[i]/spacing)) || m[i]<0 || uint64_t(m[i])>max_id) return ERR_INVALID_PARAMETER;
	}
	VoxelBuffer tmp(VoxelBuffer::ALLOCATOR_POOL);
	tmp.create(size,&fmt);
	for (int z=0,i=0;z<size.z;++z) for (int x=0;x<size.x;++x) for (int y=0;y<size.y;++y,++i) {
		tmp.set_voxel_f(s[i]/spacing,x,y,z,VoxelBuffer::CHANNEL_SDF);
		tmp.set_voxel(m[i],x,y,z,VoxelBuffer::CHANNEL_TYPE);
	}
	tmp.compress_uniform_channels();
	// Pre-generate existing terrain before selectively replacing these two channels. Do not clear metadata.
	storage.pre_generate_box(box);
	if (!storage.paste_resident_edit(origin, tmp, WORLD_MASK)) return ERR_BUSY;
	post_edit_area(box,true);
	return OK;
}

void VoxelLodTerrain::world_patch_invalidated(Vector3i origin, Vector3i size) {
	if (is_inside_tree()) {
		const AABB world = get_global_transform().xform(AABB(Vector3(origin),Vector3(size)));
		emit_signal("volume_invalidated",world,origin,size);
	}
}

void VoxelLodTerrain::bind_world_access() {
	ClassDB::bind_method(D_METHOD("read_material_patch","origin","size"), &VoxelLodTerrain::read_material_patch);
	ClassDB::bind_method(D_METHOD("sample_world_material","world_position"), &VoxelLodTerrain::sample_world_material);
	ClassDB::bind_method(D_METHOD("commit_material_patch","origin","size","sdf_metres","material_ids"), &VoxelLodTerrain::commit_material_patch);
	ClassDB::bind_method(D_METHOD("_world_patch_invalidated","origin","size"), &VoxelLodTerrain::world_patch_invalidated);
	ADD_SIGNAL(MethodInfo("volume_invalidated",PropertyInfo(Variant::AABB,"world_bounds"),
			PropertyInfo(Variant::VECTOR3I,"voxel_origin"),PropertyInfo(Variant::VECTOR3I,"voxel_size")));
}
}
#endif


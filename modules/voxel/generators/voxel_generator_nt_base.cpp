#include "voxel_generator_nt_base.h"
#if defined(ZN_GODOT) && defined(MODULE_NATIVE_TERRAIN_ENABLED)
#include "core/object/class_db.h"
#include "core/os/thread.h"
#include <cmath>
namespace zylann::voxel {
void VoxelGeneratorNTBase::_bind_methods() {
	ClassDB::bind_method(D_METHOD("configure","opened_archive","metres_per_voxel","world_origin_metres","default_material_id"),&VoxelGeneratorNTBase::configure);
}
Error VoxelGeneratorNTBase::configure(const Ref<NTIslandStore> &source, double scale, const Vector3 &offset, int material_id) {
	if (!Thread::is_main_thread()) return ERR_UNAVAILABLE;
	if (store.is_valid()) return ERR_ALREADY_IN_USE;
	if (source.is_null() || source->get_archive_info().is_empty() || !std::isfinite(scale) || scale <= 0 || !offset.is_finite() || material_id<0 || material_id>65535)
		return ERR_INVALID_PARAMETER;
	spacing=scale; origin_metres=offset; soil_id=material_id; store=source;
	return OK;
}
int VoxelGeneratorNTBase::get_used_channels_mask() const {
	return (1u<<VoxelBuffer::CHANNEL_SDF) | (1u<<VoxelBuffer::CHANNEL_TYPE);
}
VoxelGenerator::Result VoxelGeneratorNTBase::generate_block(VoxelQueryData q) {
	Result result; // Do not infer a no-detail LOD from a coarse heightfield sample.
	if (store.is_null() || q.lod>24) return result;
	auto &b=q.voxel_buffer;
	const Vector3i size=b.get_size();
	const PackedFloat32Array heights=store->block_heights(q.origin_in_voxels,size,q.lod,spacing,Vector2(origin_metres.x,origin_metres.z));
	if (heights.size()!=int64_t(size.x)*size.z) return result;
	const float *h=heights.ptr();
	const int64_t stride=int64_t(1)<<q.lod;
	for (int z=0;z<size.z;++z) for (int x=0;x<size.x;++x) {
		const double elevation=h[z*size.x+x];
		for (int y=0;y<size.y;++y) {
			const double wy=origin_metres.y+double(int64_t(q.origin_in_voxels.y)+y*stride)*spacing;
			const double sdf=std::isfinite(elevation)?(wy-elevation)/spacing:1000.;
			b.set_voxel_f(sdf,x,y,z,VoxelBuffer::CHANNEL_SDF);
			b.set_voxel(sdf<0?soil_id:0,x,y,z,VoxelBuffer::CHANNEL_TYPE);
		}
	}
	b.compress_uniform_channels();return result;
}
}
#endif


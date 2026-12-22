#pragma once
#ifdef ZN_GODOT
#include "modules/modules_enabled.gen.h"
#ifdef MODULE_NATIVE_TERRAIN_ENABLED
#include "modules/native_terrain/nt_store.h"
#include "modules/voxel/generators/voxel_generator.h"
namespace zylann::voxel {
// Immutable initialization; publish/configure before assigning the generator to a terrain.
class VoxelGeneratorNTBase : public VoxelGenerator {
	GDCLASS(VoxelGeneratorNTBase, VoxelGenerator)
	Ref<NTIslandStore> store;
	Vector3 origin_metres;
	double spacing = 1;
	int soil_id = 0;
protected:
	static void _bind_methods();
public:
	Error configure(const Ref<NTIslandStore> &source, double metres_per_voxel, const Vector3 &world_origin_metres, int material_id);
	Result generate_block(VoxelQueryData q) override;
	int get_used_channels_mask() const override;
};
}
#endif
#endif


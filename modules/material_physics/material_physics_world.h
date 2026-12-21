// MaterialPhysicsLab: original in-house implementation.
#pragma once
#include "core/object/ref_counted.h"
#include "core/variant/variant.h"
#include "material_domain.h"
#include "material_journal.h"
#include <mutex>
class MaterialPhysicsWorld : public RefCounted {
 GDCLASS(MaterialPhysicsWorld, RefCounted);
 mpl::Domain domain; mpl::Journal journal; std::mutex gate; std::string world_key;
 std::map<mpl::P,std::pair<double,int>> after;int64_t revision=0;bool replay_pending=false;
 Vector3 world_origin;double spacing=.5;int sdf_channel=-1,id_channel=-1;
 struct Cold{int64_t rev=0,mg=0;};
 std::map<mpl::P,Cold> cold;
 std::string page_key(mpl::P tile)const; bool restore_pages(Vector3i o,Vector3i n); int64_t cold_mass()const;
 bool persist();bool project(Object*tool, const std::map<mpl::P,std::pair<double,int>>& changes);
protected: static void _bind_methods();
public:
 bool open_world(const String&database,const String&world_signature,double voxel_metres,Vector3 world_origin_metres);
 bool configure_material(const Dictionary& properties);
 bool lease_voxels(Object*tool,Vector3i origin,Vector3i size,const Callable& host_material);
 int64_t excavate(Vector3i p,int id,int64_t milligrams);
 bool deposit(Vector3i p,int id,int64_t milligrams);
 bool set_moisture(Vector3i p,double saturation,double pore_pressure_pa);
 bool compact(Vector3i p,double pressure_pa);bool apply_hydraulic_shear(Vector3i p,Vector3i to,double shear_pa,double seconds);bool apply_surface_flux(Vector3i p,double rainfall_mps,double evaporation_mps,double seconds);
 void set_worker_count(int count);void step(int budget);bool commit_voxels(Object*tool);bool replay_voxels(Object*tool);
 Dictionary get_cell_state(Vector3i p);Dictionary get_diagnostics(); bool unload_region(Vector3i origin,Vector3i size);
 int64_t finish_boundary_transfers(Vector3i origin, Vector3i size, int max_parcels);
};
// MaterialPhysicsLab: original in-house implementation.
#include "material_physics_world.h"
#include "core/object/class_db.h"
#include "core/config/project_settings.h"
#include <algorithm>
#include <sstream>
#include <iomanip>
#include <locale>
namespace {
mpl::P cv(Vector3i p){return {p.x,p.y,p.z};}
Vector3i gv(mpl::P p){return Vector3i(p.x,p.y,p.z);}
mpl::P pg(mpl::P p){auto div=[](int v){return v/16-((v<0&&v%16)?1:0);};return{div(p.x),div(p.y),div(p.z)};}
using Images=std::map<mpl::P,std::pair<double,int>>;
std::string image_bytes(const Images&im){std::ostringstream o;o.imbue(std::locale::classic());o<<std::setprecision(17)<<im.size()<<'\n';for(auto&e:im)o<<e.first.x<<' '<<e.first.y<<' '<<e.first.z<<' '<<e.second.first<<' '<<e.second.second<<'\n';return o.str();}
bool read_images(std::istream&in,Images&out){size_t n=0;if(!(in>>n)||n>16000000)return false;for(size_t i=0;i<n;i++){mpl::P p;double s;int id;if(!(in>>p.x>>p.y>>p.z>>s>>id)||!std::isfinite(s)||id<0||id>255||!out.emplace(p,std::make_pair(s,id)).second)return false;}return true;}
int bucket(int v){int d=v/8;return v<0&&v%8?d-1:d;}
bool region(Vector3i o,Vector3i n){return n.x>0&&n.y>0&&n.z>0&&n.x<=256&&n.y<=256&&n.z<=256&&int64_t(n.x)*n.y*n.z<=1048576&&std::abs(int64_t(o.x))<2147483000&&std::abs(int64_t(o.y))<2147483000&&std::abs(int64_t(o.z))<2147483000;}
Ref<RefCounted> buffer(Vector3i n){Object*ob=ClassDB::instantiate("VoxelBuffer");Ref<RefCounted>b(Object::cast_to<RefCounted>(ob));if(b.is_valid())b->call("create",n.x,n.y,n.z);return b;}
// The accepted native voxel module owns the SDF + TYPE channel pair.
// The legacy VoxelTool adapter remains available for the original lab callers.
bool native_terrain(Object *terrain) {
 return terrain && terrain->has_method("read_material_patch") && terrain->has_method("commit_material_patch");
}
bool native_transform_matches(Object *terrain, double spacing, Vector3 origin) {
 const Variant value=terrain->call("get_global_transform");
 if(value.get_type()!=Variant::TRANSFORM3D)return false;
 const Transform3D tr=value;
 if(!tr.origin.is_equal_approx(origin))return false;
 for(int a=0;a<3;++a){
  Vector3 axis;axis[a]=spacing;
  if(!tr.basis.get_column(a).is_equal_approx(axis))return false;
 }
 return true;
}
struct NativePatch {
 Vector3i origin,size;
 PackedFloat32Array sdf;
 PackedInt32Array ids;
};
bool read_native_patch(Object *terrain,Vector3i o,Vector3i n,double spacing,NativePatch &out) {
 const Variant result=terrain->call("read_material_patch",o,n);
 if(result.get_type()!=Variant::DICTIONARY)return false;
 const Dictionary d=result;
 if(!bool(d.get("ok",false))||int(d.get("error",FAILED))!=OK)return false;
 if(!Math::is_equal_approx(double(d.get("spacing_metres",0.)),spacing))return false;
 if(Vector3i(d.get("origin",Vector3i()))!=o||Vector3i(d.get("size",Vector3i()))!=n)return false;
 if(d.get("sdf_metres",Variant()).get_type()!=Variant::PACKED_FLOAT32_ARRAY||d.get("material_ids",Variant()).get_type()!=Variant::PACKED_INT32_ARRAY)return false;
 out.origin=o;out.size=n;out.sdf=d["sdf_metres"];out.ids=d["material_ids"];
 const int count=n.x*n.y*n.z;
 if(out.sdf.size()!=count||out.ids.size()!=count)return false;
 for(int i=0;i<count;++i)if(!std::isfinite(out.sdf[i])||out.ids[i]<0||out.ids[i]>255)return false;
 return true;
}
bool commit_native_patch(Object *terrain,const NativePatch &patch) {
 const Variant result=terrain->call("commit_material_patch",patch.origin,patch.size,patch.sdf,patch.ids);
 return result.get_type()==Variant::INT&&int(result)==OK;
}
int patch_index(Vector3i p,Vector3i size){return (p.z*size.x+p.x)*size.y+p.y;}
std::string utf(const String&s){auto u=s.utf8();return std::string(u.get_data(),u.length());}
}
void MaterialPhysicsWorld::_bind_methods(){
 ClassDB::bind_method(D_METHOD("open_world","database","world_signature","voxel_metres","world_origin_metres"),&MaterialPhysicsWorld::open_world);
 ClassDB::bind_method(D_METHOD("configure_material","properties"),&MaterialPhysicsWorld::configure_material);
 ClassDB::bind_method(D_METHOD("lease_voxels","voxel_tool","origin","size","host_material"),&MaterialPhysicsWorld::lease_voxels);
 ClassDB::bind_method(D_METHOD("excavate","voxel","material_id","milligrams"),&MaterialPhysicsWorld::excavate);
 ClassDB::bind_method(D_METHOD("deposit","voxel","material_id","milligrams"),&MaterialPhysicsWorld::deposit);
 ClassDB::bind_method(D_METHOD("set_moisture","voxel","saturation","pore_pressure_pa"),&MaterialPhysicsWorld::set_moisture);
 ClassDB::bind_method(D_METHOD("apply_surface_flux","voxel","rainfall_mps","evaporation_mps","seconds"),&MaterialPhysicsWorld::apply_surface_flux);
 ClassDB::bind_method(D_METHOD("apply_hydraulic_shear","source","destination","shear_pa","seconds"),&MaterialPhysicsWorld::apply_hydraulic_shear);
 ClassDB::bind_method(D_METHOD("compact","voxel","pressure_pa"),&MaterialPhysicsWorld::compact);
 ClassDB::bind_method(D_METHOD("set_worker_count","count"),&MaterialPhysicsWorld::set_worker_count);
 ClassDB::bind_method(D_METHOD("step","cell_budget"),&MaterialPhysicsWorld::step);
 ClassDB::bind_method(D_METHOD("commit_voxels","voxel_tool"),&MaterialPhysicsWorld::commit_voxels);
 ClassDB::bind_method(D_METHOD("replay_voxels","voxel_tool"),&MaterialPhysicsWorld::replay_voxels);
 ClassDB::bind_method(D_METHOD("get_cell_state","voxel"),&MaterialPhysicsWorld::get_cell_state);
 ClassDB::bind_method(D_METHOD("get_diagnostics"),&MaterialPhysicsWorld::get_diagnostics);
 ClassDB::bind_method(D_METHOD("unload_region","origin","size"),&MaterialPhysicsWorld::unload_region);
 ClassDB::bind_method(D_METHOD("finish_boundary_transfers","origin","size","max_parcels"),&MaterialPhysicsWorld::finish_boundary_transfers);
 ADD_SIGNAL(MethodInfo("surface_invalidated",PropertyInfo(Variant::AABB,"world_bounds")));
}
bool MaterialPhysicsWorld::open_world(const String&path,const String&key,double dx,Vector3 origin){
 std::lock_guard<std::mutex>g(gate);if(!world_key.empty()||path.is_empty()||key.is_empty()||!std::isfinite(dx)||dx<.001||dx>100||!origin.is_finite()||!ClassDB::class_exists("VoxelBuffer"))return false;
 bool valid=false;sdf_channel=ClassDB::get_integer_constant("VoxelBuffer","CHANNEL_SDF",&valid);if(!valid)return false;id_channel=ClassDB::get_integer_constant("VoxelBuffer","CHANNEL_INDICES",&valid);if(!valid||sdf_channel<0||id_channel<0||sdf_channel>30||id_channel>30||id_channel==sdf_channel)return false;
 if(!journal.open(utf(ProjectSettings::get_singleton()->globalize_path(path))))return false;
 std::ostringstream sig;sig.imbue(std::locale::classic());sig<<std::setprecision(17)<<utf(key)<<"|dx="<<dx<<"|origin="<<origin.x<<','<<origin.y<<','<<origin.z;
 std::string snap,post;if(!journal.load(sig.str(),revision,snap,post))return false;if(revision&&!domain.restore(snap))return false;if(revision&&domain.dx!=dx)return false;
 std::istringstream in(post);in.imbue(std::locale::classic());size_t n=0;
 if(revision){if(!read_images(in,after)||!(in>>n)||n>10000000)return false;
 for(size_t i=0;i<n;i++){mpl::P p;Cold c;if(!(in>>p.x>>p.y>>p.z>>c.rev>>c.mg)||c.rev<1||c.mg<0||!cold.emplace(p,c).second)return false;}}
 domain.dx=spacing=dx;world_origin=origin;world_key=sig.str();replay_pending=!after.empty();return true;
}
bool MaterialPhysicsWorld::configure_material(const Dictionary&v){
 std::lock_guard<std::mutex>g(gate);mpl::Profile m;m.id=int(v.get("id",0));if(world_key.empty())return false;if(domain.profiles.count(m.id))return true;
 m.initial_void=v.get("porosity",.38);double bulk=v.get("dry_bulk_density_kg_m3",1643.);m.grain_density=v.get("particle_density_kg_m3",bulk/(1.-m.initial_void));m.friction_deg=v.get("friction_angle_deg",34.);m.repose_deg=v.get("repose_deg",m.friction_deg);
 m.cohesion_pa=1000.*double(v.get("cohesion_kpa",0.));m.tensile_pa=v.get("tensile_pa",0.);m.compressive_pa=v.get("compressive_pa",100000.);m.capillary_pa=v.get("capillary_pa",0.);
 m.conductivity_mps=v.get("hydraulic_conductivity_m_s",1e-5);m.erosion_pa=v.get("erosion_pa",10.);m.mobility=v.get("mobility",1.);m.rock=v.get("rock",false);
 m.d10_mm=v.get("d10_mm",.03);m.d50_mm=v.get("d50_mm",.2);m.d90_mm=v.get("d90_mm",2.);return domain.add_profile(m);
}
bool MaterialPhysicsWorld::lease_voxels(Object*tool,Vector3i o,Vector3i n,const Callable& material){
 if(world_key.empty()||!tool||!region(o,n))return false;
 struct Initial{mpl::P p;double fill;int id;};std::vector<Initial> inputs;inputs.reserve(size_t(n.x)*n.y*n.z);
 auto append=[&](Vector3i p,double sdf,int id){
  if(!std::isfinite(sdf))return false;
  double f=std::clamp(.5-sdf,0.,1.);
  if(f>0&&!id&&material.is_valid())id=int(material.call(world_origin+Vector3(p)*spacing));
  inputs.push_back({cv(p),f,id});return true;
 };
 if(native_terrain(tool)){
  if(!native_transform_matches(tool,spacing,world_origin))return false;
  // Native patch bounds are 64 samples per axis. Stage all reads before
  // changing the physical ownership ledger; unavailable blocks are not air.
  constexpr int tile=64;
  for(int z=0;z<n.z;z+=tile)for(int x=0;x<n.x;x+=tile)for(int y=0;y<n.y;y+=tile){
   const Vector3i offset(x,y,z),sz(std::min(tile,n.x-x),std::min(tile,n.y-y),std::min(tile,n.z-z));
   NativePatch patch;
   if(!read_native_patch(tool,o+offset,sz,spacing,patch))return false;
   for(int pz=0;pz<sz.z;++pz)for(int px=0;px<sz.x;++px)for(int py=0;py<sz.y;++py){
    const Vector3i q(px,py,pz);const int i=patch_index(q,sz);
    if(!append(patch.origin+q,double(patch.sdf[i])/spacing,patch.ids[i]))return false;
   }
  }
 }else{
  if(!bool(tool->call("is_area_editable",AABB(Vector3(o),Vector3(n)))))return false;
  Ref<RefCounted>b=buffer(n);if(b.is_null())return false;tool->call("copy",o,b,(1<<sdf_channel)|(1<<id_channel),false);
  for(int z=0;z<n.z;z++)for(int x=0;x<n.x;x++)for(int y=0;y<n.y;y++){
   if(!append(o+Vector3i(x,y,z),double(b->call("get_voxel_f",x,y,z,sdf_channel)),int(b->call("get_voxel",x,y,z,id_channel))))return false;
  }
 }
 std::lock_guard<std::mutex>g(gate);if(world_key.empty()||replay_pending||!restore_pages(o,n))return false;
 if(replay_pending){if(!project(tool,after))return false;replay_pending=false;domain.dirty.clear();}
 for(auto&e:inputs)if(!domain.known(e.p)&&e.fill>0&&!domain.profiles.count(e.id))return false;
 for(auto&e:inputs){if(domain.known(e.p))continue;domain.open_cell(e.p);if(e.fill>0){auto&m=domain.profiles.at(e.id);auto amount=mpl::Mass(std::floor(e.fill*spacing*spacing*spacing*m.grain_density*(1.-m.initial_void)*1e6));if(amount>0&&!domain.add(e.p,e.id,amount))return false;}domain.dirty.erase(e.p);}
 return true;
}
int64_t MaterialPhysicsWorld::excavate(Vector3i p,int id,int64_t mass){std::lock_guard<std::mutex>g(gate);return replay_pending?0:domain.take(cv(p),id,mass);}
bool MaterialPhysicsWorld::deposit(Vector3i p,int id,int64_t mass){std::lock_guard<std::mutex>g(gate);return !replay_pending&&!domain.reserved.count(cv(p))&&domain.add(cv(p),id,mass);}
bool MaterialPhysicsWorld::set_moisture(Vector3i p,double s,double u){std::lock_guard<std::mutex>g(gate);return !replay_pending&&domain.hydrate(cv(p),s,u);}
bool MaterialPhysicsWorld::compact(Vector3i p,double stress){std::lock_guard<std::mutex>g(gate);return !replay_pending&&domain.compact(cv(p),stress);}
bool MaterialPhysicsWorld::apply_hydraulic_shear(Vector3i p,Vector3i to,double tau,double seconds){std::lock_guard<std::mutex>g(gate);return !replay_pending&&domain.shear(cv(p),cv(to),tau,seconds);}
bool MaterialPhysicsWorld::apply_surface_flux(Vector3i p,double rain,double evap,double seconds){std::lock_guard<std::mutex>g(gate);return !replay_pending&&domain.water_flux(cv(p),rain,evap,seconds);}
void MaterialPhysicsWorld::set_worker_count(int count){std::lock_guard<std::mutex>g(gate);domain.workers=std::clamp(count,1,4);}
void MaterialPhysicsWorld::step(int budget){std::lock_guard<std::mutex>g(gate);if(!replay_pending&&budget>0)domain.tick(size_t(budget));}
bool MaterialPhysicsWorld::persist(){if(!domain.mass_ok())return false;std::ostringstream p;p.imbue(std::locale::classic());p<<image_bytes(after)<<cold.size()<<'\n';for(auto&e:cold)p<<e.first.x<<' '<<e.first.y<<' '<<e.first.z<<' '<<e.second.rev<<' '<<e.second.mg<<'\n';
 if(!journal.put(world_key,revision,domain.save(),p.str()))return false;revision++;return true;}
bool MaterialPhysicsWorld::project(Object*tool,const std::map<mpl::P,std::pair<double,int>>&changes){
 if(!tool)return false;std::map<mpl::P,std::vector<mpl::P>> tiles;for(auto&e:changes) tiles[{bucket(e.first.x),bucket(e.first.y),bucket(e.first.z)}].push_back(e.first);
 if(native_terrain(tool)){
  if(!native_transform_matches(tool,spacing,world_origin))return false;
  std::vector<NativePatch> patches;patches.reserve(tiles.size());
  for(const auto &t:tiles){
   Vector3i lo=gv(t.second[0]),hi=lo;
   for(auto p:t.second){lo=lo.min(gv(p));hi=hi.max(gv(p));}
   NativePatch patch;
   if(!read_native_patch(tool,lo,hi-lo+Vector3i(1,1,1),spacing,patch))return false;
   for(auto p:t.second){
    const int i=patch_index(gv(p)-lo,patch.size);const auto v=changes.at(p);
    patch.sdf.set(i,float(v.first*spacing));patch.ids.set(i,v.second);
   }
   patches.push_back(std::move(patch));
  }
  // Each native patch is checked and committed under the voxel store lock.
  // Multi-patch publication is not atomic: keep the journal pending if a
  // later patch fails. Absolute afterimages make replay idempotent.
  for(const auto &patch:patches)if(!commit_native_patch(tool,patch))return false;
  return true;
 }
 struct Block{Vector3i o,n;Ref<RefCounted>b;};std::vector<Block> blocks;int mask=(1<<sdf_channel)|(1<<id_channel);
 for(auto&t:tiles){Vector3i lo=gv(t.second[0]),hi=lo;for(auto p:t.second){lo=lo.min(gv(p));hi=hi.max(gv(p));}auto n=hi-lo+Vector3i(1,1,1);
 if(!bool(tool->call("is_area_editable",AABB(Vector3(lo),Vector3(n)))))return false;auto b=buffer(n);if(b.is_null())return false;tool->call("copy",lo,b,mask,false);
 for(auto p:t.second){auto q=gv(p)-lo;auto v=changes.at(p);b->call("set_voxel_f",v.first,q.x,q.y,q.z,sdf_channel);b->call("set_voxel",v.second,q.x,q.y,q.z,id_channel);}blocks.push_back({lo,n,b});}
 // All block leases validated before any writes. Native VoxelTool bulk paste remeshes and recooks collisions.
 for(auto&b:blocks)tool->call("paste",b.o,b.b,mask);return true;
}
bool MaterialPhysicsWorld::commit_voxels(Object*tool){
 std::unique_lock<std::mutex>g(gate);if(world_key.empty()||replay_pending)return false;
 std::map<mpl::P,std::pair<double,int>> delta;for(auto p:domain.dirty){auto &c=domain.cells.at(p);auto f=std::clamp(domain.fill(p),0.,1.);int id=f>=.5?domain.dominant(c):0;delta[p]={.5-f,id};}
 for(auto&e:delta)after[e.first]=e.second;
 if(!persist())return false;replay_pending=true;if(!project(tool,delta))return false;replay_pending=false;domain.dirty.clear();g.unlock();
 if(!delta.empty()){Vector3i lo=gv(delta.begin()->first),hi=lo;for(auto&e:delta){lo=lo.min(gv(e.first));hi=hi.max(gv(e.first));}emit_signal("surface_invalidated",AABB(world_origin+Vector3(lo)*spacing,Vector3(hi-lo+Vector3i(1,1,1))*spacing));}return true;
}
bool MaterialPhysicsWorld::replay_voxels(Object*tool){std::unique_lock<std::mutex>g(gate);if(world_key.empty()||!project(tool,after))return false;replay_pending=false;domain.dirty.clear();
 if(after.empty())return true;Vector3i lo=gv(after.begin()->first),hi=lo;for(auto&e:after){lo=lo.min(gv(e.first));hi=hi.max(gv(e.first));}g.unlock();emit_signal("surface_invalidated",AABB(world_origin+Vector3(lo)*spacing,Vector3(hi-lo+Vector3i(1,1,1))*spacing));return true;}
Dictionary MaterialPhysicsWorld::get_diagnostics(){std::lock_guard<std::mutex>g(gate);Dictionary d;d["cold_pages"]=int64_t(cold.size());d["parked_mg"]=cold_mass();d["imported_mg"]=domain.imported+cold_mass();d["exported_mg"]=domain.exported;d["settled_mg"]=domain.settled();d["moving_mg"]=domain.travelling();d["conserved"]=domain.mass_ok();d["active_cells"]=int64_t(domain.active.size());d["leased_cells"]=int64_t(domain.cells.size());d["moving_parcels"]=int64_t(domain.moving.size());int64_t crossings=0;Dictionary moving_ids;for(const auto&item:domain.moving){const auto&payload=item.second;if(!(pg(payload.at)==pg(payload.to)))++crossings;for(const auto&part:payload.payload.mass)moving_ids[part.first]=int64_t(moving_ids.get(part.first,0))+part.second;}d["moving_cross_page_parcels"]=crossings;d["moving_mg_by_material"]=moving_ids;d["revision"]=revision;d["replay_pending"]=replay_pending;return d;}
Dictionary MaterialPhysicsWorld::get_cell_state(Vector3i v){std::lock_guard<std::mutex>g(gate);Dictionary d;auto p=cv(v);if(!domain.known(p))return d;auto&c=domain.cells.at(p);d["mass_mg"]=domain.weight(c);d["material_id"]=domain.dominant(c);Dictionary masses;for(auto&e:c.mass)masses[e.first]=e.second;d["constituents_mg"]=masses;d["porosity"]=c.porosity;d["saturation"]=c.saturation;d["pore_pressure_pa"]=c.pore_pa;d["density_kg_m3"]=domain.density(p);d["fill"]=domain.fill(p);d["hydraulic_conductivity_m_s"]=domain.conductivity(p);d["active"]=domain.active.count(p)>0;d["shear_strength_at_self_weight_pa"]=domain.strength_pa(c,domain.density(p)*9.80665*spacing);return d;}
std::string MaterialPhysicsWorld::page_key(mpl::P p)const{return world_key+"#page:"+std::to_string(p.x)+","+std::to_string(p.y)+","+std::to_string(p.z);}
int64_t MaterialPhysicsWorld::cold_mass()const{int64_t m=0;for(auto&e:cold)m+=e.second.mg;return m;}
bool MaterialPhysicsWorld::restore_pages(Vector3i o,Vector3i n){
 const auto lo=pg(cv(o)),hi=pg(cv(o+n-Vector3i(1,1,1)));std::vector<mpl::P>list;
 for(int z=lo.z;z<=hi.z;z++)for(int x=lo.x;x<=hi.x;x++)for(int y=lo.y;y<=hi.y;y++){mpl::P p{x,y,z};if(cold.count(p))list.push_back(p);}
 if(list.empty())return true;
 auto old_domain=domain;auto old_after=after;auto old_cold=cold;auto old_rev=revision;
 auto restore=[&](){domain=std::move(old_domain);after=std::move(old_after);cold=std::move(old_cold);revision=old_rev;return false;};
 for(auto p:list){int64_t rev=0;std::string snap,post;mpl::Domain frag;Images im;
 if(!journal.load(page_key(p),rev,snap,post)||rev!=cold.at(p).rev||!frag.restore(snap)||frag.imported!=cold.at(p).mg)return restore();
 std::istringstream in(post);in.imbue(std::locale::classic());if(!read_images(in,im)||!domain.attach(frag))return restore();after.insert(im.begin(),im.end());cold.erase(p);}
 if(!persist())return restore();replay_pending=!after.empty();return true;
}
int64_t MaterialPhysicsWorld::finish_boundary_transfers(Vector3i o, Vector3i n, int max_parcels) {
 std::lock_guard<std::mutex> g(gate);
 if(!region(o,n)||world_key.empty()||replay_pending||max_parcels<1)return -1;
 const auto lo=pg(cv(o)),hi=pg(cv(o+n-Vector3i(1,1,1)));
 auto includes=[&](mpl::P t){return t.x>=lo.x&&t.x<=hi.x&&t.y>=lo.y&&t.y<=hi.y&&t.z>=lo.z&&t.z<=hi.z;};
 return int64_t(domain.settle_selected(size_t(max_parcels),[&](const mpl::Parcel &parcel){
 const auto a=pg(parcel.at),b=pg(parcel.to);
 return !(a==b)&&(includes(a)||includes(b));
 }));
}
bool MaterialPhysicsWorld::unload_region(Vector3i o,Vector3i n){
 std::lock_guard<std::mutex>g(gate);if(!region(o,n)||world_key.empty()||!domain.dirty.empty()||replay_pending)return false;
 const auto lo=pg(cv(o)),hi=pg(cv(o+n-Vector3i(1,1,1)));std::map<mpl::P,std::set<mpl::P>>groups;
 for(auto&e:domain.cells){auto t=pg(e.first);if(t.x>=lo.x&&t.x<=hi.x&&t.y>=lo.y&&t.y<=hi.y&&t.z>=lo.z&&t.z<=hi.z)groups[t].insert(e.first);}
 if(groups.empty())return true;
 // Pin an in-flight cross-page transfer for one more settlement. Otherwise ownership can be
 // journaled and freed even if the represented material is mid-fall when the chunk unloads.
 for(auto&e:domain.moving){auto a=pg(e.second.at),b=pg(e.second.to);if(!(a==b)&&(groups.count(a)||groups.count(b)))return false;}
 auto old_domain=domain;auto old_after=after;auto old_cold=cold;auto old_rev=revision;
 if(!journal.begin())return false;
 auto rollback=[&](){journal.finish(false);domain=std::move(old_domain);after=std::move(old_after);cold=std::move(old_cold);revision=old_rev;return false;};
 for(auto&g:groups){auto tile=g.first;mpl::Domain frag;Images im;if(!domain.detach(g.second,frag))return rollback();
 for(auto p:g.second){auto it=after.find(p);if(it!=after.end()){im.emplace(*it);after.erase(it);}}
 int64_t prior=0;std::string snap,post;if(!journal.load(page_key(tile),prior,snap,post)||!journal.put(page_key(tile),prior,frag.save(),image_bytes(im)))return rollback();cold[tile]={prior+1,frag.imported};}
 if(!persist()||!journal.finish(true))return rollback();return true;
}

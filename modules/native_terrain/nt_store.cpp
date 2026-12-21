#include "nt_store.h"
#include "core/object/class_db.h"
#include "scene/resources/mesh.h"
using namespace nt;
void NTIslandStore::_bind_methods(){
 ClassDB::bind_method(D_METHOD("open_archive","path","budget_bytes","threads"),&NTIslandStore::open_archive);
 ClassDB::bind_method(D_METHOD("sample_height","x","z","lod"),&NTIslandStore::sample_height);
 ClassDB::bind_method(D_METHOD("get_archive_info"),&NTIslandStore::get_archive_info);ClassDB::bind_method(D_METHOD("get_counters"),&NTIslandStore::get_counters);
 ClassDB::bind_method(D_METHOD("set_lod_error","pixels","projection"),&NTIslandStore::set_lod_error);
 ClassDB::bind_method(D_METHOD("select_patches","x","z","camera_y","radius","cells","distance_factor"),&NTIslandStore::select_patches);
 ClassDB::bind_method(D_METHOD("prefetch","x","z","lod","radius"),&NTIslandStore::prefetch);
 ClassDB::bind_method(D_METHOD("patch_arrays","x","z","lod","edge_mask","grid"),&NTIslandStore::patch_arrays);
 ClassDB::bind_method(D_METHOD("block_heights","origin","size","lod","voxel_spacing","world_xz_offset"),&NTIslandStore::block_heights);}
bool NTIslandStore::open_archive(const String&p,int64_t b,int t){if(archive.levels.size()||b<1||t<1||t>4)return false;return archive.open(std::filesystem::u8path(p.utf8().get_data()),b,t);}
double NTIslandStore::sample_height(double x,double z,int l){if(l<0||size_t(l)>=archive.levels.size()||!std::isfinite(x)||!std::isfinite(z))return NAN;Reader r{archive,{},0,true};return r.height(x,z,l);}
Dictionary NTIslandStore::get_archive_info()const{Dictionary d;if(archive.levels.empty())return d;const auto&h=archive.levels[0];d["screen_error_available"]=archive.bounded;d["whole_domain_fallback"]=true;d["cells"]=int64_t(h.cells);d["samples"]=int64_t(h.n);d["page"]=int64_t(h.page);d["origin"]=Vector2(h.ox,h.oz);d["levels"]=int64_t(archive.levels.size());return d;}
Dictionary NTIslandStore::get_counters(){auto s=archive.stats();Dictionary d;d["hits"]=int64_t(s.hits);d["misses"]=int64_t(s.miss);d["reads"]=int64_t(s.read);d["io_bytes"]=int64_t(s.bytes);d["io_us"]=int64_t(s.us);d["evictions"]=int64_t(s.evict);d["errors"]=int64_t(s.errors);d["queue"]=int64_t(s.queue);d["resident"]=int64_t(s.resident);d["high_water"]=int64_t(s.high);return d;}
void NTIslandStore::set_lod_error(double px,double proj){if(std::isfinite(px)&&std::isfinite(proj)&&px>0&&proj>0){error_pixels=px;projection_pixels=proj;}}
PackedInt64Array NTIslandStore::select_patches(double x,double z,double above,double radius,int q,double factor){
 PackedInt64Array out;if(archive.levels.empty()||(q!=8&&q!=16)||radius<=0||!std::isfinite(x+z+above+radius+factor))return out;
 double ground=sample_height(x,z,0);auto t=nt::select(archive,x,z,std::abs(above-ground),radius,q,factor,above,error_pixels,projection_pixels,true);out.resize(2+4*t.patches.size());auto*p=out.ptrw();*p++=t.visited;*p++=t.culled;for(auto &v:t.patches){*p++=v.x;*p++=v.z;*p++=v.l;*p++=v.mask;}return out;}
void NTIslandStore::prefetch(double x,double z,int l,double radius){if(l<0||size_t(l)>=archive.levels.size()||!std::isfinite(x+z+radius)||radius<0)return;auto&h=archive.levels[l];
 auto pg=[&](double v){return std::min(pages(h)-1,uint64_t(std::clamp(v,0.,double(h.cells))/h.step)/h.page);};
 for(auto iz=pg(z-h.oz-radius);iz<=pg(z-h.oz+radius);iz++)for(auto ix=pg(x-h.ox-radius);ix<=pg(x-h.ox+radius);ix++)archive.get({l,ix,iz},false);}
Array NTIslandStore::patch_arrays(int64_t x,int64_t z,int l,int mask,int q){Array a;if(l<0||size_t(l)>=archive.levels.size()||x<0||z<0||(q!=8&&q!=16))return a;auto&h=archive.levels[l];if(uint64_t(x)>=h.cells||uint64_t(z)>=h.cells)return a;
 Patch patch{uint64_t(x),uint64_t(z),l,uint8_t(mask)};
 // Reserve all referenced pages before emitting geometry; do not return partly valid meshes.
 bool ready=true;for(int lev=l;lev<=std::min(int(archive.levels.size())-1,l+(mask!=0));lev++){auto &hh=archive.levels[lev];
 uint64_t ax=uint64_t(x)/hh.step,az=uint64_t(z)/hh.step,bx=std::min(hh.n-1,divup(std::min(h.cells,uint64_t(x)+q*h.step),hh.step)+1),bz=std::min(hh.n-1,divup(std::min(h.cells,uint64_t(z)+q*h.step),hh.step)+1);
 for(auto zz=az/hh.page;zz<=bz/hh.page;zz++)for(auto xx=ax/hh.page;xx<=bx/hh.page;xx++)if(!archive.get({lev,xx,zz},false))ready=false;}if(!ready)return a;
 Reader r{archive,{},0,false};uint64_t w=std::min<uint64_t>(q,divup(h.cells-x,h.step)),d=std::min<uint64_t>(q,divup(h.cells-z,h.step));int count=(w+1)*(d+1);
 PackedVector3Array vs,ns;PackedInt32Array ids;vs.resize(count);ns.resize(count);ids.resize(w*d*6);auto*v=vs.ptrw();auto*n=ns.ptrw();auto*k=ids.ptrw();
 for(uint64_t j=0;j<=d;j++)for(uint64_t i=0;i<=w;i++){double y=nt::vertex(r,patch,q,i,j);if(!std::isfinite(y))return Array();auto xx=std::min(h.cells,uint64_t(x)+i*h.step),zz=std::min(h.cells,uint64_t(z)+j*h.step);v[j*(w+1)+i]=Vector3(h.ox+xx,y,h.oz+zz);}
 for(uint64_t j=0;j<=d;j++)for(uint64_t i=0;i<=w;i++){auto ix=j*(w+1)+i;auto u=v[j*(w+1)+std::min(w,i+1)]-v[j*(w+1)+(i?i-1:0)],s=v[std::min(d,j+1)*(w+1)+i]-v[(j?j-1:0)*(w+1)+i];n[ix]=s.cross(u).normalized();if(j<d&&i<w){int v0=int(ix),v1=v0+1,v2=v0+int(w)+1,v3=v2+1;*k++=v0;*k++=v1;*k++=v3;*k++=v0;*k++=v3;*k++=v2;}}
 a.resize(Mesh::ARRAY_MAX);a[Mesh::ARRAY_VERTEX]=vs;a[Mesh::ARRAY_NORMAL]=ns;a[Mesh::ARRAY_INDEX]=ids;return a;}
PackedFloat32Array NTIslandStore::block_heights(const Vector3i& origin,const Vector3i& size,int lod,double spacing,Vector2 offset){PackedFloat32Array a;if(archive.levels.empty()||size.x<=0||size.z<=0||lod<0||lod>24||!std::isfinite(spacing)||spacing<=0)return a;
 int use=std::clamp(int(std::floor(std::log2(spacing)))+lod,0,int(archive.levels.size())-1);Reader r{archive,{},0,true};a.resize(int64_t(size.x)*size.z);float *ptr=a.ptrw();auto stride=uint64_t(1)<<lod;for(int z=0;z<size.z;z++)for(int x=0;x<size.x;x++){double wx=offset.x+(int64_t(origin.x)+int64_t(x)*int64_t(stride))*spacing,wz=offset.y+(int64_t(origin.z)+int64_t(z)*int64_t(stride))*spacing;ptr[z*size.x+x]=float(r.height(wx,wz,use));}return a;}
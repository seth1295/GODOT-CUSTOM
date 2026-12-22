#pragma once
#include "core/io/file_access.h"
#include "scene/3d/node_3d.h"
#include "core/templates/hash_map.h"

// Spatial competition queries always read the previous tick.
class BotanicalWorld3D : public Node3D {
 GDCLASS(BotanicalWorld3D,Node3D);
 Ref<BotanicalSimulator> simulation;
 Dictionary records,ground;
 double clock_days=0.;
 int64_t serial=1;
 int capacity=25000;
 static Vector2i cell(const Vector3 &p) { return Vector2i(Math::floor(p.x/4.f),Math::floor(p.z/4.f)); }
 static Vector3 origin_of(const Dictionary &record){return record["origin"];}
protected:
 static void _bind_methods(){
  ClassDB::bind_method(D_METHOD("sow","origin","genome"),&BotanicalWorld3D::sow);
  ClassDB::bind_method(D_METHOD("step_days","days","climate"),&BotanicalWorld3D::step_days);
  ClassDB::bind_method(D_METHOD("get_specimen","id"),&BotanicalWorld3D::get_specimen);
  ClassDB::bind_method(D_METHOD("all_ids"),&BotanicalWorld3D::all_ids);
  ClassDB::bind_method(D_METHOD("snapshot"),&BotanicalWorld3D::snapshot);
  ClassDB::bind_method(D_METHOD("restore","snapshot"),&BotanicalWorld3D::restore);
  ClassDB::bind_method(D_METHOD("set_cell","point","habitat"),&BotanicalWorld3D::set_cell);
  ClassDB::bind_method(D_METHOD("prune","id","axis"),&BotanicalWorld3D::prune);
  ClassDB::bind_method(D_METHOD("population_limit","limit"),&BotanicalWorld3D::population_limit);
  ClassDB::bind_method(D_METHOD("ids_in_bounds","bounds"),&BotanicalWorld3D::ids_in_bounds);
 }
public:
 BotanicalWorld3D(){simulation.instantiate();}
 void population_limit(int n){capacity=std::clamp(n,1,1000000);}
 int64_t sow(Vector3 location,const Dictionary &state){
  if(records.size()>=capacity||!state.has("family")||!state.has("seed")||!state.has("growth"))return -1;
  Dictionary d=state.duplicate(true);d["origin"]=location;d["uid"]=serial;d["birth"]=clock_days;records[serial]=d;return serial++;
 }
 void set_cell(Vector3 point,const Dictionary &habitat){ground[cell(point)]=habitat.duplicate();}
 Array all_ids()const{return records.keys();}
 PackedInt64Array ids_in_bounds(AABB bounds)const{
  PackedInt64Array ids;
  for(const Variant &key:records.keys())if(bounds.has_point(origin_of(records[key])))ids.push_back(key);
  return ids;
 }
 Dictionary get_specimen(int64_t id)const{Dictionary d=records.get(id,Dictionary());return d.duplicate(true);}
 Dictionary snapshot()const{Dictionary d;d["schema"]=1;d["time"]=clock_days;d["next"]=serial;d["limit"]=capacity;d["records"]=records.duplicate(true);d["habitats"]=ground.duplicate(true);return d;}
 bool restore(const Dictionary &saved){
  if(int(saved.get("schema",0))!=1||!saved.has("records")||!saved.has("habitats")||!saved.has("time")||!saved.has("next"))return false;
  Dictionary inputs=saved["records"];
  for(const Variant &key:inputs.keys()){
   Dictionary d=inputs[key];
   if(!d.has("seed")||!d.has("origin")||!d.has("axes")||int(d.get("family",-1))<0||int(d["family"])>=183)return false;
  }
  clock_days=saved["time"];serial=saved["next"];population_limit(saved.get("limit",25000));records=inputs.duplicate(true);ground=Dictionary(saved["habitats"]).duplicate(true);return true;
 }
 void prune(int64_t id,int axis){
  if(!records.has(id))return;
  Dictionary d=records[id];PackedFloat32Array axes=d["axes"];
  if(axis<0||axis*4+3>=axes.size())return;
  axes.set(axis*4,-1);axes.set(axis*4+3,float(double(d["age"])));d["axes"]=axes;
 }
 Dictionary step_days(double days,const Dictionary &climate){
  int births=0,deaths=0;double remaining=std::clamp(days,0.,365250.);
  while(remaining>0){
   double dt=std::min(remaining,14.);remaining-=dt;clock_days+=dt;
   HashMap<Vector2i,real_t> covers;
   Dictionary donors;
   Array keys=records.keys();keys.sort();
   for(const Variant &key:keys){
    Dictionary d=records[key];Vector2i c=cell(origin_of(d));float cover=std::min(1.5f,float(d["size"])*.09f)*float(d["growth"])*float(d["health"]);
    covers[c]+=cover;
    if(float(d["growth"])>.72f&&float(d["health"])>.28f)donors[Vector3i(c.x,c.y,int(int64_t(d["species"])))]=key;
   }
   for(const Variant &key:keys){
    Dictionary before=records[key];Vector3 pos=origin_of(before);Vector2i c=cell(pos);
    Dictionary env=climate.duplicate();Dictionary soil=ground.get(c,Dictionary());env.merge(soil,true);
    float shade=0;Vector3 light_vector;
    for(int x=-1;x<=1;x++)for(int z=-1;z<=1;z++){
     const real_t *val=covers.getptr(c+Vector2i(x,z));if(!val)continue;
     shade+=*val*(x||z?.13f:.6f);light_vector-=Vector3(x,0,z) * (*val);
    }
    shade=std::max(0.f,shade-.6f*std::min(1.5f,float(before["size"])*.09f)*float(before["growth"])*float(before["health"]));
    env["competition"]=sat(shade*.38f);env["sun"]=float(env.get("sun",.91f))/(1.f+shade);
    env["light_direction"]=light_vector+Vector3(env.get("light_direction",Vector3()));
    Dictionary after=simulation->advance(before,dt,env);
    if(!bool(climate.get("local_seasons",false)))after["season"]=fmod(clock_days/365.25,1.);
    if(float(after["decay"])>=1){
     soil["nutrients"]=std::min(1.25f,float(soil.get("nutrients",.77f))+.09f);ground[c]=soil;
     records.erase(key);deaths++;continue;
    }
    records[key]=after;
    int count=int(after["offspring"])-int(before["offspring"]);
    if(count<=0||records.size()>=capacity)continue;
    int64_t other=donors.get(Vector3i(c.x,c.y,int(int64_t(after["species"]))),key);
    Dictionary donor=records.get(other,after);
    const Family &f=cat[int(after["family"])];
    bool clones=f.is("runner")||f.in("MGDL")||f.is("float")||f.is("water");
    for(int k=0;k<std::min(3,count)&&records.size()<capacity;k++){
     uint32_t s=mix(uint32_t(int64_t(before["seed"]))^mix(int(after["offspring"])+k));
     if(rnd(s,1)<sat(shade*.35f))continue;
     Dictionary child=simulation->cross_pollinate(after,clones?after:donor,int(serial));
     if(clones)for(const char *a:{"size","density","moisture","shade"})child[a]=after[a];
     float reach=clones?float(after["size"])*.52f:std::max(1.f,float(after["size"])*.87f);
     Vector3 landing=pos+radial(rnd(s,2)*tau)*reach*(.43f+rnd(s,3));
     child["parent"]=key;if(sow(landing,child)>=0)births++;
    }
   }
  }
  Dictionary report;report["days"]=clock_days;report["population"]=records.size();report["born"]=births;report["recycled"]=deaths;return report;
 }
};

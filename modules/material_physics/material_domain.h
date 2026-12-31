// MaterialPhysicsLab: original in-house implementation.
// MaterialPhysicsLab: sparse 3-D control volumes and disjoint moving parcels.
#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>
namespace mpl {
struct P {int x=0,y=0,z=0;bool operator<(const P& b) const {return x!=b.x?x<b.x:y!=b.y?y<b.y:z<b.z;} bool operator==(const P& b)const{return x==b.x&&y==b.y&&z==b.z;} P off(int a,int b,int c)const{return{x+a,y+b,z+c};}};
using Mass=int64_t; // milligrams of dry mineral matter; conserved even when pore volume changes
struct Profile {int id=0; double grain_density=2650,initial_void=.38,friction_deg=34,repose_deg=34,cohesion_pa=0,tensile_pa=0,compressive_pa=1e5,capillary_pa=0,conductivity_mps=1e-5,erosion_pa=10,mobility=1,d10_mm=.03,d50_mm=.2,d90_mm=2;bool rock=false;};
struct Cell {std::map<int,Mass> mass;double porosity=.38,saturation=0,pore_pa=0; bool fixed=false;};
struct Parcel {uint64_t id=0;P at,to; Cell payload;};
struct Domain {
 struct Intent{P from{},to{};double fraction=0;};int workers=1;P cursor{};bool has_cursor=false;
 double dx=.5; uint64_t tick_id=0,next_id=1;Mass imported=0,exported=0;
 std::map<int,Profile> profiles; std::map<P,Cell> cells;
 // Absence means unknown, not free space. A leased empty cell has zero masses.
 std::map<uint64_t,Parcel> moving;std::set<P> active,dirty,reserved;
 static constexpr double gravity=9.80665;
 bool add_profile(const Profile& m);
 static Mass weight(const Cell& c);
 double volume(const Cell& c)const;
 double fill(P p)const;
 double density(P p)const;
 int dominant(const Cell& c)const;
 void wake(P p);
 bool known(P p)const{return cells.find(p)!=cells.end();}
 bool open_cell(P p,bool fixed=false);
 bool add(P p,int id,Mass mass);
 Mass take(P p,int id,Mass mass);
 bool hydrate(P p,double saturation,double pore);
 bool compact(P p,double pressure);bool shear(P p,P to,double shear_pa,double seconds);
 double conductivity(P p)const;bool water_flux(P p,double rain_mps,double evap_mps,double seconds);
 void tick(size_t budget);
 // Finish already-owned transfers without discovering new movement or advancing the tick.
 size_t settle_selected(size_t budget, const std::function<bool(const Parcel&)> &accept = {});
 Mass settled()const; Mass travelling()const;
 bool mass_ok()const{return imported-exported==settled()+travelling();}
 double strength_pa(const Cell& c,double normal_pa)const;
 bool detach(const std::set<P>& cells,Domain& out);bool attach(Domain& fragment);
 std::string save() const;bool restore(const std::string& bytes);
private: Intent propose(P p)const;bool move(P from,P to,double fraction);
};
}
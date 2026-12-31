// MaterialPhysicsLab: original in-house implementation.
#include "material_domain.h"
#include <algorithm>
#include <limits>
#include <locale>
#include <sstream>
#include <iomanip>
#include <future>
namespace mpl {
namespace {constexpr double pi=3.14159265358979323846; constexpr int h[8][2]={{1,0},{1,1},{0,1},{-1,1},{-1,0},{-1,-1},{0,-1},{1,-1}};bool ok(double x){return std::isfinite(x);} }
bool Domain::add_profile(const Profile&m){
 const double vals[]={m.grain_density,m.initial_void,m.friction_deg,m.repose_deg,m.cohesion_pa,m.tensile_pa,m.compressive_pa,m.capillary_pa,m.conductivity_mps,m.erosion_pa,m.mobility,m.d10_mm,m.d50_mm,m.d90_mm};
 for(auto x:vals)if(!ok(x)||x<0)return false;
 if(m.id<=0||m.id>255||m.grain_density<1||m.grain_density>30000||m.initial_void>=.95||m.repose_deg>=90||m.friction_deg>=90||m.compressive_pa<=0||m.mobility>1||m.d10_mm>m.d50_mm||m.d50_mm>m.d90_mm)return false;
 return profiles.emplace(m.id,m).second;
}
Mass Domain::weight(const Cell& c){Mass s=0;for(const auto&v:c.mass)s+=v.second;return s;}
int Domain::dominant(const Cell& c)const{int id=0;Mass max=0;for(const auto&v:c.mass)if(v.second>max){max=v.second;id=v.first;}return id;}
double Domain::volume(const Cell& c)const{double solid=0;for(const auto&v:c.mass)solid+=v.second*1e-6/profiles.at(v.first).grain_density; return solid/(1.-c.porosity);}
double Domain::fill(P p)const{auto it=cells.find(p);return it==cells.end()?1.:volume(it->second)/(dx*dx*dx);}
double Domain::density(P p)const{auto it=cells.find(p);if(it==cells.end()||weight(it->second)==0)return 0;return weight(it->second)*1e-6/volume(it->second);}
void Domain::wake(P p){if(known(p))active.insert(p);P a=p.off(0,1,0);if(known(a))active.insert(a);for(auto&v:h){auto n=p.off(v[0],0,v[1]);if(known(n))active.insert(n);auto u=n.off(0,1,0);if(known(u))active.insert(u);}}
bool Domain::open_cell(P p,bool fixed){if(cells.count(p))return false;auto& c=cells[p];c.fixed=fixed;wake(p);return true;}
bool Domain::add(P p,int id,Mass mass){if(!known(p)||reserved.count(p)||profiles.count(id)==0||mass<=0||mass>INT64_MAX-imported)return false;auto& c=cells.at(p);if(!weight(c))c.porosity=profiles.at(id).initial_void;
 double capacity=(dx*dx*dx-volume(c))*(1-c.porosity)*profiles.at(id).grain_density*1e6;if(mass>capacity+1.)return false;
 c.mass[id]+=mass;imported+=mass;wake(p);dirty.insert(p);return true;}
Mass Domain::take(P p,int id,Mass mass){if(!known(p)||mass<=0)return 0;auto& c=cells.at(p);auto it=c.mass.find(id);if(it==c.mass.end()||c.fixed)return 0;mass=std::min(it->second,mass);it->second-=mass;if(!it->second)c.mass.erase(it);exported+=mass;dirty.insert(p);wake(p);return mass;}
bool Domain::hydrate(P p,double saturation,double pore){if(!known(p)||!ok(saturation)||saturation<0||saturation>1||!ok(pore)||pore<0)return false;auto& c=cells.at(p);c.saturation=saturation;c.pore_pa=pore;wake(p);return true;}
bool Domain::compact(P p,double pressure){if(!known(p)||pressure<=0||!ok(pressure))return false;auto&c=cells.at(p);int id=dominant(c);if(!id||c.fixed||profiles.at(id).rock)return false;const auto&m=profiles.at(id);double target=std::max(.12,m.initial_void/(1.+.25*std::log1p(pressure/m.compressive_pa)));if(target>=c.porosity)return false;c.porosity=target;wake(p);dirty.insert(p);return true;}
double Domain::conductivity(P p)const{
 if(!known(p))return 0;auto&c=cells.at(p);int id=dominant(c);if(!id)return 0;auto&m=profiles.at(id);auto k=[](double n){return n*n*n/((1-n)*(1-n));};
 return m.conductivity_mps*k(c.porosity)/std::max(1e-9,k(m.initial_void));
}
bool Domain::water_flux(P p,double rain,double evap,double seconds){
 if(!known(p)||!ok(rain)||!ok(evap)||!ok(seconds)||rain<0||evap<0||seconds<=0||!known(p.off(0,1,0))||fill(p.off(0,1,0))>.5)return false;
 auto&c=cells.at(p);if(!weight(c)||c.porosity<=0)return false;double water_m=(rain-evap)*seconds;
 return hydrate(p,std::clamp(c.saturation+water_m/(c.porosity*dx),0.,1.),c.pore_pa);
}
bool Domain::shear(P p,P to,double tau,double seconds){
 if(!known(p)||!known(to)||!ok(tau)||!ok(seconds)||tau<=0||seconds<=0||std::abs(int64_t(p.x)-to.x)+std::abs(int64_t(p.y)-to.y)+std::abs(int64_t(p.z)-to.z)!=1)return false;
 auto &c=cells.at(p);int id=dominant(c);if(!id||c.fixed||profiles.at(id).rock)return false;auto&m=profiles.at(id);
 double critical=m.erosion_pa+std::max(0.,m.cohesion_pa*.10-c.pore_pa*.02);if(tau<=critical)return false;
 // Reference response time 1 s: excess boundary shear relative to a control-volume self-weight.
 double fraction=std::min(1.,(tau-critical)*seconds/std::max(1.,density(p)*gravity*dx))*m.mobility;
 return move(p,to,fraction);
}
double Domain::strength_pa(const Cell&c,double n)const{int id=dominant(c);if(!id)return 0;const auto&m=profiles.at(id);return m.cohesion_pa+m.capillary_pa*4*c.saturation*(1.-c.saturation)+std::max(0.,n-c.pore_pa)*std::tan(m.friction_deg*pi/180.);}
Mass Domain::settled()const{Mass s=0;for(auto&v:cells)s+=weight(v.second);return s;}
Mass Domain::travelling()const{Mass s=0;for(auto&v:moving)s+=weight(v.second.payload);return s;}
bool Domain::move(P from,P to,double f){
 if(!known(to)||reserved.count(to)||reserved.count(from)||!ok(f)||f<=0)return false;
 auto &a=cells.at(from), &b=cells.at(to);if(b.fixed||a.fixed)return false;
 // Use destination packing in the capacity estimate; then mix occupied bulk volumes on landing.
 double vol=volume(a),space=dx*dx*dx-volume(b);if(vol<=0||space<=1e-10)return false;
 f=std::min({1.,f,space/vol});if(f<=1e-7)return false;
 Cell payload=a;payload.mass.clear();for(auto it=a.mass.begin();it!=a.mass.end();){Mass sent=f>=1?it->second:static_cast<Mass>(std::floor(it->second*f));if(sent){payload.mass[it->first]=sent;it->second-=sent;}if(!it->second)it=a.mass.erase(it);else ++it;}if(!weight(payload))return false;
 const auto id=next_id++;moving.emplace(id,Parcel{id,from,to,payload});reserved.insert(to);dirty.insert(from);wake(from);return true;
}
Domain::Intent Domain::propose(P p)const{
 auto& c=cells.at(p);int id=dominant(c);if(c.fixed||!id||reserved.count(p))return {};const auto&m=profiles.at(id);if(m.mobility<=0)return {};
 auto below=p.off(0,-1,0);if(!known(below))return {};double f=fill(p),base=fill(below);double sigma=density(p)*gravity*dx*f;
 if(base<.998&&!cells.at(below).fixed){
 // Bounded horizontal load paths, not an unconditional "has a neighbouring voxel" support test.
 // Unknown neighbour acts as retained boundary. Geological tensile strength limits spanning.
 double span=7.;
 for(auto&v:h){for(int k=1;k<=4;k++){P side=p.off(k*v[0],0,k*v[1]);if(!known(side)){span=std::min(span,k*std::hypot(double(v[0]),double(v[1])));break;}if(fill(side)<.25)break;P support=side.off(0,-1,0);if(!known(support)||cells.at(side).fixed||(known(support)&&fill(support)>.95)){span=std::min(span,k*std::hypot(double(v[0]),double(v[1])));break;}}}
 double cap=m.tensile_pa+m.capillary_pa*4*c.saturation*(1.-c.saturation);double bending=3.*sigma*span*span;bool holds=span<7&&std::max(0.,cap-c.pore_pa)>=bending;
 if(!holds&&!reserved.count(below)&&base<.998)return {p,below,std::min(1.,m.mobility)};
 if(holds||base<.5)return {};
 }
 if(m.rock)return {};
 // Surface heights differ by one voxel if the neighbour has an empty cell beneath.
 // Limit lateral flux by excess slope and available volume rather than binary occupancy.
 P dest=p;double best=0;int turn=static_cast<int>((tick_id+uint32_t(p.x)+uint32_t(p.z))%8);
 for(int j=0;j<8;j++){auto&v=h[(j+turn)%8];if(v[0]&&v[1]&&fill(p.off(v[0],0,0))>=.998&&fill(p.off(0,0,v[1]))>=.998)continue;P side=p.off(v[0],0,v[1]);if(!known(side)||cells.at(side).fixed||reserved.count(side))continue;auto down=side.off(0,-1,0);
 double side_fill=fill(side),height=f-side_fill;P target=side;
 if(side_fill<1e-7&&known(down)&&!cells.at(down).fixed&&fill(down)<.998){height+=1-fill(down);target=down;}
 const double separation=std::hypot(double(v[0]),double(v[1]));height/=separation;const double angle=std::atan(std::max(0.,height));const double normal=std::max(0.,sigma*std::cos(angle));double excess=height-std::tan(m.repose_deg*pi/180.);
 if(sigma*std::sin(angle)<=strength_pa(c,normal)||excess<=0)continue;if(excess>best){best=excess;dest=target;}
 }
 if(best>0)return {p,dest,std::min(1.,best*.5/std::max(.001,f))*m.mobility};return {};
}
size_t Domain::settle_selected(size_t budget, const std::function<bool(const Parcel&)> &accept) {
 size_t i=0;
 for(auto it=moving.begin();it!=moving.end()&&i<budget;){
 if(accept && !accept(it->second)){++it;continue;}
 const auto &parcel=it->second;auto& b=cells.at(parcel.to);const auto& a=parcel.payload;
 double va=volume(a),vb=volume(b),total=va+vb; double new_void=(a.porosity*va+b.porosity*vb)/total;
 b.saturation=(a.saturation*va+b.saturation*vb)/total;b.pore_pa=(a.pore_pa*va+b.pore_pa*vb)/total;
 for(auto&v:a.mass)b.mass[v.first]+=v.second;b.porosity=new_void;dirty.insert(parcel.to);reserved.erase(parcel.to);wake(parcel.to);wake(parcel.at);it=moving.erase(it);i++;}
 return i;
}
void Domain::tick(size_t budget){
 if(!budget)return;++tick_id;
 const size_t i=settle_selected(std::max<size_t>(1,budget/2));
 std::vector<P> current;size_t count=std::min(active.size(),budget-i);current.reserve(count);
 auto it=has_cursor?active.upper_bound(cursor):active.begin();for(size_t j=0;j<count;j++){if(it==active.end())it=active.begin();cursor=*it;has_cursor=true;current.push_back(*it);it=active.erase(it);}
 // Parallel read-only proposal discovery plus ordered, checked single-writer ownership transfers.
 std::vector<Intent> intents(current.size());
 auto plan=[&](size_t l,size_t u){for(size_t j=l;j<u;j++)intents[j]=propose(current[j]);};
 int jobs=current.size()>=512?std::clamp(workers,1,4):1;
 std::vector<std::future<void>> handles;
 for(int j=1;j<jobs;j++)handles.emplace_back(std::async(std::launch::async,plan,current.size()*j/jobs,current.size()*(j+1)/jobs));
 plan(0,current.size()/jobs);for(auto&h:handles)h.get();
 for(auto&x:intents)if(x.fraction>0&&!move(x.from,x.to,x.fraction)&&reserved.count(x.to))active.insert(x.from);
}
}
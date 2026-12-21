// MaterialPhysicsLab: original in-house implementation.
#include "material_domain.h"
#include <sstream>
#include <locale>
#include <iomanip>
#include <limits>
namespace mpl {
namespace {
void wc(std::ostream&o,const Cell&c){o<<c.porosity<<' '<<c.saturation<<' '<<c.pore_pa<<' '<<int(c.fixed)<<' '<<c.mass.size()<<' ';for(auto&m:c.mass)o<<m.first<<' '<<m.second<<' ';}
void wp(std::ostream&o,P p){o<<p.x<<' '<<p.y<<' '<<p.z<<' ';}
bool rp(std::istream&i,P&p){return bool(i>>p.x>>p.y>>p.z)&&std::abs(int64_t(p.x))<2147483000&&std::abs(int64_t(p.y))<2147483000&&std::abs(int64_t(p.z))<2147483000;}
bool rc(std::istream&i,Cell&c,const Domain&d,Mass&all){int n,fix;if(!(i>>c.porosity>>c.saturation>>c.pore_pa>>fix>>n)||!std::isfinite(c.porosity)||!std::isfinite(c.saturation)||!std::isfinite(c.pore_pa)||c.porosity<0||c.porosity>=.95||c.saturation<0||c.saturation>1||c.pore_pa<0||fix<0||fix>1||n<0||n>255)return false;c.fixed=fix!=0;for(int a=0;a<n;a++){int id;Mass v;if(!(i>>id>>v)||!d.profiles.count(id)||v<=0||v>INT64_MAX-all||!c.mass.emplace(id,v).second)return false;all+=v;}return true;}
}
std::string Domain::save()const{
 std::ostringstream o;o.imbue(std::locale::classic());o<<std::setprecision(17)<<"MPL/2 "<<int(has_cursor)<<' '<<cursor.x<<' '<<cursor.y<<' '<<cursor.z<<' '<<dx<<' '<<tick_id<<' '<<next_id<<' '<<imported<<' '<<exported<<' '<<profiles.size()<<'\n';
 for(auto&e:profiles){auto&m=e.second;o<<m.id<<' '<<m.grain_density<<' '<<m.initial_void<<' '<<m.friction_deg<<' '<<m.repose_deg<<' '<<m.cohesion_pa<<' '<<m.tensile_pa<<' '<<m.compressive_pa<<' '<<m.capillary_pa<<' '<<m.conductivity_mps<<' '<<m.erosion_pa<<' '<<m.mobility<<' '<<m.d10_mm<<' '<<m.d50_mm<<' '<<m.d90_mm<<' '<<m.rock<<'\n';}
 o<<cells.size()<<'\n';for(auto&e:cells){wp(o,e.first);wc(o,e.second);o<<'\n';}
 o<<moving.size()<<'\n';for(auto&e:moving){auto&t=e.second;o<<e.first<<' ';wp(o,t.at);wp(o,t.to);wc(o,t.payload);o<<'\n';}
 o<<active.size()<<'\n';for(auto p:active){wp(o,p);o<<'\n';}o<<dirty.size()<<'\n';for(auto p:dirty){wp(o,p);o<<'\n';}o<<"END\n";return o.str();
}
bool Domain::restore(const std::string& data){
 std::istringstream s(data);s.imbue(std::locale::classic());Domain d;std::string v;uint64_t n=0;Mass all=0;
 if(!(s>>v>>d.has_cursor>>d.cursor.x>>d.cursor.y>>d.cursor.z>>d.dx>>d.tick_id>>d.next_id>>d.imported>>d.exported>>n)||v!="MPL/2"||!std::isfinite(d.dx)||d.dx<.001||d.dx>100||d.imported<0||d.exported<0||d.imported<d.exported||!d.next_id||n>255)return false;
 for(uint64_t k=0;k<n;k++){Profile m;if(!(s>>m.id>>m.grain_density>>m.initial_void>>m.friction_deg>>m.repose_deg>>m.cohesion_pa>>m.tensile_pa>>m.compressive_pa>>m.capillary_pa>>m.conductivity_mps>>m.erosion_pa>>m.mobility>>m.d10_mm>>m.d50_mm>>m.d90_mm>>m.rock)||!d.add_profile(m))return false;}
 if(!(s>>n)||n>10000000)return false;for(uint64_t k=0;k<n;k++){P p;Cell c;if(!rp(s,p)||!rc(s,c,d,all)||!d.cells.emplace(p,std::move(c)).second)return false;}
 if(!(s>>n)||n>d.cells.size())return false;for(uint64_t k=0;k<n;k++){Parcel p;if(!(s>>p.id)||!p.id||p.id>=d.next_id||!rp(s,p.at)||!rp(s,p.to)||!d.known(p.at)||!d.known(p.to)||!rc(s,p.payload,d,all)||!weight(p.payload)||!d.reserved.insert(p.to).second||!d.moving.emplace(p.id,p).second)return false;}
 for(int j=0;j<2;j++){auto &dest=j?d.dirty:d.active;if(!(s>>n)||n>d.cells.size())return false;for(uint64_t k=0;k<n;k++){P p;if(!rp(s,p)||!d.known(p)||!dest.insert(p).second)return false;}}
 if(!(s>>v)||v!="END"||s>>v||all!=d.imported-d.exported)return false;
 *this=std::move(d);return true;
}
}
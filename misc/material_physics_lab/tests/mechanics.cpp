// MaterialPhysicsLab: original in-house implementation.
#include "material_domain.h"
#include "material_journal.h"
#include <chrono>
#include <iomanip>
#include <iostream>
#include <algorithm>
#include <string>
#include <vector>
#include <cstdlib>
#include <cmath>
using namespace mpl;
static int fail=0,pass=0;void check(bool v,const char*n){std::cout<<(v?"PASS ":"FAIL ")<<n<<"\n";v?++pass:++fail;}
Domain setup(){Domain d;Profile s;s.id=11;s.grain_density=2600;s.initial_void=.4;s.repose_deg=s.friction_deg=32;d.add_profile(s);Profile g=s;g.id=15;g.repose_deg=g.friction_deg=41;d.add_profile(g);Profile clay=s;clay.id=14;clay.cohesion_pa=26000;clay.tensile_pa=23000;clay.capillary_pa=15000;d.add_profile(clay);Profile rock=clay;rock.id=21;rock.rock=true;rock.mobility=0;rock.tensile_pa=1e7;d.add_profile(rock);return d;}
void box(Domain&d,int x1,int x2,int y1,int y2,int z1,int z2){for(int z=z1;z<=z2;z++)for(int x=x1;x<=x2;x++)for(int y=y1;y<=y2;y++)d.open_cell({x,y,z},y==y1);}
constexpr Mass full=195000000;
void spin(Domain&d,int n=200){for(int i=0;i<n;i++)d.tick(8192);}
int main(int argc,char**argv){
 if(argc==3&&std::string(argv[2])=="crash"){Journal j;if(!j.open(argv[1])||!j.begin()||!j.put("active",2,"uncommitted","bad")||!j.put("page",0,"ghost","bad"))return 74;std::_Exit(73);}
 if(argc==3&&std::string(argv[2])=="recover"){Journal j;int64_t rev;std::string snap,im;bool ok=j.open(argv[1])&&j.load("active",rev,snap,im)&&rev==2&&snap!="uncommitted"&&j.load("page",rev,snap,im)&&rev==0;std::cout<<"INTERRUPTED_WAL_OWNERSHIP "<<(ok?"PASS":"FAIL")<<"\\n";return ok?0:1;}
 Domain d=setup();box(d,0,3,0,8,0,2);P top{1,6,1};check(d.add(top,11,full),"lease sand");d.tick(1000);check(d.travelling()>0&&d.mass_ok(),"unsupported sand becomes owned moving mass");
 auto s=d.save();Domain e;check(e.restore(s)&&e.save()==s,"exact replay includes active parcel and pending destination");spin(d);spin(e);check(d.save()==e.save(),"restart converges identically");check(d.fill(top)<.001&&d.mass_ok(),"sand falls and conserves dry mass");auto guard=e.save();check(!e.restore(guard.substr(0,guard.size()/2))&&e.save()==guard,"truncated snapshot rejected without mutation");
 check(!d.add({999,6,1},11,1),"unknown space not implicitly loaded");check(!d.add(top,37,23),"unconfigured material rejected");check(!d.add(top,11,-1),"negative mass rejected");check(!d.hydrate(top,2,0),"invalid saturation rejected");
 Domain walls=setup();box(walls,0,4,0,4,0,0);walls.add({1,1,0},21,full);walls.add({1,2,0},21,full);walls.add({2,2,0},14,full);walls.add({3,2,0},11,full);spin(walls);check(walls.fill({2,2,0})>.9&&walls.fill({3,2,0})<.1,"anchored cohesive ledge versus loose sand");check(walls.fill({1,2,0})>.99,"competent bedrock preserved");
 walls.hydrate({2,2,0},1,1e5);spin(walls);check(walls.fill({2,2,0})<.1,"elevated pore pressure destabilises ledge");check(walls.mass_ok(),"mixed bed and saturation conserve mass");
 Domain comp=setup();box(comp,0,1,0,2,0,0);comp.add({0,1,0},14,full);double v0=comp.fill({0,1,0});check(comp.compact({0,1,0},300000)&&comp.fill({0,1,0})<v0&&comp.settled()==full,"compaction changes volume not mass");auto removed=comp.take({0,1,0},14,full/2);check(removed==full/2&&comp.exported==removed&&comp.mass_ok(),"external excavation ledger");
 Domain hydro=setup();box(hydro,0,2,0,3,0,0);hydro.add({0,1,0},11,full);double k0=hydro.conductivity({0,1,0});check(hydro.water_flux({0,1,0},.001,0,50)&&hydro.cells.at({0,1,0}).saturation>0,"external rainfall affects exposed material");check(hydro.compact({0,1,0},160000)&&hydro.conductivity({0,1,0})<k0&&hydro.mass_ok(),"compaction changes hydraulic conductivity without mass loss");check(!hydro.shear({0,1,0},{1,1,0},1,1)&&hydro.shear({0,1,0},{1,1,0},1e5,1)&&hydro.travelling()>0&&hydro.mass_ok(),"thresholded external sediment shear retains exclusive ownership");
 // Horizontal cell-centre run is dx, so tan(theta) = difference in fill.
 // For cohesionless soil this is an independent Mohr–Coulomb onset check.
 for(double delta:{.5,.9}){Domain incline=setup();box(incline,0,1,0,1,0,0);incline.add({0,1,0},11,full);incline.add({1,1,0},11,Mass((1.-delta)*full));incline.tick(1000);
  bool expect=std::atan(delta)>32.*3.14159265358979323846/180.;check((incline.travelling()>0)==expect&&incline.mass_ok(),expect?"above friction threshold a dry face mobilises":"below friction threshold a dry face remains stable");}
 Domain crossing=setup();box(crossing,15,16,0,2,0,0);crossing.add({15,1,0},15,full);crossing.add({15,2,0},15,full);spin(crossing);check(crossing.cells.at({16,1,0}).mass.count(15)&&crossing.mass_ok(),"gravel crosses x=16 boundary preserving ID");
 Domain areas=setup();box(areas,-36,-32,0,10,0,0);box(areas,30,35,0,10,0,0);areas.add({-35,8,0},11,full);areas.add({34,8,0},15,full);spin(areas,220);check(areas.fill({-35,8,0})==0&&areas.fill({34,8,0})==0&&areas.mass_ok(),"two independent localised active sites");
 auto before=areas.save();Domain unknown=setup();unknown.open_cell({0,1,0});unknown.add({0,1,0},11,full);spin(unknown);check(unknown.settled()==full&&!unknown.travelling(),"unknown underside closed, never evaporates");unknown.open_cell({0,0,0});spin(unknown);check(unknown.fill({0,0,0})>.99,"loading neighbour reactivates material");
 Domain stream=setup();box(stream,0,15,0,6,0,0);stream.add({5,4,0},11,full);stream.tick(5000);std::set<P>hot;for(auto&v:stream.cells)hot.insert(v.first);auto initial=stream.imported;Domain frag;
 check(stream.travelling()>0&&stream.detach(hot,frag)&&stream.cells.empty()&&stream.moving.empty()&&frag.travelling()>0&&frag.mass_ok()&&stream.mass_ok(),"unload active transfer into one exclusive cold owner");
 Domain recovered;check(recovered.restore(frag.save())&&stream.attach(recovered)&&stream.imported==initial&&stream.mass_ok(),"rehydrate page with moving mass intact");spin(stream);check(stream.mass_ok(),"reloaded active parcel settles exactly once");
 Domain edge=setup();edge.open_cell({0,1,0});edge.add({0,1,0},11,full);spin(edge);Domain reopened=setup();reopened.open_cell({0,0,0});spin(reopened);check(edge.attach(reopened),"reattach sleeping neighbouring page");spin(edge);check(edge.fill({0,0,0})>.99&&edge.mass_ok(),"sleeping material notices a reopened empty page below");
 Domain drain=setup();box(drain,14,17,0,7,0,0);drain.add({15,4,0},15,full);drain.add({14,5,0},11,full);
 check(drain.shear({15,4,0},{16,4,0},1e5,1)&&drain.shear({14,5,0},{14,4,0},1e5,1)&&drain.moving.size()==2,"stage one boundary and one resident parcel");
 auto crosses_face=[](const Parcel &p){return (p.at.x<16)!=(p.to.x<16);};
 auto pending_tick=drain.tick_id;auto pending_seq=drain.next_id;
 check(drain.settle_selected(1,crosses_face)==1&&drain.settle_selected(1,crosses_face)==0&&drain.tick_id==pending_tick&&drain.next_id==pending_seq&&drain.moving.size()==1&&drain.mass_ok(),"finish only boundary transit without new work or losing resident transit");
 std::set<P> leaving;for(const auto &entry:drain.cells)if(entry.first.x<16)leaving.insert(entry.first);Domain parked;
 check(drain.detach(leaving,parked)&&!drain.travelling()&&parked.travelling()>0&&parked.mass_ok()&&drain.mass_ok(),"cross-page transaction drains while unrelated live parcel keeps its cold owner");
 check(drain.attach(parked)&&drain.moving.size()==1&&drain.mass_ok(),"resumed in-page motion has exactly one live owner");
 Domain serial=setup();box(serial,0,15,0,12,0,7);for(int x=0;x<16;x+=2)for(int z=0;z<8;z+=2)serial.add({x,9,z},11,full);
 Domain parallel=serial;parallel.workers=4;for(int j=0;j<80;j++){serial.tick(1300);parallel.tick(1300);}check(serial.save()==parallel.save(),"serial and four-worker proposal reductions are identical");
 for(double dx:{.25,.5,1.}){Domain pile=setup();pile.dx=dx;box(pile,-8,8,0,15,-1,1);Mass voxel=Mass(dx*dx*dx*1560.*1e6);for(int i=1;i<=10;i++)pile.add({0,i,0},11,voxel);spin(pile,350);
  double height=0,span=0;for(auto&e:pile.cells){if(pile.fill(e.first)<.05)continue;height=std::max(height,(e.first.y-1+pile.fill(e.first))*dx);span=std::max(span,std::abs(e.first.x)*dx);}
  std::cout<<"PILE dx="<<dx<<" relief_m="<<height<<" runout_m="<<span<<" apparent_envelope_deg="<<std::atan2(height,span)*180/3.14159265<<"\n";
  check(span>0&&height<10.*dx&&pile.mass_ok(),"pile spreads, loses relief and retains mineral mass");}
 if(argc>1){Journal j;check(j.open(argv[1]),"open OS SQLite journal");std::string payload=before,post="0\n";check(j.put("active",0,s,post),"first atomic checkpoint");check(!j.put("active",0,"duplicate",post),"duplicate revision rejected");int64_t rev=-1;std::string loaded,images;check(j.load("active",rev,loaded,images)&&rev==1&&loaded==s&&images==post,"read active afterimage atomically");check(j.put("active",1,payload,"2\n"),"advance revision");check(!j.put("active",1,s,post),"outdated writer rejected");Journal another;check(another.open(argv[1])&&another.load("active",rev,loaded,images)&&rev==2&&loaded==payload&&images=="2\n","second connection recovers new revision");}
 for(int width:{8,16,32}){Domain bench=setup();box(bench,0,width-1,0,10,0,width-1);for(int x=1;x<width;x+=3)for(int z=1;z<width;z+=3)bench.add({x,8,z},15,full);std::vector<double>us;for(int i=0;i<100;i++){auto t=std::chrono::steady_clock::now();bench.tick(4096);us.push_back(std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-t).count());}std::sort(us.begin(),us.end());std::cout<<"BENCH width="<<width<<" dx="<<bench.dx<<" cells="<<bench.cells.size()<<" p50_tick_us="<<us[50]<<" p95="<<us[95]<<" p99="<<us[99]<<" bytes_checkpoint="<<bench.save().size()<<" conservation_residual_mg="<<(bench.imported-bench.exported-bench.settled()-bench.travelling())<<"\n";check(bench.mass_ok(),"bounded-region benchmark conserves");}
 std::cout<<"TOTAL "<<pass<<" passed, "<<fail<<" failed\n";return fail?1:0;
}
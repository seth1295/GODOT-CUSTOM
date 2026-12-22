#include "register_types.h"
#include "core/object/class_db.h"
#include "scene/resources/mesh.h"
#include <cmath>
#include <vector>
#include <cstring>
#include <algorithm>

namespace flora {
using V = Vector3;
constexpr float tau = 6.28318530718f;
struct Family {
 const char *id,*name,*form;
 double lo,hi; int count; double angle,spread,leaf; int petals; unsigned tint; int years,bark;
 bool is(const char *s) const {return !strcmp(form,s);}
 bool in(const char *s) const {return strchr(s,id[0])!=nullptr;}
 int index() const {return (id[1]-48)*10+id[2]-48;}
};
static constexpr Family cat[]={
#include "catalogue.inc"
};
static_assert(sizeof(cat)/sizeof(Family)==183);
static uint32_t mix(uint32_t x){
 x^=x>>16;x*=0x7feb352dU;x^=x>>15;x*=0x846ca68bU;return x^(x>>16);
}
static float rnd(uint32_t k,uint32_t stream){return (mix(k+stream*0x9e3779b9U)>>8)*(1.f/16777216.f);}
static float sat(float x){return std::clamp(x,0.f,1.f);}
static V radial(float a){return V(cosf(a),0,sinf(a));}
const V up(0,1,0);
struct MeshPart {
 std::vector<V> pos,norm;
 std::vector<Vector2> uv;
 std::vector<Color> colors;
 std::vector<int32_t> idx;
 template <typename T> static Vector<T> pack(const std::vector<T> &v){
  Vector<T> result;result.resize(v.size());
  memcpy(result.ptrw(),v.data(),v.size()*sizeof(T));
  return result;
 }
 int vertex(V p,V n,float u,float v,Color c){int i=pos.size();pos.push_back(p);norm.push_back(n);uv.push_back(Vector2(u,v));colors.push_back(c);return i;}
 void tri(int a,int b,int c){idx.push_back(a);idx.push_back(b);idx.push_back(c);}
 void quad(int a,int b,int c,int d){tri(a,b,c);tri(b,d,c);}
 void emit(Ref<ArrayMesh> mesh,int slot){
  if(idx.empty())return;
  Array a;a.resize(Mesh::ARRAY_MAX);a[Mesh::ARRAY_VERTEX]=pack(pos);a[Mesh::ARRAY_NORMAL]=pack(norm);a[Mesh::ARRAY_COLOR]=pack(colors);a[Mesh::ARRAY_TEX_UV]=pack(uv);a[Mesh::ARRAY_INDEX]=pack(idx);
  mesh->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES,a);
  mesh->surface_set_name(mesh->get_surface_count()-1,String::num_int64(slot));
 }
};
struct Builder {
 const Family &f;
 uint32_t species,seed;
 int lod;
 float age,season,health,death,g,h,w,size,density;
 Color green,flower,wood;
 MeshPart parts[5];
 PackedFloat32Array axes;
 float progress(int i)const{return i*4<axes.size()?sat(axes[i*4]):1.f;}
 bool bloom,fruit,deciduous;
 V light;
 float r(int k)const{return rnd(seed,k);}
 bool pick(int i,int extra=0)const{return i%(1<<std::clamp(lod+extra-1,0,5))==0;}
 Builder(const Family &p,const Dictionary &state,int detail): f(p),lod(detail) {
  axes=state["axes"];species=int64_t(state["species"]);seed=int64_t(state["seed"]);age=state["age"];season=state["season"];health=state["health"];death=state["decay"];light=state["lean"];
  g=sat(float(state["growth"]));size=state["size"];density=state["density"];
  h=size*g*(1-.65f*death);w=h*f.spread*(.84f+.32f*rnd(species,4)); 
  float hue=.22f+.12f*rnd(species,2);
  green=Color::from_hsv(hue,.51f+.3f*r(6),.42f+.31f*rnd(species,6));flower=Color::hex((f.tint<<8)|255u);
  wood=Color(.81f,.73f,.64f);
  deciduous=(f.in("T")&&(f.index()<=8||(f.index()>=16&&f.index()<=19)||f.index()==22||f.index()==23))||f.is("pad")||f.is("grape");
  if(deciduous&&season>.61f)green=green.lerp(Color(.83,.35,.045),sat((season-.61f)*6));
  green=green.lerp(Color(.47,.32,.14),sat(1-health+death*4));
  flower=flower.lerp(Color(.37,.27,.16),sat(1-health+death*4));
  wood=wood.lerp(Color(.37,.33,.27),sat(death*2));
  bloom=g>.68f&&season>.14f&&season<.51f&&health>.2f;
  fruit=g>.72f&&season>=.51f&&season<.85f&&health>.2f;
  density*=sat(health*2)*(deciduous?sat((.9f-season)*10)*sat(season*12):1);
 }
 void tube(V a,V b,float ra,float rb,Color c,int slot=0,int sides=7,float rough=0){
  if(ra<=0||a.distance_squared_to(b)<1e-16f)return;
  MeshPart &m=parts[slot];V d=(b-a).normalized(),x=d.cross(fabsf(d.y)<.92f?up:V(1,0,0)).normalized(),z=d.cross(x);
  int n=std::max(3,sides-lod*2),k=m.pos.size();
  for(int i=0;i<=n;i++){
   float u=float(i)/n,t=tau*u;V nrm=x*cosf(t)+z*sinf(t);float rr=1+rough*cosf(5*t);
   m.vertex(a+nrm*ra*rr,nrm,u,0,c);m.vertex(b+nrm*rb*rr,nrm,u,a.distance_to(b)/std::max(.005f,ra*4),c);
   if(i){int j=k+2*i;m.quad(j-2,j-1,j,j+1);}
  }
 }
 void oval(V center,V radii,Color c,int slot=2,int n=9,float ribs=0){
  MeshPart &m=parts[slot];n=std::max(4,n-lod*2);int steps=std::max(3,n/2);
  for(int j=0;j<=steps;j++){
   float v=float(j)/steps,phi=(v-.5f)*tau*.5f;
   for(int i=0;i<=n;i++){
    float u=float(i)/n;V normal=radial(tau*u)*cosf(phi)+up*sinf(phi);
    V p=normal*radii;
    float edge=1+ribs*cosf(12*tau*u);
    if(slot==4)edge=1+.14f*sinf(tau*3*u+center.x*118)+.09f*sinf(tau*5*u+center.z*210);
    p.x*=edge;p.z*=edge;
    int k=m.vertex(center+p,(normal/radii).normalized(),u,1-v,c);
    if(i&&j)m.quad(k-n-2,k-n-1,k-1,k);
   }
  }
 }
 void leaf(V a,V dir,float width,Color c,int slot=1,float bend=.17f,int shape=0){
  float len=dir.length();if(len<1e-7f||width<=0)return;
  MeshPart &m=parts[slot];V axis=dir/len,side=axis.cross(fabsf(axis.y)>.996f?V(1,0,0):up).normalized(),normal=side.cross(axis);
  bool small=f.in("SVFHWMLGD")||slot==2||f.is("blossom");
  int steps=lod==0?(small?4:6):lod==1?(small?3:4):lod==2?3:2;
  int across=(lod==0&&!small)?2:1;
  for(int i=0;i<=steps;i++){
   float u=float(i)/steps;float breadth=powf(std::max(.0001f,sinf(u*3.14159f)),shape==2?.34f:.73f);
   if(shape==1)breadth*=i%2?.73f:1.12f;
   if(shape==3)breadth*=1.38f-u;
   for(int j=0;j<=across;j++){
    float t=2.f*j/across-1;V p=a+dir*u+side*(width*t*breadth)+normal*(len*bend*u*(1-u)*2+width*.21f*fabsf(t)*breadth);
    int k=m.vertex(p,(normal+axis*(bend*(4*u-2))-side*(.24f*t)).normalized(),.5f+.5f*t,1-u,c);
    if(i&&j)m.quad(k-across-2,k-1,k-across-1,k);
   }
  }
 }
 void rosette(V p,float radius,int count,Color c,float tilt,int slot=2){
  for(int j=0;j<count;j++)if(pick(j))leaf(p,(radial(j*tau/count)+up*tilt)*radius,radius*std::min(.65f,4.3f/count)*(1+lod*.4f),c,slot,-.19f,2);
 }
 void head(V p,float s,int k){
  if(s<=0||(!bloom&&!fruit))return;
  if(fruit){
   if(f.in("W")&&f.index()==1){oval(p,V(s,s,s)*.79f,Color(.91,.89,.81),3,11);if(!lod)rosette(p,s,32,Color(.94,.94,.91),.47f,3);}
   else if(f.in("T")&&(f.is("pine")||f.is("cone")))oval(p,V(.42,.91,.42)*s,wood,0,9,.12f);
   else oval(p,V(.71,.81,.71)*s,f.is("berry")||f.is("grape")?flower:f.is("fruit")||f.is("holly")?Color(.79,.097,.035):Color(.56,.37,.12),3);
   return;
  }
  float open=sat((season-.14f)*9+.15f*r(k));
  oval(p,V(.42,.38,.42)*s,Color(.78,.47,.066),3,5);
  if(f.is("ball")||f.is("clover")){
   oval(p+up*s*.23f,V(.63,.68,.63)*s,flower.darkened(.31f),2,11);
   if(lod<3)for(int j=0;j<(lod==0?48:18);j++){
    float u=float(j)/(lod==0?48:18);V ray=radial(j*2.4f)*sqrtf(1-u*u)+up*u;
    leaf(p+ray*s*.44f,ray*s*.49f,s*.118f,flower.lightened(.31f*r(k+j)),2,.32f,2);
   }
   return;
  }
  if(lod<3)rosette(p,s*(.35f+.65f*open),f.petals,flower,(f.is("bell")?-1.6f:f.is("cup")?.61f:.24f)+(1-open),2);
  else if(lod==3)leaf(p-V(s,0,0),V(2*s,0,0),s,flower,2);
  if(!lod&&s>.018f&&!f.in("STV"))for(int i=0;i<5;i++)tube(p,p+(up*.53f+radial(i*1.257f)*.24f)*s,.025f*s,.044f*s,Color(.95,.65,.09),3,3);
 }
 void foliage(V p,V d,float len,int k){
  if(r(k)>density||len<.00001f)return;
  V dir=d.normalized()*len; Color c=green.lightened(.097f*r(k+5));
  if(f.is("fern")||f.is("trunkfern")||f.is("palm")){
   int pairs=f.is("palm")?36:f.petals;
   V side=dir.cross(fabsf(dir.normalized().y)<.97f?up:V(1,0,0)).normalized();
   V prev=p;int inc=1<<std::min(lod,3);
   for(int j=inc;j<=pairs+inc-1;j+=inc){
    float u=std::min(1.f,float(j)/pairs);
    V q=p+dir*u+up*len*(.29f*u-.59f*u*u);
    tube(prev,q,len*(.014f-.009f*u),len*(.013f-.01f*u),c,1,5);prev=q;
    float length=len*(f.is("palm")?.29f:f.index()==1?.32f:.19f)*powf(std::max(.002f,sinf(u*3.08f)),.59f);
    for(int sign:{-1,1}){
     V out=side*length*sign+dir*(length/len)*.36f-up*length*.23f;
     leaf(q,out,len*(f.is("palm")?.012f:.35f/pairs)*inc,c,1,.13f,0);
     if(f.is("fern")&&f.index()==1&&lod==0)for(int m=1;m<6;m++)leaf(q+out*(m*.1f),out*.13f+dir*(m%2?.042f:-.042f),len*.009f,c);
    }
   }return;
  }else if(f.is("oak")){
   leaf(p,dir,len*.36f,c,1,.14f,1);
  }else if(f.is("maple")||f.is("cling")||f.is("pad")||f.is("grape")||f.is("tendril")){
   // A folded blade with one shared midrib and a lobed outline.
   V side=dir.cross(fabsf(dir.normalized().y)>.97f?V(1,0,0):up).normalized();
   V n=side.cross(dir).normalized();
   MeshPart &m=parts[1];int root=m.vertex(p,n,.5f,1,c);
   int center=m.vertex(p+dir*.39f+n*len*.095f,n,.5f,.61f,c);
   int previous=root;
   int lobes=f.is("pad")?3:5;
   for(int i=0;i<lobes*2+1;i++){
    float t=float(i)/(lobes*2);float angle=(t-.5f)*3.91f;
    float radius=(i%2?1.f:.47f)*(1-.34f*fabsf(t-.5f));
    float x=sinf(angle)*radius*.52f,y=.39f+cosf(angle)*radius*.63f;
    V pos=p+dir*y+side*len*x+n*len*(.021f+.082f*sinf(t*9.7f));
    int next=m.vertex(pos,(n+side*x*.4f).normalized(),.5f+x,1-y,c);
    m.tri(center,previous,next);previous=next;
   }m.tri(center,previous,root);
  }else if(f.is("compound")||f.is("twine")){
   tube(p,p+dir,len*.012f,len*.003f,c,1,4);
   for(int i=1;i<=f.petals;i++)if(pick(i-1)){
    float u=float(i)/(f.petals+1);
    for(int sign:{-1,1})leaf(p+dir*u,(dir*.15f+dir.rotated(up,sign*1.35f)*(.28f*(1-u*.68f))),len*.084f*(1+.45f*lod),c);
   }
  }else if(f.is("cone")||f.is("pine")){
   for(int i=0;i<9;i++)if(pick(i))leaf(p+dir*(i*.083f),dir*.55f+radial(i*2.4f)*len*.34f,len*(.039f+.023f*lod),c);
  }else leaf(p,dir,len*(f.is("weep")?.15f:f.is("holly")?.34f:.23f+.14f*rnd(species,9)),c,1,.09f+r(k+6)*.24f,f.is("holly")||f.in("W")?1:0);
 }
 void tree(){
  bool con=f.is("cone")||f.is("pine"),palm=f.is("palm")||f.is("trunkfern");
  float base=h*(f.in("S")?.032f:palm?.024f:.022f)*(.82f+.43f*r(14))*(.5f+.5f*g);
  auto center=[&](float u){return up*(u*h)+light*(h*u*u)+radial(u*7+r(15)*tau)*(h*u*(f.is("twist")?.116f:.017f));};
  int sections=lod<=1?16:8;
  for(int i=0;i<sections;i++){
   float u=float(i)/sections,v=float(i+1)/sections;
   tube(center(u),center(v),base*((palm?1:1-.95f*u)+(i==0?.65f:0)),base*(palm?.94f:1-.93f*v),wood,0,18,.11);
  }
  if(lod<3)for(int i=0;i<9;i++){
   V d=radial(i*2.4f);V p=d*base*(2+r(101+i)*3)-up*(base*.12f);
   tube(center(.036f),p,base*.65f,base*.29f,wood,0,10);V end=p+d*base*4-up*base*2;tube(p,end,base*.29f,base*.115f,wood);
   if(!lod)for(int j=0;j<3;j++){
    V dir=d.rotated(up,(j-1)*.71f);V q=end+dir*w*.46f-up*base*(1+3*r(81+i+j));
    tube(end,q,base*.12f,base*.032f,wood);
    for(int n=0;n<5;n++){V start=end.lerp(q,n*.2f);tube(start,start+dir.rotated(up,n%2?.71f:-.71f)*w*.13f-up*base*.7f,base*.031f,base*.002f,wood,0,4);}
   }
  }
  for(int i=0;i<f.count;i++){
   int k=1000+i*10000;float u=(i+.36f)/f.count,level=f.in("S")?.025f+u*.38f:con?.09f+u*.89f:.24f+u*.73f;
   V d=radial(i*2.39996f+r(k)*.65f+r(32)*tau+axes[i*4+1]);
   if(palm){if(pick(i)&&density>r(k+4))foliage(center(1),d+up*(u*1.7f-.81f),std::min(w*1.35f,std::max(float(f.leaf)*g,h*.236f))*(.8f+.32f*r(k)),k+3);continue;}
   float prog=progress(i);if(prog<=0)continue;
   float a=(f.angle+r(k+1)*18-9+axes[i*4+2]*12)*tau/360;
   float radius=w*(con?1-u*.91f:f.in("S")?1-.38f*u:.59f+.4f*sinf(u*3.8f))*(.69f+.45f*r(k+2))*prog;
   V origin=center(level),prev=origin;
   V ext=d*(radius*sinf(a))+up*std::min(h*(1.05f-level),radius*cosf(a)*(f.in("S")?1.8f:1.f));
   float thick=base*(.55f-.29f*u)*prog;
   bool live=r(k+10)<density;
   if(con&&live&&lod<4){
    int whorl=f.in("S")?5:4;
    for(int arm=1;arm<whorl;arm++){
     V other=d.rotated(up,arm*tau/whorl);
     V reach=other*(radius*(.84f+.27f*r(k+arm)))+up*radius*(f.index()==10?-.17f:.12f);
     V end=origin+reach;
     tube(origin,end,thick*.77f,thick*.04f,wood,0,6);
     V transverse=other.cross(up);
     int sprays=lod==0?16:lod==1?11:lod==2?7:4;
     for(int z=0;z<sprays;z++){
      float t=float(z)/sprays;V tip=origin+reach*t;
      float span=radius*(.78f-.46f*t);
      V axis=(transverse*(z%2?-1:1)*.59f+other*.41f+up*(.24f+r(k+arm*21+z)*.35f))*span;
      leaf(tip,axis,span*(.24f+.07f*lod),green.darkened(r(k+arm+z)*.31f),1,.15f,1);
      if(lod==0&&z%3==0)for(int m=0;m<4;m++)leaf(tip+axis*(m*.22f),(other*(m%2?1:-1)*.28f+up*.14f)*span,span*.045f,green,1,.18f);
     }
    }
   }
   if(lod>=4){
    if(!pick(i,lod==4?-2:-3))continue;
    tube(origin,origin+ext,thick,thick*.19f,wood,0,4);
    if(live)oval(origin+ext*.74f,V(radius*.64f,w*.4f,radius*.63f),green,1,10);
    continue;
   }
   int forks=f.in("S")?4:6;
   for(int j=1;j<=forks;j++){
    float t=float(j)/forks;
    V p=origin+ext*t+up*(radius*(f.is("weep")?-.51f:con?-.12f:.18f)*t*t)+radial(k+j)*radius*.033f;
    tube(prev,p,thick*(1.12f-t+1.f/forks),thick*(1.12f-t),wood,0,9);prev=p;
    if(j<2||!pick(j-2,-1))continue;
    V side=d.rotated(up,(j%2?1:-1)*(.7f+r(k+j)*.74f));
    V q=p+side*radius*.32f+up*(f.is("weep")?-.58f:con?.04f:.24f)*radius;
    tube(p,q,thick*.32f,thick*.059f,wood,0,6);
    if(f.is("fig")&&j==4)tube(q,V(q.x*1.02f,-base,q.z),base*.125f,base*.22f,wood);
    if(f.is("thorn")&&lod<2)tube(p,p-side*base*.68f,base*.045f,.00008,wood);
    if(!live)continue;
    if(con&&lod<3){
     V axis=(q-p).normalized(),cross=axis.cross(up).normalized();
     int count=lod==0?8:lod==1?6:4;
     for(int z=0;z<count;z++){
      float u=float(z)/count;V b=p.lerp(q,u);
      V v=(cross*(z%2?-1:1)+axis*.72f+up*(.23f-.51f*u))*radius*(.18f-.077f*u);
      leaf(b,v,radius*(.056f+.023f*lod),green.darkened(.24f*r(k+z)),1,.13f,1);
      if(!lod&&z%4==1)for(int needle=0;needle<5;needle++)leaf(b+v*(needle*.16f),v*.33f+axis*radius*(needle%2?.062f:-.062f),radius*.009f,green,1,.11f);
     }
     if(fruit&&j%4==0)head(q,std::min(.12f,radius*.13f),k+j);
     continue;
    }
    if(lod==3){oval(q,V(.31,.24,.3)*radius,green,1,10);continue;}
    float len=std::min(float(f.leaf)*(.77f+.43f*rnd(species,21)),radius*.38f);
    int nt=std::clamp(int(radius/std::max(.015f,len)*.68f),3,con?4:f.is("compound")?5:f.in("S")?5:10);
    for(int z=0;z<nt;z++)if(pick(z)){
     int id=k+200+j*100+z;V dd=radial(z*2.4f+r(id)) + up*(r(id+30)-.32f);
     V begin=p.lerp(q,float(z+1)/nt),tip=begin+dd*radius*.19f;
     tube(begin,tip,thick*.076f,thick*.018f,wood,0,4);
     int num=f.is("compound")?1:con?2:f.in("S")?4:5;
     for(int l=0;l<num;l++)if(pick(l)){
      V axis=radial(l*2.4f+r(id)*tau)+up*(r(id+40+l)-.39f);
      foliage(begin.lerp(tip,(l+1.f)/num),axis,std::max(len,radius*(f.is("compound")?.37f:f.is("weep")?.239f:.13f))*(1+.54f*lod),id*9+l);
     }
     if(r(id+80)<(f.is("blossom")||f.is("bloom")?.44f:.13f)&&(!con||fruit)){
      float rad=std::max(len*.32f,radius*(f.is("blossom")||f.is("bloom")?.057f:.014f));
      head(tip,rad,id);
      if(f.is("blossom")||f.is("bloom"))for(int a1=0;a1<2;a1++)head(tip+radial(a1*2.094f)*rad*1.4f,rad*.76f,id+a1);
     }
    }
   }
  }
  if(g<.3f)for(int i=0;i<5;i++)foliage(center(.71f+i*.06f),radial(i*2.4f)+up*.38f,std::min(h*.51f,float(f.leaf)),550+i);
 }
 void herb(){
  float length=std::min(float(f.leaf),h*.92f);bool fern=f.in("F")&&!f.is("joint");
  if(fern||f.is("succulent")||f.is("rosette")||f.is("basal")||f.is("iris")||f.is("rush")||f.is("club")){
   int n=std::max(10,f.count);
   for(int i=0;i<n;i++)if(pick(i)){
    V d=radial(i*2.4f)+up*(r(i)*1.6f+.25f);float len=h*(.68f+.38f*r(80+i));
    if(f.is("fern")&&(density<.01f||(i==0&&r(10)>density)))leaf(V(),d.normalized()*len*.72f,len*.054f,green,1,.6f);
    else if(f.is("fern"))foliage(V(),d,len,i+10);
    else if(f.is("fan")||f.is("antler")){
     V end=d.normalized()*len*.65f;tube(V(),end,h*.006f,h*.004f,green,1);
     for(int j=-2;j<=2;j++)leaf(end,d.rotated(up,j*.48f).normalized()*len*.48f,len*.083f,green,1,.11f,2);
    }else if(f.is("succulent")){
     if(f.index()==2||f.index()==5){
      V mid=d.normalized()*len*.46f;
      oval(mid,V(.21,.18,.21)*len,green,1,11);
      leaf(mid,d.normalized()*len*.47f,len*.18f,green,1,.2f,2);
      continue;
     }
     V t=d.normalized()*len;tube(V(),t*.54f,h*.071f,h*.085f,green,1,9);tube(t*.54f,t,h*.085f,h*.003f,green,1,9);
    }else leaf(V(),d.normalized()*length,length*(f.is("rush")||f.is("club")||f.is("iris")?.029f:.135f),green,1,.33f,f.in("W")?1:0);
   }
   if(fern||f.is("succulent")){if(!fern&&bloom) {tube(V(),up*h*1.5f,h*.015f,h*.009f,green,1);head(up*h*1.5f,h*.13f,34);}return;}
  }
  for(int i=0;i<f.count;i++)if(pick(i)){
   int k=800+i*200;float a=f.angle*.01745f*(.4f+.8f*r(k));V d=radial(i*2.4f+r(71)*tau);
   V top=(up*cosf(a)+d*sinf(a)+light)*h*(.69f+.37f*r(k+1));
   if(f.is("arch"))top.y*=.5f;
   V prev;
   for(int j=1;j<=8;j++){
    float t=j*.125f;V p=top*t+d*(w*t*(1-t)*(f.is("arch")?2.5f:.64f));
    tube(prev,p,h*(.009f-.005f*t),h*(.0085f-.005f*t),green,1,6);prev=p;
    if(f.is("basal")||f.is("club")||f.is("rush")||f.is("rosette"))continue;
    if(j<=6&&pick(j-1)){
     V dd=radial(i*2.4f+j*2.39f)+up*.35f;
     if(f.is("joint")||f.is("water")){
      for(int arm=0;arm<f.petals;arm++)if(pick(arm)){
       V reach=(radial(tau*arm/f.petals+t)+up*.55f)*length*(1-t*.67f);
       if(f.is("joint"))tube(p,p+reach,length*.013f,length*.004f,green,1,4);
       else leaf(p,reach,length*(f.index()==7?.14f:.038f),green,1,.13f);
      }
     }
     else if(f.is("clover")){if(j==6)rosette(p,length,3,green,.18f,1);}
     else if(f.is("flesh"))oval(p+dd*length*.39f,V(.32,.46,.34)*length,green,1,8);
     else foliage(p,dd,length*(1-.57f*t),k+j*10);
    }
    if(j>=5&&(f.is("bell")||f.is("spike")||f.is("spray"))){
     for(int l=0;l<3;l++){V q=p+radial(j*2.4f+l*2.094f)*h*.056f;tube(p,q,h*.002f,h*.001f,green,1,3);head(q,h*(f.is("bell")?.052f:.032f),k+j+l);}
    }
   }
   if(f.is("club")||f.is("rosette")||f.is("rush"))tube(top-up*h*.18f,top,h*.022f,h*.016f,flower,2,10);
   else if(f.is("umbel"))for(int j=0;j<10;j++){V q=top+(radial(j*2.4f)+up)*h*.105f;tube(top,q,h*.002f,h*.001f,green,1);head(q,h*.043f,k+j);}
   else if(!f.is("water")&&!f.is("joint"))head(top,h*(f.is("spike")?.048f:f.is("ray")?.12f:.099f),k);
  }
 }
 void vine(const PackedVector3Array &path){
  for(int i=0;i<f.count;i++)if(pick(i)){
   float phase=i*2.4f;int n=std::clamp(int(size/f.leaf*1.44f),12,175);V prev;
   int stride=1<<std::max(0,lod-1);for(int j=stride;j<n+stride;j+=stride){
    float t=std::min(j/float(n),g);float a=phase+t*(f.is("twine")||f.is("wrap")||f.is("strangle")?35:6);
    V p=up*(t*size)+radial(a)*w*(.07f+.34f*t);
    if(f.is("wrap")||f.is("twine")||f.is("strangle")||f.is("rope")||f.is("tendril")||f.is("grape"))p=up*(t*size)+radial(a)*size*(.05f+.012f*sinf(t*13+phase));
    if(f.is("wrap")&&f.in("H"))p+=radial(phase)*t*size*.12f;
    if(f.is("hang")||f.is("drape")){
     p=radial(phase)*size*.12f+radial(a+t*8)*size*.026f-up*t*size*(.58f+.42f*r(100+i));
     if(j==stride)prev=V(p.x,0,p.z);
    }
    if(f.is("runner"))p=radial(phase)*t*size+up*h*(.028f+.021f*sinf(t*30));
    if(f.is("cling")||f.is("pad")||f.is("hook")){
     p.x=size*((i+.5f)/f.count-.5f)*.41f*sqrtf(t)+sinf(t*22+i*4)*size*.022f;
     p.z=size*.003f;
    }
    if(path.size()>1){float u=t*(path.size()-1);int idx=std::min(int(u),int(path.size()-2));p=path[idx].lerp(path[idx+1],u-idx)+V(p.x*.22f,0,0);}
    float rr=std::min(h*.009f,float(f.leaf)*.068f)*(1-.75f*t)*(f.is("rope")?2.7f:1);
    tube(prev,p,rr,rr*.96f,wood,0,7);prev=p;
    int key=500+i*400+j;V d=radial(phase+j*2.399f)+up*.16f;
    float len=std::min(float(f.leaf),h*.28f)*(1.26f+.34f*lod);
    if(f.is("drape")&&f.in("LM")){
     if(lod<3)for(int m=0;m<3;m++){
      V twig=p+(d*.36f-up)*len*(.48f+r(key+m));
      tube(p,twig,rr*.7f,rr*.19f,flower,4,4);
      tube(p.lerp(twig,.42f),twig-d*len*.43f,rr*.42f,rr*.06f,flower,4,3);
     }
    }else if(pick(j-stride)){
     if((f.in("V")||f.is("wrap"))&&lod<=2){
      bool on_wall=f.is("cling")||f.is("pad")||f.is("hook");
      V out=on_wall?V((j%2?1:-1),r(key+9)-.5f,.37f):radial(a)+up*.28f;
      V tip=p+out*len*(1.24f+r(key+8));
      tube(p,tip,rr*.47f,rr*.146f,green,1,4);
      for(int m=0;m<(f.is("twine")?1:lod==0?3:2);m++){
       V sprig=on_wall?V(m%2?-1:1,r(key+m+5)*2-1,.29f):out.rotated(up,m*1.6f);
       foliage(p.lerp(tip,(m+1)*.25f),sprig,len*(1.23f+r(key+11)*.67f),key*5+m);
      }
     }else foliage(p,d,len,key);
    }
    if(lod<4&&j%8==4&&!f.in("LM"))head(p+radial(a)*len*.51f,std::min(h*.05f,float(f.leaf)*.51f),key);
    if(t>=g)break;
   }
  }
 }
 void colony(){
  bool fungus=f.in("D");
  if(!fungus||f.is("crust")||f.is("thread")||f.is("hair")){
   for(int i=0;i<f.count;i++)if(pick(i)){
    float rr=sqrtf(r(73+i));V p=radial(i*2.4f)*rr*h*.52f;p.z*=f.spread;
    float a=std::min(h*.42f,float(f.leaf)*g)*(.5f+.72f*r(i+300));
    if(f.is("film")||f.is("crust")||f.is("mat")||f.is("seam")||f.is("lobes")){
     float s=h*(.08f+.07f*r(i+240))*(1+lod*.38f);
     oval(p,V(s,std::max(.0001f,a*.11f),s*(.56f+.46f*r(i+113))),flower.darkened(.19f*r(i+41)),4,17,.13f);
     if(f.is("film")||f.is("crust")||f.in("G"))continue;
    }
    if(f.is("thread")){
     V prev=p;for(int j=1;j<10;j++){V next=prev+radial(i*2.4f+r(i*99+j)*1.91f)*a*.17f+up*(.002f*a);tube(prev,next,a*.016f,a*.014f,flower,4,4);prev=next;}continue;
    }
    if(f.is("cushion")){
      float puff=h*(.087f+.061f*r(i+37))*(1+.28f*lod);
      p.y=h*.086f*(1-rr*rr);
      oval(p,V(puff,puff*.74f,puff*.85f),flower.darkened(.32f*r(i+53)),4,10,.08f);
      if(lod<=2)for(int j=0;j<(lod==0?19:lod==1?9:4);j++){
       int key=i*77+j*2;
       V dir=radial(j*2.4f+i*.91f);float u=.93f*sqrtf(r(key+7));
       V from=p+(dir*u+up*(.71f*sqrtf(1-u*u)))*puff;
       float l=puff*(.29f+.32f*r(key+2));
       V normal=(dir*u+up).normalized();
       Color tint=flower.darkened(.18f+.51f*r(key+33));
       for(int b=0;b<(lod==0?4:2);b++)leaf(from,(normal+radial(b*1.571f+j)*.49f)*l,l*.14f*(1+lod),tint,4,.08f);
      }
      if(i%17!=0||!fruit)continue;
      p.y+=puff*.6f;
      a*=.87f;
    }
    V q=p+up*a+radial(i*3.7f)*a*.29f;
    tube(p,q,a*.056f,a*.03f,flower,4,4);
    if(f.is("goblet"))tube(q,q+up*a*.38f,a*.09f,a*.31f,flower,4,9);
    else if(f.is("feather")||f.is("lobes"))for(int j=1;j<=5;j++)leaf(p.lerp(q,j*.16f),radial(j*2.38f)*a*.5f+up*a*.3f,a*.097f,flower,4);
    else if(!f.is("hair"))rosette(q,a*.32f*(1+lod*.43f),4,flower,.63f,4);
    if(fruit&&i%7==0)oval(q,V(.11,.21,.11)*a,Color(.59,.32,.12),3,6);
   }return;
  }
  for(int i=0;i<f.count;i++)if(pick(i)){
   float s=h*(.51f+.54f*r(i+73));V p=radial(i*2.4f)*w*sqrtf(r(i));V q=p+up*s*.73f;
   if(f.is("shelf")){
    V out=radial(i*2.39f);p=V(0,h*i/f.count,0);q=p+out*s*(.32f+r(i)*.19f);
    for(int j=0;j<4;j++)oval(p.lerp(q,.62f+j*.12f)+up*s*j*.011f,V(.37f-.029f*j,.071f,.34f-.019f*j)*s,flower.lightened(.1f*j),2,21,.038f);
    if(lod<2)for(int j=0;j<17;j++)tube(p-up*s*.043f,q+out.rotated(up,(j-8)*.177f)*s*.21f-up*s*.028f,s*.016f,s*.006f,Color(.81,.79,.66),3,3);
    continue;
   }
   if(f.is("puff")||f.is("jelly")){oval(p+up*s*.29f,V(.43,.41,.39)*s,flower,2,13,f.is("jelly")?.2f:.02f);continue;}
   tube(p,q,s*(f.is("bolete")?.218f:.091f),s*.059f,Color(.91,.84,.71),3,9);
   if(f.is("coral")){for(int j=0;j<5;j++)tube(q,q+(up+radial(j*1.25f))*s*.29f,s*.044f,s*.019f,flower,2);continue;}
   if(f.is("goblet")){tube(q-up*s*.38f,q,s*.09f,s*.39f,flower,2,14);continue;}
   float rad=s*(f.is("ink")?.24f:.49f);
   oval(q,V(rad,s*(f.is("ink")?.38f:.22f),rad),flower,2,18);
   if(lod<2)for(int j=0;j<f.petals;j++)tube(q-up*s*.185f,q+radial(tau*j/f.petals)*rad*.87f-up*s*.096f,.009f*s,.006f*s,Color(.72,.61,.49),3,3);
  }
 }
 void water(){
  for(int i=0;i<f.count;i++)if(pick(i)){
   V p=radial(i*2.4f)*sqrtf(r(31+i))*w;float s=std::min(float(f.leaf),h*.47f);
   if(f.is("float")){rosette(p,s,f.petals,green,.22f,1);tube(p,p-up*s*.9f,s*.022f,s*.007f,wood);if(f.index()==6)head(p+up*s*.16f,s*.44f,i);}
   else {V q=p+(f.is("lotus")?up*h*.34f:V());tube(-up*h*.41f,q,s*.029f,s*.018f,green,1);oval(q,V(.56,.029,.54)*s,green,1,20);if(i%3==0){tube(q,q+up*s*.22f,s*.02f,s*.01f,green,1);head(q+up*s*.22f,s*.36f,i);}}
  }
 }
 void cactus(){
  if(f.is("padcactus")){for(int i=0;i<f.count;i++)if(pick(i)){
   V p;for(int j=0;j<3;j++){V q=p+(radial(i*2.4f)*.49f+up)*h*.29f;oval((p+q)*.5f,V(.11,.19,.06)*h,green,1,11);p=q;}head(p,h*.04f,i);
  }return;}
  int n=f.is("barrel")?1:f.count;
  for(int i=0;i<n;i++)if(pick(i)){
   V p=i?up*h*(.19f+.34f*r(i))+radial(i*2.4f)*w:V();float a=i?h*.37f:h,b=f.is("barrel")?w:h*.071f;
   if(i)tube(up*p.y,p,b,b,green,1,24,.1f);
   if(f.is("column")){
    tube(p,p+up*(a-b*.68f),b,b*.95f,green,1,32,.09f);
    oval(p+up*(a-b*.67f),V(.96,.76,.96)*b,green,1,24,.078f);
   }else oval(p+up*a*.48f,V(b,a*.52f,b),green,1,36,.11f);
   if(!lod)for(int j=0;j<120;j++){float v=(j/12-4.5f)*.17f;V d=radial(j*tau/12);V q=p+up*a*(.48f+.52f*v)+d*b*sqrtf(1-v*v);tube(q,q+d*b*.26f,b*.021f,b*.001f,wood,0,3);}
   head(p+up*a,b*.46f,i);
  }
 }
 Ref<ArrayMesh> build(const PackedVector3Array &path){
  Ref<ArrayMesh> mesh;mesh.instantiate();if(death>=1)return mesh;
  if(g<.004f){oval(V(),V(.71,.45,1)*std::clamp(size*.009f,.001f,.032f),wood,0); }
  else if(lod==5){
   if(f.in("MGLD")||f.is("float")||f.is("lily"))oval(V(),V(.61,.088,.6)*h,flower,4,6);
   else if(f.in("V")||f.is("runner")||f.is("drape"))vine(path);
   else {tube(V(),up*h*.72f,h*.026f,h*.011f,wood,0,3);if(density>0||!f.in("TS"))oval(up*h*.62f,V(w,h*.42f,w),green,1,6);if(bloom||fruit)oval(up*h*.93f,V(.15,.08,.15)*h,flower,2,5);}
  }
  else if(f.is("trunkfern")||f.in("T")||(f.in("S")&&!f.is("arch")&&!f.is("spike")&&!f.is("ball")))tree();
  else if(f.in("V")||f.is("runner")||f.is("wrap")||f.is("hook")||f.is("drape"))vine(path);
  else if(f.in("MGLD"))colony();
  else if(f.is("lily")||f.is("lotus")||f.is("float"))water();
  else if(f.is("padcactus")||f.is("barrel")||f.is("column"))cactus();
  else herb();
  if(death>0){
   for(auto &part:parts){
    for(size_t vi=0;vi<part.pos.size();vi++){
     V &point=part.pos[vi];
     if(f.in("TS")){
      float fall=sat((death-.32f)*3.5f)*1.52f;
      V axis=radial(r(432)*tau);
      point=point.rotated(axis,fall);
      part.norm[vi]=part.norm[vi].rotated(axis,fall);
      if(point.y<0)point.y*=1-sat(fall);
     }else point.y*=1-.91f*sat(death*2.6f);
    }
   }
  }
  for(int i=0;i<5;i++)parts[i].emit(mesh,i);
  return mesh;
 }
};
}
using namespace flora;
class BotanicalSimulator : public RefCounted {
 GDCLASS(BotanicalSimulator, RefCounted);
protected:
 static void _bind_methods(){
  ClassDB::bind_method(D_METHOD("catalogue"),&BotanicalSimulator::catalogue);
  ClassDB::bind_method(D_METHOD("plant","family","world","species","individual"),&BotanicalSimulator::plant);
  ClassDB::bind_method(D_METHOD("advance","organism","days","environment"),&BotanicalSimulator::advance);
  ClassDB::bind_method(D_METHOD("geometry","organism","lod","path"),&BotanicalSimulator::geometry);
  ClassDB::bind_method(D_METHOD("cross_pollinate","mother","father","serial"),&BotanicalSimulator::cross_pollinate);
  ClassDB::bind_method(D_METHOD("simulate_region","population","days","conditions"),&BotanicalSimulator::simulate_region);
 }
public:
 Array catalogue()const{
  Array list;
  for(auto &f:cat){Dictionary d;d["id"]=f.id;d["name"]=f.name;d["form"]=f.form;d["minimum"]=f.lo;d["maximum"]=f.hi;d["lifespan"]=f.years;d["bark"]=f.bark;list.push_back(d);}return list;
 }
 Dictionary plant(int index,int world,int species,int individual)const{
  ERR_FAIL_INDEX_V(index,183,Dictionary());
  const Family &f=cat[index];uint32_t s=mix(mix(world)^mix(index+331)^mix(species+151u)),seed=mix(s^mix(individual));
  Dictionary d;d["family"]=index;d["world"]=world;d["line"]=species;d["individual"]=individual;d["species"]=int64_t(s);d["seed"]=int64_t(seed);
  d["size"]=f.lo+(f.hi-f.lo)*sat(.1f+.8f*rnd(s,1)+.2f*(rnd(seed,1)-.5f));
  d["density"]=.8f+.2f*rnd(s,13);d["life"]=365.25*f.years*(.79f+.42f*rnd(seed,2));
  d["maturity"]=f.in("T")?std::min(365.25*36,double(d["life"])*.139):f.in("SV")?std::min(1140.,double(d["life"])*.19):f.in("D")?21.:f.in("GLM")?197.:96.;
  d["moisture"]=f.in("A")?.94f:f.in("U")?.17f:f.in("MGDF")?.74f:.32f+.29f*rnd(s,17);
  d["shade"]=.1+.52*rnd(s,19);d["age"]=0.;d["growth"]=0.;d["health"]=1.;d["season"]=0.;d["decay"]=0.;d["lean"]=Vector3();d["stage"]="propagule";d["offspring"]=0;d["generation"]=0;
  PackedFloat32Array axes;axes.resize(4*f.count);axes.fill(0.f);d["axes"]=axes;
  return d;
 }
 Dictionary cross_pollinate(const Dictionary &a,const Dictionary &b,int serial)const{
  ERR_FAIL_COND_V(a["species"]!=b["species"]||a["family"]!=b["family"],Dictionary());
  Dictionary c=plant(a["family"],a["world"],a["line"],int(mix(uint32_t(int64_t(a["seed"]))^mix(int64_t(b["seed"]))^mix(serial))));
  for(const char *k:{"size","density","moisture","shade"})c[k]=(.5*double(a[k])+.5*double(b[k]))*(.963+.074*rnd(int64_t(c["seed"]),String(k).hash()));
  c["generation"]=int(a["generation"])+1;return c;
 }
 Dictionary advance(const Dictionary &input,double days,const Dictionary &env)const{
  Dictionary d=input.duplicate();int index=d["family"];ERR_FAIL_INDEX_V(index,183,Dictionary());const Family &f=cat[index];
  double age=d["age"],life=d["life"],m=d["maturity"],health=d["health"],g=d["growth"],decay=d["decay"],old=age;
  float sun=env.get("sun",.85),water=env.get("water",d["moisture"]),temp=env.get("temperature",22.),soil=env.get("soil",1.),nut=env.get("nutrients",1.),crowd=env.get("competition",0.),humidity=env.get("humidity",.75),depth=env.get("depth",.45);
  float quality=sat(1.32f-fabsf(water-float(d["moisture"]))*1.96f)*sat(1.4f-fabsf(temp-21)*.052f)*sat(1+sun-float(d["shade"]))*sat(1.15f-.87f*crowd)*sat(.28f+.85f*nut);
  if(f.in("MGDL"))quality*=sat(humidity*1.8f);else if(f.in("A"))quality*=sat(depth*6);else quality*=sat(.31f+soil);
  if(bool(env.get("kill",false)))health=0;
  V lean=d["lean"],target=env.get("light_direction",V());target.y=0;target=target.limit_length(1)*.19f+V(env.get("wind",V())).limit_length(1)*.043f;
  double end=age+std::clamp(days,0.,1000000.);
  while(age<end){
   double step=std::min(end-age,std::max(1.,m*.042)),year=fmod(age/365.25,1.);
   if(health>0){
    bool dormant=(year>.88||year<.065)&&f.in("TSV")&&temp<12;
    health=std::clamp(health+(quality-.31)*step/std::max(13.,m*.24),0.,1.);
    if(!dormant){double delta=step*quality*health/m;g=std::min(1.,g+delta);lean=lean.lerp(target,sat(delta*1.6f));}
    if(age+step>=life)health=0;
    else if(age>life*.84)health=std::min(health,(life-age)/(.16*life));
    if(g>.72&&health>.25&&floor(age/365.25-.76)<floor((age+step)/365.25-.76))d["offspring"]=int(d["offspring"])+1+int(rnd(int64_t(d["seed"]),int(age))*9);
   }else decay=std::min(1.,decay+step*(.3+humidity)/std::max(12.,std::min(3650.,m*.59)));
   age+=step;if(decay>=1){age=end;break;}
  }
  double season=env.get("season",fmod(age/365.25,1.));d["age"]=age;d["season"]=season;d["growth"]=g;d["health"]=health;d["lean"]=lean;d["decay"]=decay;
  d["stage"]=decay>=1?"decomposed":health<=0?(decay>.24?"decomposing":"dead"):age>life*.84?"senescent":g<.004?"propagule":g<.08?"sprout":g<.54?"juvenile":g<.72?"young adult":season>.14&&season<.51?(f.in("MGLDF")?"sporing":f.in("T")&&f.index()>=9&&f.index()<=13?"pollen":"flowering"):season>=.51&&season<.85?"dispersal":"mature";
  PackedFloat32Array axes=d["axes"];
  if(axes.size()!=4*f.count){axes.resize(4*f.count);axes.fill(0.f);}
  float *raw=axes.ptrw();
  for(int i=0;i<f.count;i++){
   float *p=raw+i*4;
   if(p[0]<0){
    if(age-p[3]<m*.36||health<=.52||!f.in("TSHVW")||f.is("palm")||f.is("pine")||f.is("cone"))continue;
    p[0]=.0001f;p[1]+=.43f;
   }
   float expected=sat((g-float(i+.36f)/f.count*.54f)*2.4f);
   float added=std::min(std::max(0.f,expected-p[0]),float((age-old)*quality/m*2.4));
   if(p[0]==0&&added>0)p[3]=float(old);
   p[0]+=added;
   p[1]+=added*(target.x*cosf(i*2.4f)-target.z*sinf(i*2.4f));
   p[2]+=added*(1-quality);
  }
  if(health>0&&g>=.72&&age<=life*.84){
   if((season>.88||season<.065)&&temp<12&&f.in("TSV"))d["stage"]="dormant";
   else if(f.in("G")&&season<.51)d["stage"]="colonising";
   else if(f.in("D")&&season>.14&&season<.51)d["stage"]="fruiting";
   else if((f.is("cone")||f.is("pine"))&&season>.14&&season<.51)d["stage"]="pollen";
   else if(f.is("trunkfern")&&season>.14&&season<.51)d["stage"]="sporing";
  }
  d["axes"]=axes;d["elapsed"]=age-old;return d;
 }
 Ref<ArrayMesh> geometry(const Dictionary &d,int lod,const PackedVector3Array &path)const{
  int i=d["family"];ERR_FAIL_INDEX_V(i,183,Ref<ArrayMesh>());ERR_FAIL_INDEX_V(lod,6,Ref<ArrayMesh>());Builder b(cat[i],d,lod);return b.build(path);
 }
 PackedFloat32Array simulate_region(PackedFloat32Array population,float days,float conditions)const{
  float *p=population.ptrw();for(int i=0;i+3<population.size();i+=4){
   p[i]+=days;p[i+1]=sat(p[i+1]+days*conditions/std::max(p[i+2],1.f));if(p[i]>p[i+3])p[i+1]=-1;
  }return population;
 }
};
#include "botanical_world.h"
void initialize_botanica_module(ModuleInitializationLevel level){if(level==MODULE_INITIALIZATION_LEVEL_SCENE){GDREGISTER_CLASS(BotanicalSimulator);GDREGISTER_CLASS(BotanicalWorld3D);}}
void uninitialize_botanica_module(ModuleInitializationLevel level){}

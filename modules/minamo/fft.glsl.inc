R"SEA(#version 450
#define GRID 256
// Adapted from Minamo ocean.js. One workgroup owns one row/column.
layout(local_size_x=GRID) in;
layout(std430,set=0,binding=0) readonly buffer First {vec4 h0[];};
layout(std430,set=0,binding=1) readonly buffer Second {vec4 h1[];};
layout(std430,set=0,binding=2) buffer Fields {vec2 field[];};
layout(std430,set=0,binding=3) buffer Memory {float foam[];};
layout(set=0,binding=4,rgba32f) uniform writeonly image2DArray displacement;
layout(set=0,binding=5,rgba16f) uniform writeonly image2DArray derivatives;
layout(set=0,binding=6,rgba16f) uniform writeonly image2DArray moments;
layout(push_constant,std430) uniform Params {
 int stage; float seconds; float blend; float dt;
 vec4 lengths; float chop; float epoch; float decay; float gain;
} p;
const float TAU=6.28318530718;
shared vec2 tmp[GRID];
vec2 mulc(vec2 a,vec2 b){return vec2(a.x*b.x-a.y*b.y,a.x*b.y+a.y*b.x);}
vec2 turn(vec2 a){return vec2(-a.y,a.x);}
vec2 energy(vec2 a,vec2 b){
 float l=dot(a,a),r=dot(b,b);
 return (l>r?a:b)*sqrt(mix(l,r,p.blend)/max(1e-35,max(l,r)));
}
void main(){
 int x=int(gl_LocalInvocationIndex),y=int(gl_WorkGroupID.x),c=int(gl_WorkGroupID.y);
 int i=c*(GRID*GRID)+y*GRID+x,a=c*(4*GRID*GRID)+y*GRID+x;
 if(p.stage==0){
  vec2 k=vec2(x-(GRID/2),y-(GRID/2))*(TAU/p.lengths[c]);
  float len=max(length(k),1e-7),w=sqrt(9.81*len);
  float phase=w*p.seconds;
  vec2 e=vec2(cos(phase),sin(phase));
  vec2 h=mulc(energy(h0[i].xy,h1[i].xy),e)+mulc(energy(h0[i].zw,h1[i].zw),e*vec2(1,-1));
  vec2 ih=turn(h);
  field[a]=(-k.x*ih+k.y*h)/len;
  field[a+(GRID*GRID)]=h-(k.x*k.y/len)*ih;
  field[a+(2*GRID*GRID)]=k.x*ih-k.y*h;
  field[a+(3*GRID*GRID)]=-(k.x*k.x*h+k.y*k.y*ih)/len;
 }else if(p.stage<3){
  int j=(c*4+int(gl_WorkGroupID.z))*(GRID*GRID)+(p.stage==1?y*GRID+x:x*GRID+y);
  tmp[bitfieldReverse(uint(x))>>(32-findMSB(GRID))]=field[j];
  barrier();
  for(int s=1;s<GRID;s*=2){
   if(x<(GRID/2)){
    int lane=x&(s-1),offset=x*2-lane;
    float phi=TAU*.5*float(lane)/float(s);
    vec2 u=tmp[offset],v=mulc(tmp[offset+s],vec2(cos(phi),sin(phi)));
    tmp[offset]=u+v;tmp[offset+s]=u-v;
   }
   barrier();
  }
  field[j]=tmp[x];
 }else{
  float signum=((x+y)&1)==0?1.:-1.;
  vec2 horiz=field[a]*signum*p.chop,h=field[a+(GRID*GRID)]*signum;
  vec2 dh=field[a+(2*GRID*GRID)]*signum,d=field[a+(3*GRID*GRID)]*signum*p.chop;
  float xz=h.y*p.chop,J=(1.+d.x)*(1.+d.y)-xz*xz;
  float f=max(p.dt<0.?0.:foam[i]*exp(-p.dt*p.decay),clamp((.35-J)*p.gain,0.,1.));
  foam[i]=f;
  ivec3 pos=ivec3(x,y,c);
  imageStore(displacement,pos,vec4(horiz.x,h.x,horiz.y,xz));
  imageStore(derivatives,pos,vec4(dh,d));
  imageStore(moments,pos,vec4(f,J,dh*dh));
 }
}
)SEA"

shader_type spatial;
render_mode unshaded,cull_disabled,depth_draw_never,shadows_disabled,fog_disabled;
#include "res://surface.gdshaderinc"
uniform int mode=0;
uniform float wind_speed=5.;
uniform vec2 wind_dir=vec2(0.,1.);
varying float alpha;
varying float kind;
float rng(float seed){
 return fract(sin(seed*17.33+1.9)*4375.54);
}
void vertex(){
 float id=float(INSTANCE_ID);
 float r=rng(id),q=rng(id+3251.);
 float cycle=mode==0?.83:1.4;
 float lifetime=fract(seconds/cycle+r);
 float epoch=floor(seconds/cycle+r);
 vec3 camera=INV_VIEW_MATRIX[3].xyz;
 vec2 anchor=floor(camera.xz/24.)*24.;
 vec2 p=anchor+(vec2(rng(id*7.+epoch),rng(id+epoch+83.91))-.5)*96.;
 float size=.0;
 vec3 world=vec3(0.);
 float strength=0.;
 kind=float(mode);
 if(mode==0){
  vec3 offset=displacement(p,0.,false);
  float foam=0.;
  for(int i=0;i<layers;i++){
   foam=max(foam,textureLod(foam_map,vec3(p/scales[i]+shift[i],float(i)),0.).r);
  }
  float rain=squall.w*envelope(p,0.);
  strength=clamp((foam-.18)*1.35,0.,1.)*smoothstep(5.,16.,wind_speed)+rain*.26;
  float tt=lifetime*cycle;
  world=vec3(p.x+offset.x,offset.y+packet(p+offset.xz),p.y+offset.z);
  world.y+=max(0.,(2.+q*3.)*tt-4.905*tt*tt);
  world.xz+=tt*wind_speed*wind_dir*.24;
  size=mix(.02,.19,q)*(.4+lifetime);
 }else if(mode==1){
  if(events>0){
   int idx=INSTANCE_ID%events;
   vec4 a=event_a[idx],b=event_b[idx];
   float tt=a.z-q*.16;
   vec2 d=vec2(cos(6.283*r),sin(6.283*r));
   float s=max(.01,sqrt(abs(b.x)*19.62));
   vec2 base=a.xy+d*tt*s*(q+.18);
   float y=displacement(base,0.,false).y;
   world=vec3(base.x,y+tt*s*(1.+r)-4.905*tt*tt,base.y);
   strength=step(.0,tt)*step(y,world.y)*min(1.,abs(b.x)*6.);
   size=.015+.045*r;
  }
 }else{
  if(events>0){
   int idx=INSTANCE_ID%events;
   vec4 a=event_a[idx];
   vec2 base=a.xy+vec2(cos(id),sin(id))*(r+.07)*a.w;
   world=vec3(base.x,-q*1.3+a.z*(.12+.22*r),base.y);
   strength=(1.-smoothstep(.2,4.,a.z))*step(world.y,0.);
   size=.003+.025*r;
  }
 }
 float distance_m=length(world-camera);
 alpha=strength*(1.-smoothstep(18.,32.,distance_m))*mix(1.,sin(3.14159*lifetime),float(mode==0));
 VERTEX=(VIEW_MATRIX*vec4(world,1.)).xyz+VERTEX*size;
 POSITION=PROJECTION_MATRIX*vec4(VERTEX,1.);
}
void fragment(){
 float r=length(UV-.5)*2.;
 float profile=1.-smoothstep(.03,1.,r);
 if(kind>1.5){profile=profile*.2+smoothstep(.58,.84,r)*(1.-smoothstep(.84,.98,r));}
 ALBEDO=vec3(.84,.945,1.)*(.75+max(0.,sun.y));
 ALPHA=clamp(profile*alpha,0.,1.);
}

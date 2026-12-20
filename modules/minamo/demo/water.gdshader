shader_type spatial;
render_mode unshaded,cull_disabled,depth_draw_always,fog_disabled;
#include "res://surface.gdshaderinc"
uniform sampler2D background : hint_screen_texture,filter_linear,repeat_disable;
uniform sampler2D depth_tex : hint_depth_texture,filter_nearest,repeat_disable;
uniform float camera_side=1.;
uniform bool sky_enabled=false;
uniform sampler2D radiance_tex : filter_linear_mipmap,repeat_enable;
vec3 env_sky(vec3 r,float roughness){
 if(!sky_enabled){return sky_light(r);}
 vec2 uv=vec2(atan(r.z,r.x)/TAU+.5,acos(clamp(r.y,.005,1.))/PI);
 return textureLod(radiance_tex,uv,clamp(log2(1.+roughness*roughness*2048.),0.,9.)).rgb;
}
varying vec2 param;
varying vec3 pos;
varying float height;
void vertex(){
 param=VERTEX.xz+MODEL_MATRIX[3].xz;
 vec3 d=displacement(param,length(VERTEX.xz)*.01227,true);
 VERTEX+=d;
 VERTEX.y+=packet(param+d.xz);
 height=VERTEX.y;
 pos=VERTEX+MODEL_MATRIX[3].xyz;
}
float linear_z(vec2 uv,mat4 inv){
 vec4 v=inv*vec4(uv*2.-1.,textureLod(depth_tex,uv,0.).x,1.);
 return -v.z/max(v.w,1.e-7);
}
float fresnel(float a,float n){
 float v=1.-(1.-a*a)/(n*n);
 if(v<=0.){return 1.;}
 float b=sqrt(v),r=(a-n*b)/max(a+n*b,.0001),s=(b-n*a)/max(b+n*a,.0001);
 return .5*(r*r+s*s);
}
float ring(vec2 x,float t){
 vec2 cell=floor(x);
 float seed=fract(sin(dot(cell,vec2(79.1,153.6)))*43758.5);
 vec2 uv=fract(x)-.5+.26*vec2(sin(seed*47.),cos(seed*71.));
 float phase=fract(seed+t),r=length(uv);
 return sin(65.*(r-phase*.41))*exp(-80.*pow(abs(r-phase*.41),2.))*(1.-smoothstep(.28,.48,r))*(1.-phase);
}
void fragment(){
 vec3 camera=INV_VIEW_MATRIX[3].xyz;
 vec3 ray=normalize(pos-camera);
 float distance_m=length(pos-camera);
 float pixel=max(length(dFdx(param)),length(dFdy(param)));
 vec4 slopes=vec4(0.);
 float cross_slope=0.,foam=0.,variance=0.;
 for(int i=0;i<layers;i++){
  vec3 uv=vec3(param/scales[i]+shift[i],float(i));
  vec4 m=texture(foam_map,uv);
  vec4 d=texture(deriv_map,uv);
  float w=1.-smoothstep(.002,.025,pixel/scales[i]);
  slopes+=d*w;
  cross_slope+=texture(disp_map,uv).w*w;
  foam=max(foam,m.x*max(.1,w));
  variance+=max(0.,m.z+m.w-dot(d.xy,d.xy)*w*w);
 }
 vec3 n=normalize(cross(vec3(cross_slope,slopes.y,1.+slopes.w),vec3(1.+slopes.z,slopes.x,cross_slope)));
 if(events>0 || gust.z>0.){
  vec2 p=pos.xz;
  n.xz-=vec2(packet(p+vec2(.01,0.))-packet(p-vec2(.01,0.)),packet(p+vec2(0.,.01))-packet(p-vec2(0.,.01)))*50.;
 }
 float rain=squall.w*envelope(pos.xz,0.);
 if(rain>.001 && distance_m<90.){
  float r=ring(pos.xz*5.,seconds*2.)+.6*ring(pos.xz*8.+11.,seconds*2.9);
  n.xz+=vec2(dFdx(r),dFdy(r))*rain*.12;
 }
 n=normalize(n);
 vec4 near_pos=INV_PROJECTION_MATRIX*vec4(SCREEN_UV*2.-1.,1.,1.);
 float side=camera_side;
 if(abs(side)<.5){side=signed_water((INV_VIEW_MATRIX*vec4(near_pos.xyz/near_pos.w,1.)).xyz);}
 bool under=side<0.;
 n=faceforward(n,ray,n);
 float eta=under?1.333:1./1.333;
 float F=fresnel(clamp(-dot(ray,n),0.,1.),1./eta);
 vec3 reflected=reflect(ray,n),transmitted=refract(ray,n,eta);
 float rough=clamp(sqrt(.001+.5*variance+.012*rain),.03,.6);
 float a=max(.0094,rough*rough);
 float nh=max(dot(n,normalize(sun-ray)),0.);
 float den=nh*nh*(a*a-1.)+1.;
 float glint=a*a/(3.14159*den*den);
 vec3 color;
 if(under){
  vec3 incoming=env_sky(transmitted,rough*.65)*1.777+vec3(8.)*pow(max(dot(transmitted,sun),0.),5000.);
  color=mix(incoming,sea_light(reflected,1.),F);
 }else{
  float front=-VERTEX.z;
  vec2 offset=(mat3(VIEW_MATRIX)*n).xy*vec2(.03,-.03)/max(1.,front*.15);
  vec2 uv=clamp(SCREEN_UV+offset*clamp((linear_z(SCREEN_UV,INV_PROJECTION_MATRIX)-front)*.4,0.,1.),vec2(.001),vec2(.999));
  float back=linear_z(uv,INV_PROJECTION_MATRIX);
  if(back<front){uv=SCREEN_UV;back=linear_z(uv,INV_PROJECTION_MATRIX);}
  float travel=max(back-front,0.)/max(.15,-(mat3(VIEW_MATRIX)*transmitted).z);
  vec3 extinction=exp(-travel*(absorption+scattering));
  vec3 through=mix(sea_light(transmitted,0.),textureLod(background,uv,0.).rgb,extinction);
  through+=vec3(.03,.21,.14)*clamp(2.*height+.3,0.,1.)*pow(max(dot(ray,sun),0.),4.);
  color=mix(through,env_sky(reflected,rough),F);
  float vh=max(dot(normalize(sun-ray),-ray),.001);
  color+=vec3(4.1755,4.2322,3.8563)*glint*fresnel(vh,1.333)*.25/max(.08,dot(n,-ray));
  color=mix(color,vec3(.85,.94,.99)*(.55+.45*max(dot(n,sun),0.)),clamp(foam*.8,0.,1.));
  float mist=1.-exp(-distance_m*(.000045+rain*.0007));
  color=mix(color,env_sky(ray,.23),mist);
  color=mix(color,env_sky(ray,.015),smoothstep(17000.,30600.,distance_m));
 }
 ALBEDO=clamp(color,vec3(0.),vec3(100.));
 ALPHA=1.;
}

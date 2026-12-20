// Shared by adaptive geometry and the near-plane distance test.
uniform sampler2DArray disp_map : filter_linear,repeat_enable;
uniform sampler2DArray deriv_map : filter_linear_mipmap,repeat_enable;
uniform sampler2DArray foam_map : filter_linear_mipmap,repeat_enable;
uniform vec4 scales=vec4(250.,37.,7.3,1861.);
uniform int layers=3;
uniform float seconds=0.;
uniform vec3 sun=vec3(.55428135,.74180053,.37749723);
uniform vec3 absorption=vec3(.42,.065,.025);
uniform vec3 scattering=vec3(.02,.03,.045);
uniform vec2 shift[4];
uniform vec4 event_a[16];
uniform vec4 event_b[16];
uniform int events=0;
uniform vec4 squall=vec4(0.);
uniform vec4 gust=vec4(0.);
uniform float phases[5];
float envelope(vec2 pos,float past){
 vec2 d=(pos-squall.xy+gust.xy*past)/max(.001,squall.z);
 return exp(-2.*dot(d,d));
}
float local_sea(vec2 p){
 if(gust.z<=0.){return 0.;}
 float trail=.45*envelope(p,0.)+.35*envelope(p,10.)+.2*envelope(p,32.);
 float v=0.;
 for(int i=0;i<5;i++){
  float a=gust.w+.36*sin(17.*float(i)),k=.49+.39*float(i);
  v+=cos(k*dot(p,vec2(cos(a),sin(a)))+phases[i])/(1.+float(i));
 }
 return gust.z*v*trail;
}
float packet(vec2 p){
 float result=local_sea(p);
 for(int i=0;i<events;i++){
  vec4 a=event_a[i],b=event_b[i];
  float age=a.z;
  if(age>=0.){
   float d=length(p-a.xy),q=(d-b.z*age)/a.w;
   result+=b.x*sin(min(age*8.,1.)*1.5707963)*exp(-q*q-age/b.w)*cos(6.2831853*(d-2.*b.z*age)/b.y)/sqrt(1.+d/a.w);
  }
 }
 return result;
}
vec4 exact_bilinear(vec2 uv,int c){
 int size=textureSize(disp_map,0).x;
 vec2 grid=fract(uv)*float(size)-.5, f=fract(grid);
 ivec2 j=ivec2(floor(grid));
 vec4 a=texelFetch(disp_map,ivec3(j&ivec2(size-1),c),0);
 vec4 b=texelFetch(disp_map,ivec3((j+ivec2(1,0))&ivec2(size-1),c),0);
 vec4 d=texelFetch(disp_map,ivec3((j+ivec2(0,1))&ivec2(size-1),c),0);
 vec4 e=texelFetch(disp_map,ivec3((j+ivec2(1))&ivec2(size-1),c),0);
 return mix(mix(a,b,f.x),mix(d,e,f.x),f.y);
}
vec4 spline(vec2 uv){
 float grid_size=float(textureSize(disp_map,0).x);
 vec2 pos=fract(uv)*grid_size-.5,f=fract(pos),g=1.-f;
 vec2 a=g*g*g/6.,b=(4.-6.*f*f+3.*f*f*f)/6.,c=(4.-6.*g*g+3.*g*g*g)/6.,d=f*f*f/6.;
 vec2 u=(floor(pos)-.5+b/(a+b))/grid_size,v=(floor(pos)+1.5+d/(c+d))/grid_size;
 return mix(mix(textureLod(disp_map,vec3(u,2.),0.),textureLod(disp_map,vec3(v.x,u.y,2.),0.),c.x+d.x),
 mix(textureLod(disp_map,vec3(u.x,v.y,2.),0.),textureLod(disp_map,vec3(v,2.),0.),c.x+d.x),c.y+d.y);
}
vec3 displacement(vec2 p,float pitch,bool precise_sample){
 vec3 d=vec3(0.);
 for(int i=0;i<layers;i++){
  float weight=1.-smoothstep(.014,.055,pitch/scales[i]);
  vec2 uv=p/scales[i]+shift[i];
  if(weight>0.){
   vec4 sample_d;
   if(precise_sample){
    if(i==2){sample_d=spline(uv);}else{sample_d=exact_bilinear(uv,i);}
   }else{sample_d=textureLod(disp_map,vec3(uv,float(i)),0.);}
   d+=sample_d.xyz*weight;
  }
 }
 return d;
}
float signed_water(vec3 p){
 vec2 q=p.xz;
 for(int i=0;i<6;i++){
  q+=.85*((p.xz-q)-displacement(q,0.,false).xz);
 }
 return p.y-displacement(q,0.,true).y-packet(p.xz);
}
vec3 sea_light(vec3 ray,float depth){
 float mu=clamp(dot(ray,sun),-1.,1.);
 float forward=.36/pow(max(.04,1.64-1.6*mu),1.5);
 vec3 extinction=absorption+scattering;
 return (.28+.09*forward)*scattering/extinction*exp(-extinction*max(depth,0.)*.75);
}
vec3 sky_light(vec3 ray){
 float mu=max(dot(sun,ray),0.);
 return mix(vec3(.7,.83,.94),vec3(.095,.28,.56),pow(max(ray.y,0.),.45))+vec3(1.,.85,.65)*pow(mu,160.)*.24;
}

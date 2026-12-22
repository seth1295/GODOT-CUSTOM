#pragma once
#include "core/string/ustring.h"

namespace {
static const char CLOUD_VOLUME[] = R"ATM09(uniform vec3 sun_dir = vec3(0.0,0.7,0.7);
uniform vec3 moon_dir = vec3(0.0,0.7,-0.7);
uniform float moon_fraction = 0.5;
uniform vec3 eye_world = vec3(0.0,100.0,0.0);
uniform float aerosol = 1.0;
uniform float weather_time = 0.0;
uniform vec2 wind = vec2(5.0,3.0);
uniform vec2 wind_offset = vec2(0.0);
uniform float storm = 0.2;
uniform float lightning_flash = 0.0;
uniform int quality = 1;
uniform sampler2D weather_map : filter_linear, repeat_disable;
const float R = 6360000.0;
const float TOP = 6460000.0;
const vec3 BR = vec3(5.8e-6,13.5e-6,33.1e-6);
const vec3 BM = vec3(3.0e-6);
const vec3 BO = vec3(0.65e-6,1.88e-6,0.085e-6);
const float PI_ = 3.14159265;
vec2 roots(vec3 p,vec3 d,float r){
	float b=dot(p,d); float c=dot(p,p)-r*r;
	float h=b*b-c;
	if(h<0.0){return vec2(-1.0);}
	h=sqrt(h);
	return vec2(-b-h,-b+h);
}
float phase_hg(float u,float g){return (1.0-g*g)/(4.0*PI_*pow(max(0.001,1.0+g*g-2.0*g*u),1.5));}
float hash3(vec3 p){p=fract(p*0.1031);p+=dot(p,p.yzx+33.33);return fract((p.x+p.y)*p.z);}
float noise3(vec3 p){
	vec3 i=floor(p), f=fract(p); f=f*f*(3.0-2.0*f);
	return mix(mix(mix(hash3(i),hash3(i+vec3(1,0,0)),f.x),mix(hash3(i+vec3(0,1,0)),hash3(i+vec3(1,1,0)),f.x),f.y),
	mix(mix(hash3(i+vec3(0,0,1)),hash3(i+vec3(1,0,1)),f.x),mix(hash3(i+vec3(0,1,1)),hash3(i+vec3(1,1,1)),f.x),f.y),f.z);
}
float density_cloud(vec3 p,float low,float high,float layer){
	float h=length(p)-R;
	float profile=smoothstep(low,low+(high-low)*0.20,h)*(1.0-smoothstep(low+(high-low)*0.65,high,h));
	if(profile<0.001){return 0.0;}
	vec3 local=vec3(p.x,h,p.z);
	float cov=texture(weather_map,clamp(local.xz/32000.0+0.5,vec2(0.0),vec2(1.0))).r;
	vec3 q=(local-vec3(wind_offset.x,0.0,wind_offset.y))*vec3(0.0011,0.0010,0.0011);
	if(layer>0.5){q*=vec3(0.32,2.2,0.32);cov*=0.57;}
	float macro=noise3(vec3(q.x*0.27,17.0,q.z*0.27));
	float threshold=mix(0.84,0.17,cov);
	float patch=smoothstep(threshold,threshold+0.18,macro);
	if(patch<0.001){return 0.0;}
	float n=noise3(q)*0.66+noise3(q*2.8)*0.24+noise3(q*6.2)*0.10;
	float body=smoothstep(0.34,0.72,n+0.11*patch);
	float range_fade=1.0-smoothstep(32000.0,65000.0,length(local.xz-eye_world.xz));
	return max(0.0,body-0.23)*patch*profile*mix(2.6,0.52,layer)*range_fade;
}
vec4 clouds(vec3 p,vec3 d,float low,float high,float layer,float clip_dist){
	vec2 a=roots(p,d,R+low), b=roots(p,d,R+high);
	float h=length(p)-R;
	float begin=max(0.0,b.x), end=b.y;
	if(h<low){begin=max(0.0,a.y);}
	else if(h>=low && a.x>0.0){end=min(end,a.x);}
	float floor_hit=roots(p,d,R).x;
	if(floor_hit>0.0){end=min(end,floor_hit);}
	end=min(min(end,begin+42000.0),clip_dist);
	if(end<=begin){return vec4(0.0);}
	int minimum=quality==0?24:(quality==1?38:52);
	float target_step=quality==0?750.0:(quality==1?500.0:330.0);
	int cap=quality==0?56:(quality==1?80:112);
	int steps=clamp(int(ceil((end-begin)/target_step)),minimum,cap);
	float jitter=mix(0.22,0.78,hash3(floor(d*2039.0)));
	float ds=0.0;
	float tr=1.0;vec3 col=vec3(0.0);
	for(int i=0;i<112;i++){
		if(i>=steps||tr<0.012){break;}
		float f0=float(i)/float(steps); float f1=float(i+1)/float(steps);
		float t0=begin+(end-begin)*f0*(0.65+0.35*f0);
		float t1=begin+(end-begin)*f1*(0.65+0.35*f1); ds=t1-t0;
		vec3 q=p+d*mix(t0,t1,jitter);
		float den=density_cloud(q,low,high,layer);
		if(den<0.001){continue;}
		float shadow=0.0;
		for(int j=0;j<3;j++){shadow+=density_cloud(q+sun_dir*(float(j)+1.0)*350.0,low,high,layer);}
		float direct=exp(-shadow*1.8)*smoothstep(-0.08,0.12,sun_dir.y)*mix(1.0,0.28,storm);
		float a0=1.0-exp(-den*ds*0.002);
		vec3 tint=mix(vec3(1.0,0.39,0.13),vec3(1.0,0.97,0.91),smoothstep(0.0,0.42,sun_dir.y));
		vec3 amb=mix(vec3(0.015,0.023,0.045),mix(vec3(0.27,0.34,0.43),vec3(0.055,0.075,0.105),smoothstep(0.62,1.0,storm)),smoothstep(-0.15,0.32,sun_dir.y));
		col+=tr*a0*(amb+tint*direct*(0.65+1.6*phase_hg(dot(d,sun_dir),0.58))+vec3(0.6,0.72,1.0)*lightning_flash);
		tr*=1.0-a0;
	}
	return vec4(col,1.0-tr);
}

vec4 cloud_stack(vec3 p,vec3 d,float clip_dist){
	vec4 upper=clouds(p,d,7000.0,7800.0,1.0,clip_dist);
	vec4 lower=clouds(p,d,mix(1100.0,700.0,storm),mix(2050.0,5600.0,storm),0.0,clip_dist);
	float a=1.0-(1.0-upper.a)*(1.0-lower.a);
	vec3 col=lower.rgb+upper.rgb*(1.0-lower.a);
	if(length(p)-R>7000.0&&d.y<0.0){col=upper.rgb+lower.rgb*(1.0-upper.a);}
	return vec4(col,a);
}
)ATM09";
String atmosphere_shader_source(int pass) {
    switch (pass) {
        case 0: return String::utf8(R"ATM09(shader_type sky;
render_mode use_half_res_pass;
)ATM09") + String::utf8(CLOUD_VOLUME) + String::utf8(R"ATM09(
vec3 densities(float h){
	return vec3(exp(-max(h,0.0)/8000.0),exp(-max(h,0.0)/1200.0),max(0.0,1.0-abs(h-25000.0)/15000.0));
}
vec3 extinction(vec3 o){return BR*o.x+BM*o.y*1.25*aerosol+BO*o.z;}
vec3 atmosphere(vec3 p,vec3 d,vec3 s){
	float end=roots(p,d,TOP).y;
	vec2 ground=roots(p,d,R);
	if(ground.x>0.0){end=min(end,ground.x);}
	if(end<=0.0){return vec3(0.0);}
	int steps=quality==0?10:(quality==1?16:24);
	float ds=0.0;
	vec3 depth=vec3(0.0); vec3 sum=vec3(0.0);
	float u=dot(d,s); float pr=3.0*(1.0+u*u)/(16.0*PI_);
	float pm=phase_hg(u,0.76);
	for(int i=0;i<24;i++){
		if(i>=steps){break;}
		float f0=float(i)/float(steps); float f1=float(i+1)/float(steps);
		float t0=end*f0*f0; float t1=end*f1*f1; ds=t1-t0;
		vec3 q=p+d*(t0+t1)*0.5;
		vec3 den=densities(length(q)-R);
		vec3 middle=depth+den*ds*0.5; depth+=den*ds;
		float l=roots(q,s,TOP).y;
		vec2 occult=roots(q,s,R);
		if(occult.x>0.0||l<=0.0){continue;}
		vec3 sd=vec3(0.0);
		for(int j=0;j<6;j++){
			float a0=float(j)/6.0; float a1=float(j+1)/6.0;
			float t0=l*a0*a0; float t1=l*a1*a1;
			vec3 a=q+s*(t0+t1)*0.5;
			sd+=densities(length(a)-R)*(t1-t0);
		}
		sum+=exp(-extinction(middle+sd))*(BR*den.x*pr+BM*den.y*pm*aerosol)*ds;
	}
	return sum*18.0;
}
void sky(){
	vec3 d=normalize(EYEDIR);
	vec3 p=vec3(eye_world.x,R+max(eye_world.y,2.0),eye_world.z);
	if(AT_HALF_RES_PASS){
		vec3 c=atmosphere(p,d,sun_dir);
		float night=1.0-smoothstep(-0.19,-0.035,sun_dir.y);
		c+=night*vec3(0.004,0.007,0.015);
		vec4 cloud=cloud_stack(p,d,1e8);
		c=c*(1.0-cloud.a)+cloud.rgb;
		COLOR=c;
		ALPHA=1.0-cloud.a;
	}else{
		vec3 c=HALF_RES_COLOR.rgb;
		float tr=HALF_RES_COLOR.a;
		float sun_disk=smoothstep(0.999985,0.999989,dot(d,sun_dir));
		vec3 tint=mix(vec3(1.0,0.22,0.04),vec3(1.0,0.96,0.87),smoothstep(0.0,0.45,sun_dir.y));
		c+=tint*sun_disk*tr*12.0*smoothstep(-0.01,0.01,sun_dir.y);
		float night=1.0-smoothstep(-0.19,-0.035,sun_dir.y);
		float stars=pow(hash3(floor(d*1050.0)),310.0);
		c+=vec3(stars*night*tr*0.6*smoothstep(0.0,0.1,d.y));
		float moon=smoothstep(0.999985,0.999989,dot(d,moon_dir));
		vec3 offset=(d-moon_dir*dot(d,moon_dir))/0.00465;
		vec3 normal_m=normalize(offset-moon_dir*sqrt(max(0.0,1.0-dot(offset,offset))));
		float illuminated=smoothstep(-0.025,0.035,dot(normal_m,sun_dir));
		c+=vec3(0.55,0.62,0.72)*moon*(0.015+illuminated)*tr*smoothstep(-0.01,0.01,moon_dir.y);
		COLOR=c;
	}
}
)ATM09");
        case 1: return String::utf8(R"ATM09(shader_type spatial;
render_mode unshaded, cull_disabled, depth_test_disabled, depth_draw_never, fog_disabled, shadows_disabled;
uniform sampler2D scene_depth : hint_depth_texture, repeat_disable, filter_nearest;
)ATM09") + String::utf8(CLOUD_VOLUME) + String::utf8(R"ATM09(
void vertex(){
	POSITION=vec4(VERTEX.xy,1.0,1.0);
}
void fragment(){
	float depth=texture(scene_depth,SCREEN_UV).r;
	if(depth<=0.0000001){discard;}
	vec4 view=INV_PROJECTION_MATRIX*vec4(SCREEN_UV*2.0-1.0,depth,1.0);
	view.xyz/=view.w;
	vec3 world=(INV_VIEW_MATRIX*vec4(view.xyz,1.0)).xyz;
	vec3 ray=world-eye_world;
	float distance_to_geometry=length(ray);
	if(max(world.y,eye_world.y)<mix(1100.0,700.0,storm)-5.0){discard;}
	vec3 p=vec3(eye_world.x,R+max(eye_world.y,2.0),eye_world.z);
	vec4 cloud=cloud_stack(p,normalize(ray),distance_to_geometry);
	if(cloud.a<0.001){discard;}
	ALBEDO=cloud.rgb/max(cloud.a,0.001);
	ALPHA=cloud.a;
}
)ATM09");
        case 2: return String::utf8(R"ATM09(shader_type spatial;
render_mode diffuse_burley, cull_disabled;
uniform sampler2D weather_map : filter_linear, repeat_disable;
uniform vec3 sun_dir = vec3(0.0,1.0,0.0);
varying vec3 world_pos;
void vertex(){
	world_pos=(MODEL_MATRIX*vec4(VERTEX,1.0)).xyz;
}
void fragment(){
	vec2 projected=world_pos.xz+sun_dir.xz*max(0.0,1500.0-world_pos.y)/max(sun_dir.y,0.10);
	float c=texture(weather_map,clamp(projected/32000.0+0.5,vec2(0.0),vec2(1.0))).r;
	float shade=mix(1.0,0.40,smoothstep(0.35,0.90,c)*smoothstep(0.0,0.10,sun_dir.y));
	ALBEDO=COLOR.rgb*shade;
	ROUGHNESS=1.0;
}
)ATM09");
        default: return String();
    }
}
} // namespace

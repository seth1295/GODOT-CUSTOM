shader_type sky;
uniform sampler2D radiance_tex : filter_linear_mipmap, repeat_enable;
uniform vec3 sun_dir=vec3(.55428135,.74180053,.37749723);
void sky(){
 vec3 r=normalize(EYEDIR);
 vec2 uv=vec2(atan(r.z,r.x)/TAU+.5,acos(clamp(r.y,-1.,1.))/PI);
 vec3 env=textureLod(radiance_tex,uv,.35).rgb;
 float disc=smoothstep(.999965,.99999,dot(r,sun_dir));
 COLOR=env+vec3(40.,39.,36.)*disc;
}

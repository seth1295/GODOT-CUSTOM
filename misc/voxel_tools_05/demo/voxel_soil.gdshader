shader_type spatial;
render_mode cull_back;
uniform int u_transition_mask = 0;
uniform sampler2D soil_albedo : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D soil_normal : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D soil_roughness : filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D soil_ao : filter_linear_mipmap_anisotropic, repeat_enable;
uniform float repeat_m = 2.0;
varying vec3 world_pos;
varying vec3 world_normal;
// Transvoxel secondary positions and transition masks, per upstream shader API.
void vertex() {
	int packed = floatBitsToInt(CUSTOM0.w);
	int cells = packed & 63;
	int vertices = (packed >> 8) & 63;
	int transition = (packed >> 16) & 255;
	bool shift = ((u_transition_mask & cells) != 0) && ((vertices & ~u_transition_mask) == 0);
	VERTEX = mix(VERTEX,CUSTOM0.xyz,float(shift));
	VERTEX *= float(transition == 0 || (transition & u_transition_mask) != 0);
	world_pos = (MODEL_MATRIX * vec4(VERTEX,1.0)).xyz;
	world_normal = normalize(MODEL_NORMAL_MATRIX * NORMAL);
}
void fragment() {
	vec3 n = normalize(world_normal);
	vec3 weights = pow(abs(n),vec3(4.0));
	weights /= max(dot(weights,vec3(1.0)),0.00001);
	vec3 s = vec3(n.x < 0.0 ? -1.0 : 1.0,n.y < 0.0 ? -1.0 : 1.0,n.z < 0.0 ? -1.0 : 1.0);
	vec3 p = world_pos / repeat_m;
	vec2 ux = vec2(-s.x*p.z,p.y);
	vec2 uy = vec2(p.x,-s.y*p.z);
	vec2 uz = vec2(s.z*p.x,p.y);
	ALBEDO = texture(soil_albedo,ux).rgb*weights.x+texture(soil_albedo,uy).rgb*weights.y+texture(soil_albedo,uz).rgb*weights.z;
	ROUGHNESS = dot(vec3(texture(soil_roughness,ux).r,texture(soil_roughness,uy).r,texture(soil_roughness,uz).r),weights);
	AO = dot(vec3(texture(soil_ao,ux).r,texture(soil_ao,uy).r,texture(soil_ao,uz).r),weights);
	AO_LIGHT_AFFECT = 0.2;
	vec3 nx=texture(soil_normal,ux).xyz*2.0-1.0;
	vec3 ny=texture(soil_normal,uy).xyz*2.0-1.0;
	vec3 nz=texture(soil_normal,uz).xyz*2.0-1.0;
	vec3 perturb=vec3(0.0,nx.y,-s.x*nx.x)*weights.x+vec3(ny.x,0.0,-s.y*ny.y)*weights.y+vec3(s.z*nz.x,nz.y,0.0)*weights.z;
	perturb -= n*dot(n,perturb);
	NORMAL = normalize(mat3(VIEW_MATRIX)*normalize(n+perturb*0.8));
	METALLIC=0.0;
}

shader_type spatial;
render_mode cull_back;
void fragment(){float steep=1.0-abs(dot(normalize(mat3(INV_VIEW_MATRIX)*NORMAL),vec3(0.,1.,0.)));ALBEDO=mix(vec3(.42,.29,.15),vec3(.23,.20,.16),clamp(steep,0.,1.));ROUGHNESS=.93;}

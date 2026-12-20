extends CompositorEffect
var native_view
var flux=RID()
var rd
var shader=RID()
var pipeline=RID()
var linear=RID()
var nearest=RID()
var data=RID()
var scratch=RID()
var last_size=Vector2i.ZERO
var ocean
var clock=0.
var layers=3
var last=-1.
var values=PackedFloat32Array()
var event_count=0
var steps=12
var air_limit=8.

func _init():
	effect_callback_type=EFFECT_CALLBACK_TYPE_POST_TRANSPARENT
	access_resolved_depth=true
	access_resolved_color=true
	RenderingServer.call_on_render_thread(_initialize)

func _initialize():
	rd=RenderingServer.get_rendering_device()
	if not rd:
		return
	var code=FileAccess.get_file_as_string("res://medium.compute")
	var shared=FileAccess.get_file_as_string("res://surface.gdshaderinc")
	var src=RDShaderSource.new()
	src.source_compute=code.replace("// SURFACE_INCLUDE",shared.substr(shared.find("float envelope(")))
	if ClassDB.class_exists("MinamoOptics"):
		native_view=ClassDB.instantiate("MinamoOptics")
		if not native_view.initialize(src.source_compute):
			push_error("Native optics initialisation failed")
		return
	var spv=rd.shader_compile_spirv_from_source(src)
	if spv.compile_error_compute:
		printerr(spv.compile_error_compute)
		return
	shader=rd.shader_create_from_spirv(spv,"Minamo medium")
	pipeline=rd.compute_pipeline_create(shader)
	var sampler=RDSamplerState.new()
	nearest=rd.sampler_create(sampler)
	sampler.mag_filter=RenderingDevice.SAMPLER_FILTER_LINEAR
	sampler.min_filter=RenderingDevice.SAMPLER_FILTER_LINEAR
	sampler.repeat_u=RenderingDevice.SAMPLER_REPEAT_MODE_REPEAT
	sampler.repeat_v=RenderingDevice.SAMPLER_REPEAT_MODE_REPEAT
	linear=rd.sampler_create(sampler)
	data=rd.storage_buffer_create(752)
	flux=rd.storage_buffer_create(512*512*12)

func update_view(t,cam,fov,znear,packets,state,sigma_a,sigma_s):
	clock=t
	event_count=packets.size()
	var half_y=tan(deg_to_rad(fov*.5))
	values=PackedFloat32Array()
	for v in [cam.origin,cam.basis.x,cam.basis.y,-cam.basis.z,Vector3(0.,half_y,znear),Vector3(t,0.,0.),Vector3(.55428135,.74180053,.37749723),sigma_a,sigma_s]:
		values.append_array(PackedFloat32Array([v.x,v.y,v.z,0.]))
	values[19]=air_limit
	values.resize(188)
	for i in event_count:
		for j in 2:
			for k in 4:
				values[36+j*64+i*4+k]=packets[i][j][k]
	for i in 4:
		values[164+i*2]=state.shift[i].x
		values[165+i*2]=state.shift[i].y

	for i in 4:
		values[172+i]=state.squall[i]
		values[176+i]=state.gust[i]
	for i in 5:
		values[180+i]=state.phases[i]

func uniform_rd(i,type,rids):
	var u=RDUniform.new()
	u.binding=i
	u.uniform_type=type
	for rid in rids:
		u.add_id(rid)
	return u

func _render_callback(_type,render_data):
	if (not native_view and not pipeline.is_valid()) or values.is_empty() or not ocean:
		return
	var buffers=render_data.get_render_scene_buffers()
	var size=buffers.get_internal_size()
	if size.x<=0 or size.y<=0:
		return
	if native_view:
		values[16]=values[17]*size.x/size.y
		values[21]=-1. if size!=last_size or last<0. or last>clock else clock-last
		last=clock
		last_size=size
		native_view.process_view([buffers.get_color_layer(0),buffers.get_depth_layer(0),ocean.gpu_texture(0),ocean.gpu_texture(1)],size,values,layers,event_count,steps)
		return
	if size!=last_size:
		if scratch.is_valid():
			rd.free_rid(scratch)
		var fmt=RDTextureFormat.new()
		fmt.width=size.x
		fmt.height=size.y
		fmt.format=RenderingDevice.DATA_FORMAT_R16G16B16A16_SFLOAT
		fmt.usage_bits=RenderingDevice.TEXTURE_USAGE_STORAGE_BIT
		scratch=rd.texture_create(fmt,RDTextureView.new())
		last_size=size
		last=-1.
	values[16]=values[17]*size.x/size.y
	values[21]=-1. if last<0. or last>clock else clock-last
	last=clock
	rd.buffer_update(data,0,752,values.to_byte_array())
	var img=RenderingDevice.UNIFORM_TYPE_IMAGE
	var tex=RenderingDevice.UNIFORM_TYPE_SAMPLER_WITH_TEXTURE
	var uniforms=[uniform_rd(0,img,[buffers.get_color_layer(0)]),uniform_rd(1,tex,[nearest,buffers.get_depth_layer(0)]),uniform_rd(2,tex,[linear,ocean.gpu_texture(0)]),uniform_rd(3,tex,[linear,ocean.gpu_texture(1)]),uniform_rd(4,img,[scratch]),uniform_rd(5,RenderingDevice.UNIFORM_TYPE_STORAGE_BUFFER,[data]),uniform_rd(6,RenderingDevice.UNIFORM_TYPE_STORAGE_BUFFER,[flux])]
	var set_rid=UniformSetCacheRD.get_cache(shader,0,uniforms)
	var cmd=rd.compute_list_begin()
	rd.compute_list_bind_compute_pipeline(cmd,pipeline)
	rd.compute_list_bind_uniform_set(cmd,set_rid,0)
	var start=-2 if values[1]<values[19] and steps>0 else 0
	for i in range(start,2):
		if i!=start:
			rd.compute_list_add_barrier(cmd)
		rd.compute_list_set_push_constant(cmd,PackedInt32Array([i,layers,event_count,steps]).to_byte_array(),16)
		if i<0:
			var count=64 if i==-2 else 128
			rd.compute_list_dispatch(cmd,count,count,1)
		else:
			rd.compute_list_dispatch(cmd,(size.x+7)/8,(size.y+7)/8,1)
	rd.compute_list_end()

func release():
	if native_view:
		native_view.release()
		return
	if rd:
		for rid in [pipeline,shader,linear,nearest,data,scratch,flux]:
			if rid.is_valid():
				rd.free_rid(rid)
		pipeline=RID()

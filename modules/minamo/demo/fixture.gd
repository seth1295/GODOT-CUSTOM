extends RefCounted
var rd
var ids=[]
var bindings
var shader
var pipe
# Godot RD integration test for the native compute shader using reference H0.
func gpu_init():
	rd = RenderingServer.get_rendering_device()
	if rd == null:
		return false
	var src = RDShaderSource.new()
	src.source_compute = FileAccess.get_file_as_string(ProjectSettings.globalize_path("res://")+"../fft.glsl.inc").get_slice('R"SEA(',1).get_slice(')SEA"',0)
	var spv = rd.shader_compile_spirv_from_source(src)
	if spv.compile_error_compute:
		printerr(spv.compile_error_compute)
		return false
	shader = rd.shader_create_from_spirv(spv)
	pipe = rd.compute_pipeline_create(shader)
	var ref = FileAccess.get_file_as_bytes(ProjectSettings.globalize_path("res://")+"../../../../ref.bin")
	
	var uniforms = []
	for i in 7:
		var u = RDUniform.new()
		u.binding = i
		var rid
		if i<4:
			u.uniform_type = RenderingDevice.UNIFORM_TYPE_STORAGE_BUFFER
			rid = rd.storage_buffer_create(196608*[16,16,32,4][i],ref if i<2 else PackedByteArray())
		else:
			u.uniform_type = RenderingDevice.UNIFORM_TYPE_IMAGE
			var fmt = RDTextureFormat.new()
			fmt.width=256
			fmt.height=256
			fmt.texture_type=RenderingDevice.TEXTURE_TYPE_2D_ARRAY
			fmt.array_layers=3
			fmt.format=RenderingDevice.DATA_FORMAT_R32G32B32A32_SFLOAT if i==4 else RenderingDevice.DATA_FORMAT_R16G16B16A16_SFLOAT
			fmt.usage_bits=RenderingDevice.TEXTURE_USAGE_STORAGE_BIT | RenderingDevice.TEXTURE_USAGE_CAN_COPY_FROM_BIT | RenderingDevice.TEXTURE_USAGE_SAMPLING_BIT
			rid=rd.texture_create(fmt,RDTextureView.new())
		u.add_id(rid)
		ids.append(rid)
		uniforms.append(u)
	bindings=rd.uniform_set_create(uniforms,shader,0)
	return bindings.is_valid()

func gpu_step(t):
	var cmd=rd.compute_list_begin()
	rd.compute_list_bind_compute_pipeline(cmd,pipe)
	rd.compute_list_bind_uniform_set(cmd,bindings,0)
	for i in 4:
		if i>0:
			rd.compute_list_add_barrier(cmd)
		var p=PackedFloat32Array([0,t,0,-1,250,37,7.3,1861,.75,0,.6,1.6]).to_byte_array()
		p.encode_s32(0,i)
		rd.compute_list_set_push_constant(cmd,p,48)
		rd.compute_list_dispatch(cmd,256,3,4 if i==1 or i==2 else 1)
	rd.compute_list_end()

func gpu_texture(i):
	return ids[4+i]

func gpu_release():
	for rid in [bindings,pipe,shader]+ids:
		rd.free_rid(rid)

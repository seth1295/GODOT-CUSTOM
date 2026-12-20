extends SceneTree
# Godot RD integration test for the native compute shader using reference H0.
func _initialize():
	var rd = RenderingServer.create_local_rendering_device()
	if rd == null:
		quit(2)
		return
	var src = RDShaderSource.new()
	src.source_compute = FileAccess.get_file_as_string(ProjectSettings.globalize_path("res://")+"../fft.glsl.inc").get_slice('R"SEA(',1).get_slice(')SEA"',0)
	var spv = rd.shader_compile_spirv_from_source(src)
	if spv.compile_error_compute:
		printerr(spv.compile_error_compute)
		quit(3)
		return
	var shader = rd.shader_create_from_spirv(spv)
	var pipe = rd.compute_pipeline_create(shader)
	var ref = FileAccess.get_file_as_bytes(ProjectSettings.globalize_path("res://")+"../../../../ref.bin")
	var ids = []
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
	var bindings=rd.uniform_set_create(uniforms,shader,0)
	var out=FileAccess.open(ProjectSettings.globalize_path("res://")+"../../../../parity.bin",FileAccess.WRITE)
	var error=0.
	for t in [0.,1.5,120.]:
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
		rd.submit()
		rd.sync()
		for layer in 3:
			var raw=rd.texture_get_data(ids[4],layer)
			out.store_buffer(raw)
			if layer==0 and t==0.:
				var data=raw.to_float32_array()
				var expected={0:-.0600602,3:.000649155,511:-.107091,2048:.335845,43999:-.431296}
				for i in expected:
					error=max(error,abs(expected[i]-data[i*4+1]))
	out.close()
	print("GPU max probe height error ",error)
	for rid in [bindings,pipe,shader]+ids:
		rd.free_rid(rid)
	rd.free()
	quit(0 if error<.00001 else 4)

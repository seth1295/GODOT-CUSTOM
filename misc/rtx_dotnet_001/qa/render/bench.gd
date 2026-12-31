extends SceneTree
# Same source and settings for both baseline and integration.
# A requested feature or a supported device is not proof of rendered RTX output.

var scene := Node3D.new()
var camera := Camera3D.new()
var environment := Environment.new()
var mode := "raster"
var workload := "static"
var out := ""
var warmup := 120
var frames := 300

func _initialize() -> void:
	run.call_deferred()

func fail(message: String) -> void:
	push_error("RTXQA: " + message)
	quit(2)

func mesh_at(mesh: Mesh, pos: Vector3, material: Material) -> void:
	var node := MeshInstance3D.new()
	node.mesh = mesh
	node.material_override = material
	node.position = pos
	scene.add_child(node)

func material_at(color: Color, metallic: float, roughness: float) -> StandardMaterial3D:
	var mat := StandardMaterial3D.new()
	mat.albedo_color = color
	mat.metallic = metallic
	mat.roughness = roughness
	return mat

func build_scene() -> void:
	root.add_child(scene)
	environment.background_mode = Environment.BG_COLOR
	environment.background_color = Color(0.16, 0.22, 0.34)
	environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	environment.ambient_light_color = Color(0.65, 0.76, 1.0)
	environment.ambient_light_energy = 0.45
	var world := WorldEnvironment.new()
	world.environment = environment
	scene.add_child(world)
	var floor_mesh := PlaneMesh.new()
	floor_mesh.size = Vector2(42, 42)
	mesh_at(floor_mesh, Vector3.ZERO, material_at(Color(0.24, 0.31, 0.20), 0.0, 0.84))
	var sphere := SphereMesh.new()
	sphere.radius = 0.68
	sphere.height = 1.36
	var cube := BoxMesh.new()
	cube.size = Vector3(1.25, 1.36, 1.25)
	var palette: Array[StandardMaterial3D] = [
		material_at(Color(0.83, 0.36, 0.12), 0.05, 0.72),
		material_at(Color(0.76, 0.79, 0.82), 1.0, 0.16),
		material_at(Color(0.1, 0.46, 0.68), 0.15, 0.28),
		material_at(Color(0.35, 0.47, 0.19), 0.0, 0.96)
	]
	for z in 8:
		for x in 12:
			var shape: Mesh = sphere if (x+z)%2 == 0 else cube
			mesh_at(shape, Vector3((x-5.5)*2.35, 0.68, (z-3.5)*2.35), palette[(x+3*z)%4])
	var wall := BoxMesh.new()
	wall.size = Vector3(30, 4, 0.35)
	mesh_at(wall, Vector3(0, 2, -10), palette[0])
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-46, -33, 0)
	sun.light_energy = 1.4
	sun.shadow_enabled = true
	scene.add_child(sun)
	var lamp := OmniLight3D.new()
	lamp.position = Vector3(-5, 4, 2)
	lamp.light_color = Color(1.0, 0.65, 0.35)
	lamp.light_energy = 6.0
	lamp.omni_range = 15
	lamp.shadow_enabled = true
	scene.add_child(lamp)
	scene.add_child(camera)
	camera.current = true
	camera.fov = 62
	pose(0)

func pose(frame: int) -> void:
	var angle := 0.6
	if workload == "orbit":
		angle += float(frame) * 0.0025
	camera.position = Vector3(25 * sin(angle), 13, 25 * cos(angle))
	camera.look_at(Vector3(0, 1, 0))

func run() -> void:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--mode="): mode = a.trim_prefix("--mode=")
		if a.begins_with("--workload="): workload = a.trim_prefix("--workload=")
		if a.begins_with("--out="): out = a.trim_prefix("--out=")
		if a.begins_with("--warmup="): warmup = int(a.trim_prefix("--warmup="))
		if a.begins_with("--frames="): frames = int(a.trim_prefix("--frames="))
	if mode not in ["raster", "rtx", "dlss", "rtx-dlss"] or workload not in ["static", "orbit"] or out.is_empty() or warmup < 1 or frames < 1:
		fail("invalid arguments")
		return
	if DisplayServer.get_name() == "headless":
		fail("headless is not a rendering benchmark")
		return
	Engine.max_fps = 0
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	build_scene()
	var has_pt := false
	for p in environment.get_property_list():
		if p.name == "pathtracing_enabled": has_pt = true
	var rd := RenderingServer.get_rendering_device()
	var rt_capable := rd != null and rd.has_feature(RenderingDevice.SUPPORTS_RAYTRACING_PIPELINE)
	var wants_rt := mode in ["rtx", "rtx-dlss"]
	var wants_dlss := mode in ["dlss", "rtx-dlss"]
	if wants_rt and (not has_pt or not rt_capable):
		fail("path tracing unavailable in this build/device")
		return
	if has_pt:
		environment.set("pathtracing_enabled", wants_rt)
		environment.set("pathtracing_samples_per_pixel", 1)
		environment.set("pathtracing_max_bounces", 3)
	if wants_dlss:
		if not ClassDB.class_has_integer_constant("Viewport", "SCALING_3D_MODE_DLSS"):
			fail("DLSS mode absent")
			return
		root.set("scaling_3d_mode", ClassDB.class_get_integer_constant("Viewport", "SCALING_3D_MODE_DLSS"))
		root.scaling_3d_scale = 0.667
		if mode == "rtx-dlss":
			environment.set("pathtracing_denoiser", 1)
	var rid := root.get_viewport_rid()
	RenderingServer.viewport_set_measure_render_time(rid, true)
	for i in warmup:
		pose(i)
		await process_frame
		await RenderingServer.frame_post_draw
	var samples := []
	var last := Time.get_ticks_usec()
	for i in frames:
		pose(i+warmup)
		await process_frame
		await RenderingServer.frame_post_draw
		var now := Time.get_ticks_usec()
		samples.append({
			"frame": i,
			"frame_ms": (now-last)/1000.0,
			"render_cpu_ms": RenderingServer.viewport_get_measured_render_time_cpu(rid),
			"setup_cpu_ms": RenderingServer.get_frame_setup_time_cpu(),
			"gpu_ms": RenderingServer.viewport_get_measured_render_time_gpu(rid),
			"engine_ram_bytes": OS.get_static_memory_usage(),
			"engine_video_bytes": RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_VIDEO_MEM_USED)
		})
		last = now
	var image := root.get_texture().get_image()
	if image == null or image.is_empty() or image.save_png(out.path_join("frame.png")) != OK:
		fail("capture failed")
		return
	var file := FileAccess.open(out.path_join("frames.json"), FileAccess.WRITE)
	if file == null:
		fail("failed to open output")
		return
	var timestamp_names := PackedStringArray()
	if rd != null:
		for i in rd.get_captured_timestamps_count():
			timestamp_names.append(rd.get_captured_timestamp_name(i))
	var result := {
		"engine": Engine.get_version_info(), "mode_requested": mode,
		"pathtracing_property": has_pt, "rt_pipeline_capability": rt_capable,
		"pathtracing_requested": has_pt and bool(environment.get("pathtracing_enabled")),
		"workload": workload, "warmup": warmup, "frames": frames,
		"scaling_mode": root.scaling_3d_mode, "scaling_scale": root.scaling_3d_scale,
		"renderer": RenderingServer.get_current_rendering_method(),
		"driver": RenderingServer.get_current_rendering_driver_name(),
		"adapter": RenderingServer.get_video_adapter_name(),
		"size": [image.get_width(), image.get_height()],
		"timestamp_names": timestamp_names,
		"samples": samples
	}
	file.store_string(JSON.stringify(result))
	file.close()
	print("RTXQA_RENDER_COMPLETE ", mode, " ", workload, " ", image.get_size())
	quit(0)

extends Node3D

const Island = preload("res://Island.gd")
@export var weather: AtmosphereWeather
var clock: AtmosphereClock
var sky_mat: ShaderMaterial
var depth_mat: ShaderMaterial
var depth_quad: MeshInstance3D
var env: Environment
var sun: DirectionalLight3D
var moon: DirectionalLight3D
var camera: Camera3D
var rain: GPUParticles3D
var rain_mat: ParticleProcessMaterial
var terrain_mat: ShaderMaterial
var water_mat: StandardMaterial3D
var weather_tex: ImageTexture
var map_tex: ImageTexture
var map_rect: TextureRect
var map_caption: Label
var hud: Label
var timeline: Label
var map_mode: int = 0
var ui: VBoxContainer
var diagnostic: bool = false
var time_rate: float = 120.0
var quality: int = 1
var update_clock: float = 0.0
var map_clock: float = 0.0
var benchmark: bool = false
var demo: String = ""
var demo_time: float=0.0
var demo_label: Label
var bench_case: int = 0
var bench_quality: int = 0
const BENCH_WARM_US: int = 5_000_000
const BENCH_SAMPLE_US: int = 20_000_000
var case_start_usec: int = 0
var prev_frame_usec: int = 0
var bench_times: PackedFloat64Array = []
var bench_seconds: float = 0.0
var bench_frames: int = 0
var bench_cpu: float = 0.0
var bench_gpu: float = 0.0
var bench_delta: float = 0.0
var bench_file: FileAccess
var bench_review: int=-1
var bench_review_time: float=0.0
var flash: float = 0.0
var base_light: float = 0.0
var next_flash: float = 7.0
var thunder: AudioStreamPlayer
var yaw: float = 0.0
var pitch: float = -0.07
var ground_mode: bool = false
var cases: Array[String] = ["clear","sunrise","sunset","night","sparse","dense","overcast","heavy_rain","fog","thunderstorm"]
var history: Array[String] = []

func _ready() -> void:
	if weather == null:
		weather = AtmosphereWeather.new()
	clock = AtmosphereClock.new()
	clock.weather = weather
	clock.time_scale = time_rate
	add_child(clock)
	weather.terrain = Island.height
	weather.coast_provider = Island.coast
	var world_env := WorldEnvironment.new()
	env = Environment.new()
	env.background_mode = Environment.BG_SKY
	env.tonemap_mode = Environment.TONE_MAPPER_FILMIC
	env.ambient_light_source = Environment.AMBIENT_SOURCE_SKY
	env.ambient_light_energy=0.55
	env.fog_enabled = true
	env.fog_sky_affect = 0.0
	env.fog_light_color = Color(0.65,0.73,0.82)
	var sky := Sky.new()
	sky.process_mode = Sky.PROCESS_MODE_REALTIME
	sky.radiance_size = Sky.RADIANCE_SIZE_256
	sky_mat = ShaderMaterial.new()
	sky_mat.shader = weather.make_shader(AtmosphereWeather.PASS_SKY)
	sky.sky_material = sky_mat
	env.sky = sky
	world_env.environment = env
	add_child(world_env)
	sun = DirectionalLight3D.new()
	sun.shadow_enabled = true
	sun.directional_shadow_max_distance = 3500.0
	add_child(sun)
	moon = DirectionalLight3D.new()
	add_child(moon)
	camera = Camera3D.new()
	camera.far = 80000.0
	camera.near = 0.4
	add_child(camera)
	camera.position = Vector3(0,560,6200)
	camera.rotation = Vector3(pitch,yaw,0)
	camera.current = true
	depth_quad=MeshInstance3D.new()
	var quad:=QuadMesh.new()
	quad.size=Vector2(2,2)
	depth_quad.mesh=quad
	depth_mat=ShaderMaterial.new()
	depth_mat.shader=weather.make_shader(AtmosphereWeather.PASS_CLOUD_DEPTH)
	depth_mat.render_priority=5
	depth_quad.material_override=depth_mat
	depth_quad.cast_shadow=GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	depth_quad.extra_cull_margin=100000.0
	camera.add_child(depth_quad)
	make_terrain()
	make_rain()
	make_ui()
	weather_tex = ImageTexture.create_from_image(Image.create(64,64,false,Image.FORMAT_RGBA8))
	sky_mat.set_shader_parameter("weather_map",weather_tex)
	terrain_mat.set_shader_parameter("weather_map",weather_tex)
	depth_mat.set_shader_parameter("weather_map",weather_tex)
	map_tex = ImageTexture.create_from_image(Image.create(96,96,false,Image.FORMAT_RGBA8))
	map_rect.texture = map_tex
	RenderingServer.viewport_set_measure_render_time(get_viewport().get_viewport_rid(),true)
	benchmark = "--benchmark" in OS.get_cmdline_user_args()
	if "--lighting-demo" in OS.get_cmdline_user_args():
		demo="lighting"
	if "--weather-demo" in OS.get_cmdline_user_args():
		demo="weather"
	clock.set_physics_process_internal(not benchmark and demo.is_empty())
	if "--smoke09" in OS.get_cmdline_user_args():
		call_deferred("_smoke09")
	if benchmark:
		DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path("user://Review"))
		bench_file = FileAccess.open("user://Review/benchmark_native.csv",FileAccess.WRITE)
		bench_file.store_line("case,quality,resolution,frames,mean_frame_interval_ms,mean_viewport_cpu_ms,mean_viewport_gpu_ms,video_mem_bytes,static_engine_mem_bytes,p50_frame_ms,p95_frame_ms,p99_frame_ms")
		ui.hide()
		set_case(0,0)
	elif not demo.is_empty():
		DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path("user://Review"))
		ui.hide()
		demo_label=Label.new()
		demo_label.position=Vector2(22,20)
		demo_label.add_theme_font_size_override("font_size",20)
		ui.get_parent().add_child(demo_label)
		quality=2
		weather.severity=0.08
		weather.target_severity=0.08
		set_hour(5.0 if demo=="lighting" else 13.0)
		camera.position=Vector3(0,520,6200)
	else:
		weather.utc = 1797912000.0
		Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
	refresh_map()
	refresh_weather()

func make_terrain() -> void:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var n: int = 220
	var span: float = 18000.0
	for j in range(n):
		for i in range(n):
			var x: float = (float(i)/n-0.5)*span
			var z: float = (float(j)/n-0.5)*span
			var d: float = span/n
			var pts: Array[Vector2] = [Vector2(x,z),Vector2(x+d,z),Vector2(x,z+d),Vector2(x+d,z),Vector2(x+d,z+d),Vector2(x,z+d)]
			for point in pts:
				var h: float = Island.height(point.x,point.y)
				var col: Color = Color(0.24,0.19,0.12).lerp(Color(0.035,0.095,0.045),smoothstep(0.0,65.0,h))
				col = col.lerp(Color(0.14,0.15,0.14),smoothstep(350.0,1050.0,h))
				var normal := Vector3(Island.height(point.x-5.0,point.y)-Island.height(point.x+5.0,point.y),10.0,Island.height(point.x,point.y-5.0)-Island.height(point.x,point.y+5.0)).normalized()
				st.set_normal(normal)
				st.set_color(col)
				st.add_vertex(Vector3(point.x,h,point.y))
	var land := MeshInstance3D.new()
	land.mesh = st.commit()
	terrain_mat = ShaderMaterial.new()
	terrain_mat.shader = weather.make_shader(AtmosphereWeather.PASS_TERRAIN)
	land.material_override = terrain_mat
	add_child(land)
	var sea := MeshInstance3D.new()
	var plane := PlaneMesh.new()
	plane.size = Vector2(100000,100000)
	sea.mesh = plane
	water_mat = StandardMaterial3D.new()
	water_mat.albedo_color = Color(0.035,0.115,0.17)
	water_mat.roughness = 0.29
	water_mat.metallic = 0.18
	sea.material_override = water_mat
	sea.position.y = -0.5
	add_child(sea)

func make_rain() -> void:
	rain = GPUParticles3D.new()
	rain.amount = 12000
	rain.lifetime = 1.6
	rain.local_coords = false
	rain.visibility_aabb = AABB(Vector3(-40,-80,-40),Vector3(80,120,80))
	rain_mat = ParticleProcessMaterial.new()
	rain_mat.emission_shape = ParticleProcessMaterial.EMISSION_SHAPE_BOX
	rain_mat.emission_box_extents = Vector3(22,6,22)
	rain_mat.direction = Vector3(0,-1,0)
	rain_mat.spread = 4.0
	rain_mat.particle_flag_align_y = true
	rain_mat.initial_velocity_min = 18.0
	rain_mat.initial_velocity_max = 24.0
	rain_mat.gravity = Vector3(0,-9.8,0)
	rain.process_material = rain_mat
	var mesh := BoxMesh.new()
	mesh.size = Vector3(0.004,0.38,0.004)
	var m := StandardMaterial3D.new()
	m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	m.albedo_color = Color(0.55,0.67,0.78,0.20)
	mesh.material = m
	rain.draw_pass_1 = mesh
	add_child(rain)
	rain.emitting = false
	thunder = AudioStreamPlayer.new()
	var wave := AudioStreamWAV.new()
	wave.format = AudioStreamWAV.FORMAT_16_BITS
	wave.mix_rate = 22050
	var data := PackedByteArray()
	data.resize(22050*4*2)
	var rng := RandomNumberGenerator.new()
	rng.seed = 413
	var low: float = 0.0
	for i in range(22050*4):
		var t: float = float(i)/22050.0
		low = lerpf(low,rng.randf_range(-1.0,1.0),0.035)
		var v: int = int(clampf((low*2.0+0.13*sin(t*TAU*37.0))*exp(-t*1.3)*minf(1.0,t*12.0),-1,1)*28000.0)
		data.encode_s16(i*2,v)
	wave.data = data
	thunder.stream = wave
	thunder.volume_db = -14
	add_child(thunder)

func slider(parent: VBoxContainer,title: String,lo: float,hi: float,value: float,callback: Callable,step: float=0.01) -> void:
	var label := Label.new()
	label.text = title
	parent.add_child(label)
	var s := HSlider.new()
	s.min_value = lo
	s.max_value = hi
	s.step = step
	s.value = value
	s.value_changed.connect(callback)
	parent.add_child(s)

func make_ui() -> void:
	var canvas := CanvasLayer.new()
	add_child(canvas)
	ui = VBoxContainer.new()
	ui.position = Vector2(12,12)
	ui.custom_minimum_size = Vector2(345,0)
	canvas.add_child(ui)
	hud = Label.new()
	ui.add_child(hud)
	var controls := Label.new()
	controls.text = "WASD / Q E fly | Shift fast | Tab mouse | G ground | M maps | F1-F3 quality"
	controls.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	controls.custom_minimum_size.x = 345
	ui.add_child(controls)
	slider(ui,"Weather severity",0,1,weather.severity,func(v: float): weather.target_severity=v)
	slider(ui,"Local solar hour",0,24,12,func(v: float): set_hour(v),0.1)
	slider(ui,"UTC time acceleration",0,1800,time_rate,func(v: float): clock.time_scale=v,1)
	slider(ui,"Latitude",-89,89,weather.latitude,func(v: float): weather.latitude=v,0.1)
	slider(ui,"Longitude",-180,180,weather.longitude,func(v: float): weather.longitude=v,0.1)
	slider(ui,"Day of year",1,365,355,func(v: float): weather.utc=1798761600.0+(-365.0+v-1.0)*86400.0+fposmod(weather.utc,86400.0),1)
	slider(ui,"Fog bias",0,1,0,func(v: float): weather.fog_bias=v)
	var climate := CheckButton.new()
	climate.text="Tropical climate"
	climate.button_pressed=true
	climate.toggled.connect(func(v: bool): weather.tropical=v)
	ui.add_child(climate)
	var mode := OptionButton.new()
	for name in ["Temperature","Humidity","Rainfall","Cloud coverage","Pressure","Wind speed","Visibility"]:
		mode.add_item(name)
	mode.item_selected.connect(func(v: int): map_mode=v; refresh_map())
	ui.add_child(mode)
	map_rect = TextureRect.new()
	map_rect.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	map_rect.stretch_mode = TextureRect.STRETCH_SCALE
	canvas.add_child(map_rect)
	map_rect.set_anchors_and_offsets_preset(Control.PRESET_TOP_RIGHT)
	map_rect.offset_left=-420
	map_rect.offset_right=-20
	map_rect.offset_top=85
	map_rect.offset_bottom=485
	map_caption=Label.new()
	canvas.add_child(map_caption)
	map_caption.set_anchors_and_offsets_preset(Control.PRESET_TOP_RIGHT)
	map_caption.offset_left=-420
	map_caption.offset_right=-20
	map_caption.offset_top=25
	map_caption.offset_bottom=80
	map_caption.hide()
	map_rect.hide()
	timeline = Label.new()
	ui.add_child(timeline)

func set_hour(v: float) -> void:
	weather.utc = floor(weather.utc/86400.0)*86400.0+fposmod(v*3600.0-weather.longitude/15.0*3600.0,86400.0)

func set_case(index: int,q: int) -> void:
	bench_case=index
	quality=q
	var marker:=FileAccess.open("user://Review/current_case.txt",FileAccess.WRITE)
	if marker!=null:
		marker.store_string("%s,%d"%[cases[index],q+1])
		marker.close()
	case_start_usec = 0
	prev_frame_usec = 0
	bench_times.clear()
	bench_seconds=0.0
	bench_frames=0
	bench_cpu=0.0
	bench_gpu=0.0
	bench_delta=0.0
	time_rate=0.0
	weather.elapsed=7200.0
	weather.advection=Vector2(12000,8000)
	weather.fog_bias=0.0
	weather.rain_scale=1.0
	weather.utc=1797890400.0
	var levels: Array[float] = [0.0,0.05,0.05,0.05,0.32,0.60,0.79,0.91,0.85,1.0]
	var hours: Array[float] = [12.0,5.85,18.3,0.0,12.0,12.0,12.0,12.0,6.0,15.0]
	weather.severity=levels[index]
	if index==6:
		weather.rain_scale=0.12
	if index==8:
		weather.severity=0.38
		weather.fog_bias=0.72
		weather.rain_scale=0.0
	weather.target_severity=weather.severity
	set_hour(hours[index])
	camera.position=Vector3(0,560,6200)
	camera.rotation=Vector3(-0.07,0,0)
	if index==1 or index==2:
		var d: Vector3=weather.celestial().sun_direction
		camera.position=-Vector3(d.x,0,d.z).normalized()*6200.0+Vector3(0,480,0)
		camera.look_at(Vector3(0,400,0))
	if index>=7:
		camera.position=Vector3(0,220,3900)
	if index==8:
		camera.position=Vector3(1200,Island.height(1200,1800)+20.0,1800)
	refresh_map()
	refresh_weather()

func refresh_map() -> void:
	var cel: Dictionary = weather.celestial()
	var im := weather.make_weather_map(Vector2.ZERO,Vector2(32000,32000),64)
	weather_tex.update(im)
	var dm := Image.create(96,96,false,Image.FORMAT_RGBA8)
	if not map_rect.visible:
		map_caption.hide()
		return
	map_caption.show()
	var legends: Array[String]=["TEMPERATURE | -10 to 40 C","HUMIDITY | 0 to 100%","RAIN | 0 to 80 mm/h","CLOUD COVER | 0 to 100%","PRESSURE | 820 to 1030 hPa","WIND | 0 to 35 m/s, white flow arrows","VISIBILITY | 0 to 40 km"]
	map_caption.text=legends[map_mode]+"\n32 x 32 km | north up | blue low, red high"
	for j in range(96):
		for i in range(96):
			var x: float = (float(i)/95.0-0.5)*32000.0
			var z: float = (float(j)/95.0-0.5)*32000.0
			var h: float = Island.height(x,z)
			var w: Dictionary = weather.sample(Vector3(x,h,z),cel)
			var values: Array[float] = [(float(w.temperature_c)+10.0)/50.0,w.relative_humidity,w.rain_mm_h/80.0,w.cloud_coverage,(float(w.pressure_hpa)-820.0)/210.0,Vector3(w.wind_mps).length()/35.0,w.visibility_m/40000.0]
			var a: float = clampf(values[map_mode],0,1)
			var col: Color = Color(0.05,0.15,0.45).lerp(Color(0.03,0.8,0.65),minf(a*2.0,1.0)).lerp(Color(1.0,0.26,0.06),maxf(0.0,a*2.0-1.0))
			if h>0.0:
				col=col.lightened(0.12)
			dm.set_pixel(i,j,col)
	if map_mode==5:
		for j in range(8,96,12):
			for i in range(8,96,12):
				var x: float=(float(i)/95.0-0.5)*32000.0
				var z: float=(float(j)/95.0-0.5)*32000.0
				var w: Dictionary=weather.sample(Vector3(x,Island.height(x,z),z),cel)
				var flow: Vector3=w.wind_mps
				var dir: Vector2=Vector2(flow.x,flow.z).normalized()
				for k in range(6):
					var px: int=clampi(i+roundi(dir.x*k),0,95)
					var py: int=clampi(j+roundi(dir.y*k),0,95)
					dm.set_pixel(px,py,Color.WHITE)
				var tip:=Vector2(i,j)+dir*5.0
				for a in [-0.65,0.65]:
					var wing:=tip-dir.rotated(a)*2.0
					dm.set_pixel(clampi(roundi(wing.x),0,95),clampi(roundi(wing.y),0,95),Color.WHITE)
	map_tex.update(dm)

func refresh_weather() -> void:
	var cel: Dictionary=weather.celestial()
	var w: Dictionary=weather.sample(camera.position,cel)
	var sd: Vector3=cel.sun_direction
	var md: Vector3=cel.moon_direction
	sun.look_at_from_position(Vector3.ZERO,-sd,Vector3.UP if absf(sd.y)<0.999 else Vector3.FORWARD)
	moon.look_at_from_position(Vector3.ZERO,-md,Vector3.UP if absf(md.y)<0.999 else Vector3.FORWARD)
	base_light=clampf(float(w.solar_irradiance_w_m2)/650.0,0.0,1.8)
	sun.light_energy=base_light+flash*1.6
	terrain_mat.set_shader_parameter("sun_dir",sd)
	sun.light_color=Color(1.0,0.35,0.11).lerp(Color(1.0,0.96,0.88),smoothstep(0.0,0.45,sd.y))
	moon.light_energy=maxf(md.y,0.0)*float(cel.moon_fraction)*0.06*(1.0-maxf(sd.y,0.0))
	var wind: Vector3=w.wind_mps
	var params := weather.shader_parameters(camera.position, quality, flash)
	for parameter in params:
		sky_mat.set_shader_parameter(parameter, params[parameter])
		depth_mat.set_shader_parameter(parameter, params[parameter])
	depth_quad.visible=camera.position.y>650.0
	env.fog_density=3.912/float(w.visibility_m)
	env.fog_light_color=Color(0.08,0.10,0.15).lerp(Color(0.60,0.70,0.83).lerp(Color(0.22,0.28,0.35),weather.severity),smoothstep(-0.1,0.3,sd.y))
	env.tonemap_exposure=lerpf(1.25,0.75,smoothstep(-0.15,0.2,sd.y))
	rain.position=camera.position+Vector3(0,15,0)
	rain.emitting=float(w.rain_mm_h)>0.1
	rain.amount_ratio=clampf(float(w.rain_mm_h)/55.0,0,1)
	rain_mat.direction=(Vector3(0,-22,0)+wind).normalized()
	hud.text="ATMOSPHERELAB   |   Q%d\n%s UTC\n%.1f C    RH %.0f%%    %.1f hPa\nWind %.1f m/s   gust %.1f m/s\nRain %.2f mm/h   clouds %.0f%%\nVisibility %.1f km   sun %.1f deg\nDay %.1f h    irradiance %.0f W/m2"%[quality+1,Time.get_datetime_string_from_unix_time(int(weather.utc)),w.temperature_c,float(w.relative_humidity)*100.0,w.pressure_hpa,wind.length(),Vector3(w.gust_mps).length(),w.rain_mm_h,float(w.cloud_coverage)*100.0,float(w.visibility_m)/1000.0,cel.solar_elevation_deg,cel.day_length_h,w.solar_irradiance_w_m2]

func _unhandled_input(event: InputEvent) -> void:
	if benchmark or not demo.is_empty():
		return
	if event is InputEventMouseMotion and Input.mouse_mode==Input.MOUSE_MODE_CAPTURED:
		yaw-=event.relative.x*0.002
		pitch=clampf(pitch-event.relative.y*0.002,-1.5,1.5)
		camera.rotation=Vector3(pitch,yaw,0)
	if event is InputEventKey and event.pressed and not event.echo:
		match event.keycode:
			KEY_TAB: Input.mouse_mode=Input.MOUSE_MODE_VISIBLE if Input.mouse_mode==Input.MOUSE_MODE_CAPTURED else Input.MOUSE_MODE_CAPTURED
			KEY_M: map_rect.visible=not map_rect.visible; refresh_map()
			KEY_G: ground_mode=not ground_mode
			KEY_F1: quality=0
			KEY_F2: quality=1
			KEY_F3: quality=2
			KEY_ESCAPE: get_tree().quit()

func _process(delta: float) -> void:
	if not demo.is_empty():
		demo_tick(delta)
		return
	if not benchmark:
		if Input.mouse_mode==Input.MOUSE_MODE_CAPTURED:
			var move:=Vector3(float(Input.is_physical_key_pressed(KEY_D))-float(Input.is_physical_key_pressed(KEY_A)),float(Input.is_physical_key_pressed(KEY_E))-float(Input.is_physical_key_pressed(KEY_Q)),float(Input.is_physical_key_pressed(KEY_S))-float(Input.is_physical_key_pressed(KEY_W)))
			var speed: float=8.0 if ground_mode else (700.0 if Input.is_physical_key_pressed(KEY_SHIFT) else 130.0)
			camera.position+=camera.basis*move.normalized()*speed*delta
			if ground_mode:
				camera.position.y=maxf(0.0,Island.height(camera.position.x,camera.position.z))+1.7
			else:
				camera.position.y=maxf(camera.position.y,maxf(0.0,Island.height(camera.position.x,camera.position.z))+2.0)
	update_clock+=delta
	map_clock+=delta
	if update_clock>=0.25:
		update_clock=0.0
		refresh_weather()
	if map_clock>=2.0:
		map_clock=0.0
		refresh_map()
		var w: Dictionary=weather.sample(camera.position)
		history.append("%.1f mm/h"%w.rain_mm_h)
		if history.size()>5:
			history.pop_front()
		timeline.text="Rain timeline: "+" | ".join(history)
	var local: Dictionary=weather.sample(camera.position)
	next_flash-=delta
	flash=maxf(0.0,flash-delta*8.0)
	if weather.severity>0.87 and float(local.rain_mm_h)>10.0 and next_flash<=0.0:
		flash=1.0
		next_flash=8.0+7.0*absf(sin(weather.elapsed))
		thunder.play()
	sun.light_energy=base_light+flash*1.6
	if benchmark:
		bench_tick(delta)

func bench_tick(delta: float) -> void:
	if bench_review>=0:
		capture_extra(delta)
		return
	var now := Time.get_ticks_usec()
	if case_start_usec == 0:
		case_start_usec = now
		prev_frame_usec = now
		return
	var wall_usec := now - case_start_usec
	var interval_us := now - prev_frame_usec
	var previous_wall := prev_frame_usec - case_start_usec
	prev_frame_usec = now
	if previous_wall >= BENCH_WARM_US:
		bench_frames+=1
		bench_times.append(interval_us/1000.0)
		bench_delta+=interval_us/1000.0
		bench_cpu+=RenderingServer.viewport_get_measured_render_time_cpu(get_viewport().get_viewport_rid())
		bench_gpu+=RenderingServer.viewport_get_measured_render_time_gpu(get_viewport().get_viewport_rid())
	if wall_usec < BENCH_WARM_US + BENCH_SAMPLE_US or bench_frames < 4:
		return
	var n: float=float(bench_frames)
	var size: Vector2i=get_viewport().get_texture().get_size()
	bench_times.sort()
	bench_file.store_line("%s,%d,%dx%d,%d,%.3f,%.3f,%.3f,%d,%d,%.3f,%.3f,%.3f"%[cases[bench_case],quality+1,size.x,size.y,bench_frames,bench_delta/n,bench_cpu/n,bench_gpu/n,RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_VIDEO_MEM_USED),OS.get_static_memory_usage(), bench_times[ceili(n*0.50)-1], bench_times[ceili(n*0.95)-1], bench_times[ceili(n*0.99)-1]])
	bench_file.flush()
	var img: Image=get_viewport().get_texture().get_image()
	img.save_png("user://Review/depth_%s_q%d.png"%[cases[bench_case],quality+1])
	print("BENCH ",cases[bench_case]," q",quality+1," frame ms ",bench_delta/n)
	if bench_case+1>=cases.size():
		if quality>=2:
			bench_file.close()
			bench_review=0
			set_review(0)
			return
		set_case(0,quality+1)
	else:
		set_case(bench_case+1,quality)

func demo_tick(delta: float) -> void:
	demo_time+=delta
	if demo=="lighting":
		weather.advance(delta*6480.0)
		var theta: float=PI*clampf(demo_time/10.0,0,1)+PI
		camera.position=Vector3(cos(theta)*6600.0,580.0,sin(theta)*6600.0)
	else:
		weather.target_severity=1.0 if demo_time>1.0 else 0.08
		weather.advance(delta*180.0)
		camera.position=Vector3(0,350,lerpf(6200.0,3700.0,clampf(demo_time/10.0,0,1)))
		if demo_time>5.5 and demo_time<5.5+delta*1.5:
			flash=1.0
			thunder.play()
		if demo_time>8.5 and demo_time<8.5+delta*1.5:
			flash=1.0
			thunder.play()
		flash=maxf(0.0,flash-delta*5.0)
	camera.look_at(Vector3(0,430,0))
	refresh_weather()
	map_clock+=delta
	if map_clock>=0.25:
		map_clock=0.0
		refresh_map()
	var sample: Dictionary=weather.sample(camera.position)
	demo_label.text="ATMOSPHERELAB  |  %s\n%s UTC  |  Rain %.1f mm/h  |  Wind %.1f m/s"%[demo.to_upper(),Time.get_datetime_string_from_unix_time(int(weather.utc)),sample.rain_mm_h,Vector3(sample.wind_mps).length()]

func set_review(index: int) -> void:
	bench_review=index
	bench_review_time=0.0
	weather.fog_bias=0.0
	weather.rain_scale=1.0
	weather.severity=0.32 if index<3 else 0.79
	weather.target_severity=weather.severity
	set_hour(11.0)
	camera.position=Vector3(1500,650,5400)
	camera.look_at(Vector3(0,800,0))
	if index==0:
		camera.position=Vector3(900,Island.height(900,3000)+2.0,3000)
		camera.look_at(Vector3(0,1150,0))
	elif index==1:
		camera.position=Vector3(-900,1850,1200)
		camera.look_at(Vector3(2500,850,-3000))
	elif index==2:
		weather.severity=0.52
		weather.target_severity=0.52
		camera.position=Vector3(0,6100,7300)
		camera.look_at(Vector3(0,900,0))
	else:
		ui.show()
		map_rect.show()
		map_mode=index-3
	refresh_weather()
	refresh_map()

func capture_extra(delta: float) -> void:
	bench_review_time+=delta
	if bench_review_time<1.5:
		return
	var names: Array[String]=["ground","mountain","above_clouds","temperature","humidity","rainfall","cloud_coverage","pressure","wind_vectors","visibility"]
	get_viewport().get_texture().get_image().save_png("user://Review/diagnostic_%s.png"%names[bench_review])
	if bench_review+1>=names.size():
		get_tree().quit()
	else:
		set_review(bench_review+1)

# Runs inside the exported non-Mono executable, not the editor QA process.
func _smoke09() -> void:
	for frame in range(45):
		await RenderingServer.frame_post_draw
	var sample := weather.sample(camera.position)
	var img := get_viewport().get_texture().get_image()
	var out_dir := "user://Review"
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(out_dir))
	if img.is_empty() or not ClassDB.class_exists("AtmosphereClock") or OS.has_feature("mono") or float(sample.pressure_hpa)<=0:
		get_tree().quit(1)
		return
	if img.save_png(out_dir+"/smoke09.png")!=OK:
		get_tree().quit(1)
		return
	print("PASS exported non-Mono atmosphere, Forward+ frame ",img.get_size()," pressure hPa ",sample.pressure_hpa)
	get_tree().quit()

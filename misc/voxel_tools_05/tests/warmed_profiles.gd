extends SceneTree
const Ground=preload("res://voxel_ground.gd")
const WARMUP_US=15000000
const SAMPLE_US=45000000
var failures:=0
func _initialize() -> void: run.call_deferred()
func run() -> void:
	var records:Array=[]
	var size:=root.get_visible_rect().size
	var env:=WorldEnvironment.new();env.environment=Environment.new()
	env.environment.background_mode=Environment.BG_COLOR;env.environment.background_color=Color(0.32,0.52,0.76)
	env.environment.ambient_light_source=Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color=Color(0.75,0.82,0.9)
	root.add_child(env)
	var sun:=DirectionalLight3D.new();root.add_child(sun);sun.rotation_degrees=Vector3(-24,-48,0);sun.shadow_enabled=true
	for cm in [10,20,25]:
		var g=Ground.new();root.add_child(g)
		if not g.configure(cm,12.0,"05_benchmark",true):quit(2);return
		var cam:=Camera3D.new();root.add_child(cam);cam.current=true
		var viewer:=VoxelViewer.new();viewer.view_distance=ceili(145/g.spacing);cam.add_child(viewer)
		var start:=Time.get_ticks_usec()
		var prev:=0; var sampling_start:=0;var frames:Array[float]=[];var edits:=0;var next_edit_s:=1.0
		while true:
			await process_frame
			var now:=Time.get_ticks_usec()
			var age:=now-start
			var t:=float(maxi(0,age-WARMUP_US))/1000000.
			var x:=14.0*sin(t*0.18);var z:=10.0*sin(t*0.12)
			cam.global_position=Vector3(x,g.original_height(x,z)+2.0,z)
			cam.look_at(Vector3(x+5,g.original_height(x+5,z)-0.2,z-4))
			if age < WARMUP_US:continue
			if sampling_start==0:sampling_start=now;prev=now;continue
			frames.append((now-prev)/1000.0)
			prev=now
			if t>=next_edit_s:
				if g.apply_brush(Vector3(x+4,g.original_height(x+4,z-3),z-3),0.19,(edits%2)==0):edits+=1
				next_edit_s+=2.0
			if now-sampling_start>=SAMPLE_US:break
		frames.sort()
		var summary={"profile_cm":cm,"camera_route":"14*sin(0.18t), 10*sin(0.12t) metres","warmup_s":15,"measured_s":(prev-sampling_start)/1000000.0,
			"frames":frames.size(),"mean_fps":frames.size()*1000000./(prev-sampling_start),
			"p50_ms":frames[int((frames.size()-1)*0.5)],"p95_ms":frames[int((frames.size()-1)*0.95)],"p99_ms":frames[int((frames.size()-1)*0.99)],"worst_ms":frames[-1],
			"edits":edits,"vram_reported_mib":Performance.get_monitor(Performance.RENDER_VIDEO_MEM_USED)/1048576.0,"size":[size.x,size.y]}
		if edits==0:failures+=1
		records.append(summary);print("NATIVE05_PROFILE ",JSON.stringify(summary))
		await g.save_now()
		cam.queue_free();g.queue_free()
		for i in 10:await process_frame
	print("NATIVE05_SUITE ",JSON.stringify({"launches":1,"gpu":RenderingServer.get_video_adapter_name(),"failures":failures,"profiles":records}))
	quit(0 if failures==0 else 1)


extends Node
var world
var ground
var player
var mode: String
var records: Dictionary = {}
var frame_samples: Array[float] = []
var capture_frames := false
var failures := 0
var output_dir := "user://native05-results"
var file_prefix: String
var start_us: int
var latest_frame_us: int
func _process(_delta: float) -> void:
	var now:=Time.get_ticks_usec()
	if capture_frames and latest_frame_us>0:
		frame_samples.append(float(now-latest_frame_us)/1000.0)
	latest_frame_us=now
func ticks(seconds: float) -> void:
	var end := Time.get_ticks_msec()+int(seconds*1000)
	while Time.get_ticks_msec()<end:
		await get_tree().physics_frame
func record(name: String, ok: bool, details: Dictionary = {}) -> void:
	details["pass"]=ok
	records[name]=details
	print("QA ",name,": ",JSON.stringify(details))
	if not ok: failures+=1
func screen(name: String) -> void:
	if DisplayServer.get_name()=="headless": return
	await RenderingServer.frame_post_draw
	var image := get_viewport().get_texture().get_image()
	var path := output_dir+"/"+file_prefix+"_"+name+".png"
	var err := image.save_png(path)
	print("CAPTURE ",path," ",err)
func ray(x: float,z: float) -> Dictionary:
	return ground.sample_surface(Vector3(x,7,z),Vector3.DOWN,ground.depth+10)
func y_at(x: float,z: float) -> float:
	var r:=ray(x,z)
	return float(r.position.y) if not r.is_empty() else -999.0
func settle_at(p: Vector3) -> bool:
	player.global_position=p
	player.velocity=Vector3.ZERO
	player.auto_move=Vector2.ZERO
	player.armed=false
	var until := Time.get_ticks_msec()+30000
	while Time.get_ticks_msec()<until:
		await get_tree().physics_frame
		if player.armed and player.is_on_floor(): return true
	return false
func aim(x: float,z: float) -> bool:
	var hit:=ray(x,z)
	if hit.is_empty(): return false
	player.camera.look_at(hit.position,Vector3.UP)
	return player.camera.global_position.distance_to(hit.position)<=player.reach
func wait_change(x: float,z: float,initial: float,sign_: float,threshold: float=0.025) -> float:
	var t:=Time.get_ticks_usec()
	while Time.get_ticks_usec()-t<5000000:
		await get_tree().physics_frame
		if (y_at(x,z)-initial)*sign_>=threshold:
			return float(Time.get_ticks_usec()-t)/1000.0
	return -1.0
func shovel_action(x: float,z: float,remove: bool) -> Dictionary:
	while player.swing>=0: await get_tree().physics_frame
	var before:=y_at(x,z)
	var count: int=ground.edit_count
	if not aim(x,z):
		return {"ok":false,"reason":"aim outside reach","before":before}
	player.start_swing(remove)
	var deadline:=Time.get_ticks_msec()+2000
	while ground.edit_count==count and Time.get_ticks_msec()<deadline:
		await get_tree().physics_frame
	if ground.edit_count==count:
		return {"ok":false,"reason":player.last_result,"before":before}
	var submit: float=ground.last_edit_ms
	var collision:=await wait_change(x,z,before,-1.0 if remove else 1.0)
	return {"ok":collision>=0,"before":before,"after":y_at(x,z),"submit_ms":submit,"collision_observed_ms":collision}
func monitor() -> Dictionary:
	var vram:=Performance.get_monitor(Performance.RENDER_VIDEO_MEM_USED)
	var data: Dictionary=ground.terrain.get_statistics()
	return {"godot_static_ram_mib":float(Performance.get_monitor(Performance.MEMORY_STATIC))/1048576.0,"godot_render_vram_mib":float(vram)/1048576.0,"voxel_stats":data,"data_blocks":ground.terrain.debug_get_data_block_count(),"mesh_blocks":ground.terrain.debug_get_mesh_block_count()}
func summarize(samples: Array[float]) -> Dictionary:
	if samples.is_empty(): return {}
	var sorted:=samples.duplicate()
	sorted.sort()
	var avg:=0.0
	for v in sorted: avg+=v
	avg/=sorted.size()
	return {"frames":sorted.size(),"mean_ms":avg,"fps":1000.0/avg,"p95_ms":sorted[mini(sorted.size()-1,int(sorted.size()*0.95))],"p99_ms":sorted[mini(sorted.size()-1,int(sorted.size()*0.99))],"max_ms":sorted[-1]}
func bench_window(seconds: float) -> Dictionary:
	frame_samples.clear()
	latest_frame_us=0
	capture_frames=true
	await ticks(seconds)
	capture_frames=false
	var r:=summarize(frame_samples)
	r.merge(monitor())
	return r
func finish() -> void:
	var f:=FileAccess.open(output_dir+"/"+file_prefix+".json",FileAccess.WRITE)
	if f:
		f.store_string(JSON.stringify({"mode":mode,"cm":world.cm,"depth":world.depth,"failures":failures,"results":records},"\t"))
	print("QA COMPLETE failures=",failures)
	get_tree().quit(0 if failures==0 else 1)

func run(w,kind: String) -> void:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(output_dir))
	world=w
	ground=w.ground
	player=w.player
	mode=kind
	file_prefix="%dcm_%s"%[world.cm,mode]
	start_us=Time.get_ticks_usec()
	await get_tree().physics_frame
	var loaded:=await settle_at(Vector3(0,3,0))
	record("spawn_and_collision",loaded,{"seconds":float(Time.get_ticks_usec()-start_us)/1000000.0,"player_y":player.global_position.y})
	if not loaded:
		finish()
		return
	await ticks(0.8)
	if mode=="persist" or mode=="reset":
		var previous: Dictionary=JSON.parse_string(FileAccess.get_file_as_string(output_dir+"/%dcm_full.json"%world.cm))
		var samples: Dictionary=previous.get("results",{}).get("persistence_samples",{})
		record("reference_contains_all_four_saved_probes",samples.has_all(["hole","filled","roof","cavity"]))
		for k in ["hole","filled","roof"]:
			if not samples.has(k): continue
			var s: Dictionary=samples[k]
			var now:=y_at(float(s.x),float(s.z))
			var expected: float=float(s.after) if mode=="persist" else ground.original_height(float(s.x),float(s.z))
			record(mode+"_"+k,absf(now-expected)<0.075,{"actual":now,"expected":expected})
		if samples.has("cavity"):
			var c: Dictionary = samples.cavity
			var at := Vector3(float(c.x),float(c.y),float(c.z))
			var sdf: float = ground.sdf_at(at)
			record(mode+"_cavity",sdf>0 if mode=="persist" else sdf<0,{"sdf_m":sdf,"position":str(at)})
		player.camera.look_at(Vector3(0.8,ground.original_height(0.8,-0.8),-0.8),Vector3.UP)
		await screen(mode)
		finish()
		return
	var sum_sq:=0.0
	var max_error:=0.0
	var hits:=0
	for x in range(-3,4):
		for z in range(-3,4):
			var yy:=y_at(float(x),float(z))
			if yy>-900:
				var error: float=absf(yy-ground.original_height(x,z))
				max_error=maxf(max_error,error)
				sum_sq+=error*error
				hits+=1
	record("surface_fidelity",hits==49 and max_error<0.075,{"points":hits,"rmse_m":sqrt(sum_sq/maxi(hits,1)),"max_error_m":max_error})
	var original_cam: Vector3 = player.camera.rotation
	player.camera.rotation.x=-0.24
	await screen("original")
	records["baseline"]=await bench_window(2.0)
	# Actual controller integration, not a scripted transform for motion.
	var initial: Vector3=player.global_position
	player.auto_move=Vector2(0,-1)
	await ticks(0.65)
	var walked: float=player.global_position.distance_to(initial)
	var start: Vector3=player.global_position
	player.auto_sprint=true
	await ticks(0.65)
	var sprinted: float=player.global_position.distance_to(start)
	player.auto_move=Vector2.ZERO
	player.auto_sprint=false
	await ticks(0.3)
	var jump_start: float=player.global_position.y
	player.auto_jump=true
	await ticks(0.12)
	player.auto_jump=false
	await ticks(0.25)
	var jump_height: float=player.global_position.y-jump_start
	await ticks(0.8)
	record("walk_sprint_jump",walked>1.0 and sprinted>walked and jump_height>0.35 and player.is_on_floor(),{"walk_m":walked,"sprint_m":sprinted,"jump_rise_m":jump_height,"landed":player.is_on_floor()})
	await settle_at(Vector3(0,3,0))
	player.rotation=Vector3.ZERO
	player.camera.rotation=original_cam
	var hx: float=0.6
	var hz: float=-1.0
	var hole:=await shovel_action(hx,hz,true)
	record("shovel_dig",hole.ok,hole)
	await screen("hole")
	var fill:=await shovel_action(hx,hz,false)
	record("shovel_fill",fill.ok,fill)
	await screen("filled")
	var guard: bool=ground.apply_brush(player.global_position+Vector3.UP*0.8,0.3,false,player)
	record("protect_player",not guard)
	# Compare real frame times during repeated shovel contacts.
	var edits:Array=[]
	frame_samples.clear()
	latest_frame_us=0
	capture_frames=true
	for i in range(8):
		var x:float=-0.6+float(i%4)*0.4
		var z:float=-1.6-float(i/4)*0.3
		var e:=await shovel_action(x,z,true)
		edits.append(e)
	capture_frames=false
	var perf:=summarize(frame_samples)
	perf.merge(monitor())
	perf["edits"]=edits
	var ok_count:=0
	var submit:=0.0
	var collision:=0.0
	for e in edits:
		if e.ok:
			ok_count+=1
			submit+=e.submit_ms
			collision+=e.collision_observed_ms
	perf["successful"]=ok_count
	perf["mean_submit_ms"]=submit/maxi(ok_count,1)
	perf["mean_collision_observed_ms"]=collision/maxi(ok_count,1)
	record("continuous_editing",ok_count>=6,perf)
	if mode=="bench":
		await ground.save_now()
		finish()
		return
	# Use the same native brush interface with larger QA brushes to create
	# a cross-chunk trench, then a connected tunnel with the surface intact.
	await settle_at(Vector3(-2,3,1.6))
	var base:float=ground.original_height(-2,1.6)
	var did:=true
	for j in range(3):
		for i in range(5):
			var c:=Vector3(-3.0+float(i)*0.45,base-0.35-float(j)*0.60,1.6)
			if not ground.apply_brush(c,0.78,true):
				did=false
			await get_tree().physics_frame
	await ticks(1.0)
	var trench_y:=y_at(-2.1,1.6)
	record("cross_chunk_trench",did and trench_y<base-1.1,{"surface_y":base,"floor_y":trench_y})
	await settle_at(Vector3(-2.1,3,1.6))
	var trench_entered: bool=player.global_position.y<base-1.0 and player.is_on_floor()
	record("enter_trench",trench_entered,{"feet_y":player.global_position.y})
	player.camera.look_at(Vector3(-1.3,base-0.8,1.6),Vector3.UP)
	await screen("trench")
	# Dig overlapping volumetric spheres underground, starting at trench opening.
	var tz:=1.6
	var cy:=base-2.25
	var roof_x:=1.8
	var roof_before:=y_at(roof_x,tz)
	did=true
	for i in range(11):
		var x:float=-2.25+float(i)*0.40
		if not ground.apply_brush(Vector3(x,cy,tz),1.30,true):
			did=false
		await get_tree().physics_frame
	await ticks(1.0)
	var roof_after:=y_at(roof_x,tz)
	var interior:=Vector3(roof_x,cy,tz)
	var cavity: float=ground.sdf_at(interior)
	var ceiling:Dictionary=ground.sample_surface(interior,Vector3.UP,2.0)
	var floor_hit:Dictionary=ground.sample_surface(interior,Vector3.DOWN,2.0)
	var roof_ok: bool=absf(roof_after-roof_before)<0.075 and cavity>0 and not ceiling.is_empty() and not floor_hit.is_empty() and ceiling.normal.y<-0.4
	record("tunnel_intact_roof",did and roof_ok,{"roof_before":roof_before,"roof_after":roof_after,"air_sdf_m":cavity,"ceiling":str(ceiling),"floor":str(floor_hit)})
	# Walk into connected tunnel from its excavated entrance.
	player.global_position=Vector3(-2.15,cy-1.08,tz)
	player.velocity=Vector3.ZERO
	player.armed=true
	player.rotation.y=-PI/2
	player.camera.rotation=Vector3.ZERO
	await ticks(0.4)
	var tunnel_start:Vector3=player.global_position
	player.auto_move=Vector2(0,-1)
	await ticks(0.9)
	player.auto_move=Vector2.ZERO
	await ticks(0.25)
	record("walk_tunnel",player.global_position.x>tunnel_start.x+1.5 and player.global_position.y<base-1.7 and player.is_on_floor(),{"from":str(tunnel_start),"to":str(player.global_position),"floor":player.is_on_floor()})
	await screen("tunnel")
	# Walk on deposited soil at a separately reachable shallow excavation.
	await settle_at(Vector3(0,3,0))
	player.rotation=Vector3.ZERO
	var fill_y:=y_at(hx,hz)
	player.global_position=Vector3(hx,fill_y+0.2,hz)
	player.velocity=Vector3.ZERO
	player.armed=true
	await ticks(0.8)
	record("stand_on_filled_ground",player.is_on_floor() and absf(player.global_position.y-fill_y)<0.22,{"collider_surface_y":fill_y,"feet_y":player.global_position.y})
	var hole_x:float=-0.6
	var hole_z:float=-1.6
	var save: bool=await ground.save_now()
	record("save",save,{"path":ground.save_path,"edits":ground.edit_count})
	records["persistence_samples"]={"hole":{"x":hole_x,"z":hole_z,"after":y_at(hole_x,hole_z)},"filled":{"x":hx,"z":hz,"after":fill_y},"roof":{"x":roof_x,"z":tz,"after":roof_after},"cavity":{"x":roof_x,"y":cy,"z":tz,"sdf":cavity}}
	finish()

extends Node3D
const LABELS=["Dry sand","Cohesive clay","Mixed-material undercut","Gravel accumulation","Unsupported ceiling","Saturated slope","Compaction","Chunk crossing","Restart persistence","Multiple active regions"]
var gen=preload("res://mat_generator.gd").new()
var world:RefCounted
var store:RefCounted
var terrain:=VoxelLodTerrain.new()
var stream:=VoxelStreamSQLite.new()
var camera:=Camera3D.new()
var viewer:=VoxelViewer.new()
var body:=CharacterBody3D.new()
var tool:VoxelTool
var hud:=Label.new()
var heading:=0.
var pitch:=-.25
var station:=0
var mode:=0
var brush_mat:=15
var accumulator:=0.
var leased:=false
var saving:=false
var island:=false
var src_origin:=Vector3.ZERO
var site:=Vector3.ZERO
var args:Dictionary={}
var current_dirty:=false
var qa_running:=false
var ghost:=true
var last_operation:="Loading terrain"
var area_min:=Vector3i.ZERO
var ext:=Vector3i(24,18,16)
var capture_index:=0
var marker:=MeshInstance3D.new()
var marker_material:=StandardMaterial3D.new()
var frame_samples:Array=[]
var initialized:=false
func abort_run(message:String)->void:
	push_error(message);print("MPL_FAIL ",message);set_process(false);get_tree().quit(2)
func _ready()->void:
	for a in OS.get_cmdline_user_args():
		var parts:=a.trim_prefix("--").split("=",true,1)
		args[parts[0]]=parts[1] if parts.size()>1 else "true"
	RenderingServer.viewport_set_measure_render_time(get_viewport().get_viewport_rid(),true)
	island=args.has("island")
	var cfg:Variant=JSON.parse_string(FileAccess.get_file_as_string("res://catalogue.json"))
	if not cfg is Dictionary:abort_run("Missing local GeologyLab catalogue; run prepare script.");return
	if island:
		store=ClassDB.instantiate("NTIslandStore")
		if not store or not store.open_archive(str(args.get("archive","D:/GROK/NativeTerrainLab/data/Island09")),96*1024*1024,2):abort_run("Cannot open actual Island 09 archive");return
		gen.provider=store;gen.offset=store.get_archive_info().origin;src_origin=Vector3(gen.offset.x,0,gen.offset.y)
		var x:=src_origin.x+roundf((2802.-src_origin.x)/8.)*8.
		var z:=src_origin.z+roundf((8320.-src_origin.z)/8.)*8.
		site=Vector3(x,store.sample_height(x,z,0),z)
	var sig:="island09-native-type-v1" if island else "stations-native-type-v1"
	sig+="_"+str(args.get("profile","play")).validate_filename()
	world=ClassDB.instantiate("MaterialPhysicsWorld")
	if not world or not world.open_world("user://"+sig+".material.sqlite",sig,.5,src_origin):abort_run("Native MaterialPhysics open failed");return
	for raw in cfg.materials:
		var v:Dictionary=raw.duplicate()
		var id:=int(v.id)
		# The catalogue contains mineral deposits after the main rock IDs: they aren't all competent rock.
		v.rock=id in [21,22,23,24,25,26,27,28,29,30,31,32,34,35,36,39]
		v.tensile_pa=60000. if id in [6,14,38] else (5.0e6 if v.rock else 0.)
		v.capillary_pa=11000. if id in [3,5,6,13,14,38] else 500.
		v.compressive_pa=30000000. if v.rock else 120000.
		v.mobility=0. if v.rock else (.44 if id in [6,14,38] else (.14 if id==33 else .86))
		if id==33:v.tensile_pa=39000.
		var quantiles:Dictionary={3:[.002,.08,1.2],4:[.04,.2,.8],5:[.003,.018,.06],6:[.0003,.004,.055],11:[.08,.16,.24],12:[.25,.65,1.6],13:[.002,.016,.05],14:[.0001,.0008,.002],15:[2.,9.,32.],16:[4.,26.,58.],17:[70.,120.,200.],33:[.05,5.,70.]}
		if quantiles.has(id):
			v.d10_mm=quantiles[id][0];v.d50_mm=quantiles[id][1];v.d90_mm=quantiles[id][2]
		v.erosion_pa=maxf(.2,float(v.get("erosion_index",.5))*50.0)
		if id in [11,12,15,16]:
			var d_m:=float(v.d50_mm)*.001
			var star:=d_m*pow(1.65*9.80665/1e-12,1./3.)
			var theta:=.3/(1.+1.2*star)+.055*(1.-exp(-.02*star))
			v.erosion_pa=theta*1650.*9.80665*d_m
		if not world.configure_material(v):abort_run("Invalid catalogue row "+str(id));return
	var fmt:=VoxelFormat.new();fmt.type_depth=VoxelBuffer.DEPTH_8_BIT;fmt.sdf_depth=VoxelBuffer.DEPTH_32_BIT;terrain.format=fmt
	stream.database_path="user://"+sig+".voxels.sqlite";stream.save_generator_output=false;stream.set_key_cache_enabled(true)
	terrain.position=src_origin;terrain.scale=Vector3.ONE*.5;terrain.stream=stream;terrain.generator=gen;terrain.mesher=VoxelMesherTransvoxel.new()
	terrain.lod_count=5;terrain.lod_distance=24.;terrain.mesh_block_size=16;terrain.view_distance=160;terrain.generate_collisions=true;terrain.collision_lod_count=2;terrain.collision_update_delay=0;terrain.threaded_update_enabled=true
	var sm:=ShaderMaterial.new();sm.shader=preload("res://surface.gdshader");terrain.material=sm
	add_child(terrain);tool=terrain.get_voxel_tool();tool.channel=VoxelBuffer.CHANNEL_SDF
	add_child(body);var cs:=CollisionShape3D.new();var cap:=CapsuleShape3D.new();cap.height=1.65;cap.radius=.32;cs.shape=cap;body.add_child(cs)
	body.add_child(camera);camera.position.y=.6;camera.current=true;camera.add_child(viewer);viewer.view_distance=160;viewer.requires_collisions=true
	var sun:=DirectionalLight3D.new();sun.rotation_degrees=Vector3(-50,-20,0);add_child(sun)
	var env:=Environment.new();env.background_mode=Environment.BG_COLOR;env.background_color=Color(.19,.31,.41);env.ambient_light_source=Environment.AMBIENT_SOURCE_COLOR;env.ambient_light_color=Color(.8,.84,.91);env.ambient_light_energy=.65
	var we:=WorldEnvironment.new();we.environment=env;add_child(we)
	var layer:=CanvasLayer.new();add_child(layer);layer.add_child(hud);hud.position=Vector2(12,12)
	var sphere:=SphereMesh.new();sphere.radius=.095;sphere.height=.19;marker.mesh=sphere;marker.material_override=marker_material;marker.visible=false;add_child(marker)
	world.set_worker_count(4);goto_station(clampi(int(args.get("station",0)),0,9));initialized=true
	if args.has("qa"):run_qa.call_deferred()
	elif args.has("review"):review_station.call_deferred()
func goto_station(j:int)->void:
	station=posmod(j,10)
	if not island:site=Vector3(station*16.,2.4,0)
	body.position=site+Vector3(5,3.5,6);body.velocity=Vector3.ZERO
	body.look_at(Vector3(site.x,body.position.y,site.z));heading=body.rotation.y;pitch=-.40;camera.rotation.x=pitch;leased=false
	var mid:=Vector3i(terrain.to_local(site).round());area_min=mid-Vector3i(12,9,8);last_operation="Loading "+("Island 09" if island else LABELS[station])
func geological_id(p:Vector3)->int:
	if island:return 11 if store.sample_height(p.x,p.z,0)-p.y<1.3 else 6
	return gen.fixture_material(p.x,p.y,gen.bench_height(p.x,p.z))
func ready_lease()->bool:
	if not tool.is_area_editable(AABB(Vector3(area_min),Vector3(ext))):return false
	if world.get_diagnostics().replay_pending and not world.replay_voxels(terrain):return false
	if not world.lease_voxels(terrain,area_min,ext,geological_id):return false
	if not $ManagedCheck.call("CheckLease",world,area_min+Vector3i(12,7,8)):
		abort_run("Typed C# real voxel lease check failed");return false
	leased=true;last_operation="Ready";return true
func target_hit()->Dictionary:
	var p:=camera.global_position;return get_world_3d().direct_space_state.intersect_ray(PhysicsRayQueryParameters3D.create(p,p-camera.global_basis.z*16.,1,[body.get_rid()]))
func point_action(p:Vector3i,action:String,r:int=2)->int:
	var changed:=0
	for x in range(-r,r+1):
		for y in range(-r,r+1):
			for z in range(-r,r+1):
				if x*x+y*y+z*z>r*r:continue
				var q:=p+Vector3i(x,y,z)
				var c:Dictionary=world.get_cell_state(q)
				if c.is_empty():continue
				match action:
					"remove":
						if world.excavate(q,int(c.material_id),int(c.mass_mg))>0:changed+=1
					"add":
						if world.deposit(q,brush_mat,75000000):changed+=1
					"wet":
						if world.set_moisture(q,1.,95000.):changed+=1
					"compact":
						if world.compact(q,500000.):changed+=1
	current_dirty=current_dirty or changed>0
	return changed
func _unhandled_input(e:InputEvent)->void:
	if not initialized or qa_running:return
	if e is InputEventMouseMotion and Input.mouse_mode==Input.MOUSE_MODE_CAPTURED:
		heading-=e.relative.x*.002;pitch=clampf(pitch-e.relative.y*.002,-1.53,1.53);body.rotation.y=heading;camera.rotation.x=pitch
	if e is InputEventMouseButton and e.pressed:
		if Input.mouse_mode!=Input.MOUSE_MODE_CAPTURED:Input.mouse_mode=Input.MOUSE_MODE_CAPTURED;return
		if not leased:return
		var h:=target_hit()
		if h.is_empty():return
		var action:="remove" if e.button_index==MOUSE_BUTTON_LEFT else "add"
		if Input.is_key_pressed(KEY_M):action="wet"
		if Input.is_key_pressed(KEY_C):action="compact"
		var outside:float=.34 if action=="add" else -.30
		var p:=Vector3i(terrain.to_local(h.position+h.normal*outside).round());last_operation=action+": "+str(point_action(p,action))+" samples"
	if e is InputEventKey and e.pressed and not e.echo:
		if e.keycode==KEY_ESCAPE:Input.mouse_mode=Input.MOUSE_MODE_VISIBLE
		if e.keycode==KEY_F2:ghost=not ghost
		if e.keycode==KEY_F5:save_game()
		if e.keycode==KEY_V:mode=(mode+1)%6
		if e.keycode==KEY_BRACKETRIGHT:brush_mat={11:14,14:15,15:3,3:11}.get(brush_mat,11)
		if e.keycode==KEY_TAB and not island:
			if current_dirty and not world.commit_voxels(terrain):return
			current_dirty=false;goto_station(station+1)
func _physics_process(dt:float)->void:
	if not initialized or qa_running:return
	var axis:=Vector3(float(Input.is_key_pressed(KEY_D))-float(Input.is_key_pressed(KEY_A)),0,float(Input.is_key_pressed(KEY_S))-float(Input.is_key_pressed(KEY_W)))
	if ghost:
		axis.y=float(Input.is_key_pressed(KEY_E))-float(Input.is_key_pressed(KEY_Q));body.position+=body.global_basis*axis.normalized()*dt*6.
	elif leased:
		var v:=body.global_basis*axis.normalized()*3.7;body.velocity.x=v.x;body.velocity.z=v.z;body.velocity.y-=9.8*dt
		if body.is_on_floor() and Input.is_key_pressed(KEY_SPACE):body.velocity.y=4.
		body.move_and_slide()
func _process(dt:float)->void:
	if not initialized or saving or qa_running:return
	if not leased:ready_lease();return
	accumulator+=dt
	if accumulator<.12:return
	accumulator=0
	var d:Dictionary=world.get_diagnostics()
	if current_dirty or int(d.active_cells)>0 or int(d.moving_parcels)>0:
		world.step(1400);current_dirty=not world.commit_voxels(terrain)
	d=world.get_diagnostics()
	var h:=target_hit();var sample:Dictionary={}
	marker.visible=false
	if not h.is_empty():
		var p:=Vector3i(terrain.to_local(h.position-h.normal*.2).round());sample=world.get_cell_state(p)
		if not sample.is_empty() and mode:
			var v:float=[0.,float(sample.material_id)/39.,float(sample.saturation),float(sample.density_kg_m3)/3000.,float(sample.shear_strength_at_self_weight_pa)/50000.,float(bool(sample.active))][mode]
			marker.position=h.position+h.normal*.08;marker_material.albedo_color=Color.from_hsv(fposmod(.66-.66*clampf(v,0.,1.),1.),.9,.95);marker.visible=true
	hud.text="%s | %s | %s\nWASD â€¢ F2 walk/fly â€¢ click dig / right deposit â€¢ M+click wet / C+click compact â€¢ ] material â€¢ Tab next station â€¢ F5 save â€¢ V inspect\n%s | deposit ID %d | layer %s\n%s\n%s"%[("Actual Island 09" if island else LABELS[station]),("Fly" if ghost else "Walk"),last_operation,last_operation,brush_mat,["none","identity","moisture","density","strength","active"][mode],str(d),str(sample)]
func save_game()->bool:
	if saving or not leased:return false
	saving=true
	if not world.commit_voxels(terrain):saving=false;return false
	var tracker=terrain.save_modified_blocks()
	while not tracker.is_complete() and not tracker.is_aborted():await get_tree().process_frame
	if tracker.is_complete():stream.flush()
	saving=false;current_dirty=false;return tracker.is_complete()
func prove_real_boundary_transfer(mid:Vector3i)->bool:
	# Two real, adjacent leased LOD0 samples straddling a storage-chunk face.
	# Prepare a small local controlled gravel deposit; do not infer a crossing from an edit AABB.
	var boundary_x:=roundi(float(mid.x)/16.)*16
	var dst:=Vector3i(boundary_x,mid.y,mid.z+5)
	var src:=dst-Vector3i.RIGHT
	for p in [src,dst]:
		var cell:Dictionary=world.get_cell_state(p)
		if cell.is_empty():return false
		var constituents:Dictionary=cell.constituents_mg
		for id in constituents:
			if int(world.excavate(p,id,constituents[id]))!=int(constituents[id]):return false
	var material:=15
	var injected_mg:=180000000
	if not world.deposit(src,material,injected_mg):return false
	if not world.apply_hydraulic_shear(src,dst,1000000.0,1.0):return false
	var transit:Dictionary=world.get_diagnostics()
	var transported:int=int(transit.moving_mg_by_material.get(material,0))
	if transported<=0 or int(transit.moving_cross_page_parcels)!=1 or not bool(transit.conserved):return false
	world.step(1)
	var deposited:Dictionary=world.get_cell_state(dst)
	if int(deposited.constituents_mg.get(material,0))!=transported or int(deposited.material_id)!=material:return false
	if not world.commit_voxels(terrain):return false
	tool.channel=VoxelBuffer.CHANNEL_TYPE
	var voxel_id:=int(tool.get_voxel(dst))
	tool.channel=VoxelBuffer.CHANNEL_SDF
	if voxel_id!=material or float(tool.get_voxel_f(dst))>=0.0 or float(tool.get_voxel_f(src))<=0.0:return false
	print("MPL_REAL_CROSS_PAGE from=",src," to=",dst," geological_id=",voxel_id," transported_mg=",transported," destination_sdf=",tool.get_voxel_f(dst)," conserved=",world.get_diagnostics().conserved)
	return true
func run_qa()->void:
	qa_running=true
	var finish:=Time.get_ticks_msec()+100000
	while not leased:
		if Time.get_ticks_msec()>finish:abort_run("LOD0 lease/replay failed");return
		ready_lease();await get_tree().process_frame
	var mid:=Vector3i(terrain.to_local(site).round())
	var phase:=str(args.get("qa","edit"))
	if phase=="reload":
		var d:Dictionary=world.get_diagnostics()
		var prior:Variant=JSON.parse_string(FileAccess.get_file_as_string("user://mpl-proof-"+str(args.get("profile",""))+("-i" if island else "-s")+".json"))
		if not prior is Dictionary:abort_run("No prior-write proof");return
		var qp:=Vector3i(int(prior.x),int(prior.y),int(prior.z));tool.channel=VoxelBuffer.CHANNEL_SDF
		if absf(float(tool.get_voxel_f(qp))-float(prior.sdf))>.005 or int(prior.moving_mg)!=int(d.moving_mg) or int(prior.settled_mg)!=int(d.settled_mg):abort_run("Restart changed geometry or mass ownership");return
		if int(d.revision)<1 or not bool(d.conserved):abort_run("Saved revision or mass ledger missing");return
		print("MPL_RELOAD ",d);get_tree().quit();return
	var ray_from:=site+Vector3.UP*8
	var ray=PhysicsRayQueryParameters3D.create(ray_from,site-Vector3.UP*16,1,[body.get_rid()])
	var h:Dictionary={}
	while h.is_empty():
		h=get_world_3d().direct_space_state.intersect_ray(ray)
		if Time.get_ticks_msec()>finish:abort_run("Initial collision unavailable");return
		await get_tree().physics_frame
	var before_y:float=h.position.y;mid=Vector3i(terrain.to_local(h.position-Vector3.UP*.55).round())
	if not prove_real_boundary_transfer(mid):abort_run("Controlled real cross-chunk gravel transfer lost ID, mass or ownership");return
	var changed:=point_action(mid,"remove",3)
	var collision_start_us:=Time.get_ticks_usec()
	if changed<=0:abort_run("No live geological samples excavated");return
	world.step(12000)
	if not world.commit_voxels(terrain):abort_run("Physical database/voxel commit failed");return
	h={}
	while h.is_empty() or float(h.position.y)>before_y-.3:
		h=get_world_3d().direct_space_state.intersect_ray(ray)
		if Time.get_ticks_msec()>finish:abort_run("Geometry collision did not recook");return
		await get_tree().physics_frame
	print("MPL_COLLISION latency_us=",Time.get_ticks_usec()-collision_start_us," voxel_stats=",terrain.get_statistics()," before=",before_y," after=",h.position.y," crossing=",mid.x%16," changed=",changed," diagnostics=",world.get_diagnostics())
	if not await save_game():abort_run("Voxel save failed");return
	if args.has("capture") and DisplayServer.get_name()!="headless":
		await RenderingServer.frame_post_draw;get_viewport().get_texture().get_image().save_png(str(args.capture))
	var frozen:=false
	for attempt in 8:
		if world.unload_region(area_min,ext):frozen=true;break
		# Do not propose new movement during an eviction drain. Leave non-boundary parcels active.
		var drained:int=world.finish_boundary_transfers(area_min,ext,2048)
		if drained<1 or not world.commit_voxels(terrain):abort_run("Cross-page transfer could not safely checkpoint");return
	if not frozen:abort_run("Could not surrender active lease to cold pages");return
	var cold:Dictionary=world.get_diagnostics()
	if int(cold.leased_cells)!=0 or int(cold.cold_pages)==0 or not bool(cold.conserved):abort_run("Cold page retained a duplicate resident owner");return
	var boundary:=AABB(Vector3(area_min),Vector3(ext))
	tool.channel=VoxelBuffer.CHANNEL_SDF
	var sdf_before_evict:=float(tool.get_voxel_f(mid))
	# Keep an active far-away viewer: Voxel Tools may retain blocks when there are no viewers at all.
	var return_position:=body.position
	body.position+=Vector3(650,160,0)
	var unload_deadline:=Time.get_ticks_msec()+15000
	var unload_reset_at:=Time.get_ticks_msec()+5000
	var unloaded_by_stream_reset:=false
	var unavailable_frames:=0
	while unavailable_frames<6:
		await get_tree().process_frame
		unavailable_frames=0 if tool.is_area_editable(boundary) else unavailable_frames+1
		if Time.get_ticks_msec()>unload_deadline:
			abort_run("Voxel pipeline did not really unload; "+str(terrain.get_statistics()));return
		if not unloaded_by_stream_reset and Time.get_ticks_msec()>unload_reset_at and unavailable_frames==0:
			# The edited data and active material checkpoint were already committed above.
			# Explicitly detach the flushed stream to discard resident voxel data.
			stream.flush()
			terrain.stream=null
			unloaded_by_stream_reset=true
	print("MPL_STREAM_EVICT_STABLE frames=",unavailable_frames," bounds=",boundary," explicit_stream_reset=",unloaded_by_stream_reset)
	camera.remove_child(viewer)
	viewer.queue_free()
	body.position=return_position
	body.velocity=Vector3.ZERO
	if unloaded_by_stream_reset:terrain.stream=stream
	viewer=VoxelViewer.new()
	viewer.view_distance=160
	viewer.requires_collisions=true
	camera.add_child(viewer)
	leased=false;unload_deadline=Time.get_ticks_msec()+65000
	var rebound:=false
	var rebound_at:=Time.get_ticks_msec()+3000
	while not leased:
		if Time.get_ticks_msec()>unload_deadline:
			abort_run("Voxel reload failed: editable="+str(tool.is_area_editable(boundary))+" active="+str(world.get_diagnostics())+" terrain="+str(terrain.get_statistics()));return
		if not rebound and Time.get_ticks_msec()>rebound_at and not tool.is_area_editable(boundary):
			# Some release runs leave Voxel Tools' LOD request blocked after viewer removal.
			# Rebind the already flushed stream to reset that queue, without changing voxel or material data.
			stream.flush()
			terrain.stream=null
			terrain.stream=stream
			rebound=true
			print("MPL_STREAM_REBOUND blocked_lods=",terrain.get_statistics().get("blocked_lods",0))
		ready_lease();await get_tree().process_frame
	var d:Dictionary=world.get_diagnostics()
	if int(d.imported_mg)!=int(cold.imported_mg) or int(d.exported_mg)!=int(cold.exported_mg) or int(d.cold_pages)!=0:abort_run("Cold page mass or ownership mismatch");return
	tool.channel=VoxelBuffer.CHANNEL_SDF
	if absf(float(tool.get_voxel_f(mid))-sdf_before_evict)>.005:abort_run("Evicted voxel geometry differed after streaming reload");return
	print("MPL_REAL_EVICT_RELOAD sdf=",sdf_before_evict," ",cold," -> ",d)
	var proof:=FileAccess.open("user://mpl-proof-"+str(args.get("profile",""))+("-i" if island else "-s")+".json",FileAccess.WRITE)
	if not proof:abort_run("Cannot create restart witness");return
	tool.channel=VoxelBuffer.CHANNEL_SDF
	proof.store_string(JSON.stringify({"x":mid.x,"y":mid.y,"z":mid.z,"sdf":tool.get_voxel_f(mid),"moving_mg":d.moving_mg,"settled_mg":d.settled_mg,"revision":d.revision}));proof.close()
	if not bool(d.conserved):abort_run("Conservation failure");return
	print("MPL_REAL_VOXELS_OK ",d);get_tree().quit()

func review_station()->void:
	qa_running=true
	var deadline:=Time.get_ticks_msec()+100000
	while not leased:
		if Time.get_ticks_msec()>deadline:abort_run("Review area did not stream");return
		ready_lease();await get_tree().process_frame
	var mid:=Vector3i(terrain.to_local(site).round());var root:=str(args.get("out","user://"))
	for k in 16:await get_tree().physics_frame
	var baseline:Dictionary=world.get_diagnostics()
	hud.text=("Island 09" if island else LABELS[station])+" | before | "+str(baseline)
	await RenderingServer.frame_post_draw
	get_viewport().get_texture().get_image().save_png(root.path_join("before.png"))
	var acted:=0
	match station:
		0,1:acted=point_action(mid-Vector3i(0,3,0),"remove",3)
		2:acted=point_action(mid-Vector3i(1,4,0),"remove",4)
		3:
			brush_mat=15;acted=point_action(mid+Vector3i(0,6,0),"add",2)
		4:
			acted=point_action(mid-Vector3i(0,3,0),"remove",3)
			acted+=point_action(mid-Vector3i(3,3,0),"remove",3)
		5:
			acted=point_action(mid-Vector3i(1,3,0),"remove",3)
			acted+=point_action(mid,"wet",4)
		6:acted=point_action(mid-Vector3i(0,2,0),"compact",4)
		7:
			brush_mat=15;acted=point_action(mid+Vector3i(0,3,0),"add",2)
			acted+=point_action(mid-Vector3i(0,2,0),"remove",3)
		8:acted=point_action(mid-Vector3i(0,3,0),"remove",3)
		9:
			acted=point_action(mid+Vector3i(-6,-2,0),"remove",2)
			acted+=point_action(mid+Vector3i(6,-2,0),"remove",2)
	if acted<1:abort_run("Station operation did not reach real terrain");return
	var metrics:Array=[]
	var peak_moving:=0
	var last_present:=Time.get_ticks_usec()
	for k in 54:
		var t:=Time.get_ticks_usec()
		world.step(700)
		var phys:=Time.get_ticks_usec()-t;t=Time.get_ticks_usec()
		if not world.commit_voxels(terrain):abort_run("Review voxel commit failed");return
		var commit_us:=Time.get_ticks_usec()-t
		var d:Dictionary=world.get_diagnostics()
		peak_moving=maxi(peak_moving,int(d.moving_mg))
		hud.text=("%s | %s samples edited | frame %d\n%s"%[("Island 09" if island else LABELS[station]),acted,k,d])
		var start:=Time.get_ticks_usec();await RenderingServer.frame_post_draw
		var presented:=Time.get_ticks_usec()
		var voxel_stats:Dictionary=terrain.get_statistics()
		metrics.append({"frame":k,"real_frame_us":presented-last_present,"voxel_processing":voxel_stats,"native_step_us":phys,"journal_and_paste_us":commit_us,"frame_wait_us":Time.get_ticks_usec()-start,"viewport_cpu_ms":RenderingServer.viewport_get_measured_render_time_cpu(get_viewport().get_viewport_rid()),"viewport_gpu_ms":RenderingServer.viewport_get_measured_render_time_gpu(get_viewport().get_viewport_rid()),"godot_memory_bytes":OS.get_static_memory_usage(),"video_bytes":RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_VIDEO_MEM_USED),"active":d.active_cells,"moving_mg":d.moving_mg})
		last_present=presented
	for k in 12:await get_tree().physics_frame
	hud.text+="\nEnd of live native simulation"
	await RenderingServer.frame_post_draw;get_viewport().get_texture().get_image().save_png(root.path_join("after.png"))
	var out:=FileAccess.open(root.path_join("metrics.json"),FileAccess.WRITE)
	if not out:abort_run("Review output missing");return
	out.store_string(JSON.stringify({"station":station,"island":island,"samples_edited":acted,"peak_moving_mg":peak_moving,"before":baseline,"after":world.get_diagnostics(),"rows":metrics}))
	if not await save_game():abort_run("Review save failure");return
	print("MPL_REVIEW_OK ",station," edits=",acted," peak moving=",peak_moving);get_tree().quit()

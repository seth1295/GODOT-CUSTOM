extends Node3D
## MazeWorld terrain interface. All public positions and bounds are in world metres.
signal terrain_modified(bounds: AABB, removed: bool)
signal chunks_modified(bounds: AABB, chunk_min: Vector3i, chunk_max: Vector3i)
signal surface_invalidated(bounds: AABB, change_kind: StringName)
var terrain: VoxelLodTerrain
var tool: VoxelTool
var spacing: float = 0.1
var depth: float = 12.0
var save_path: String
var image: Image
var height_start: float
var height_range: float
var last_edit_ms: float = 0.0
var edit_count: int = 0
var types: Dictionary = {}
var tracker: VoxelSaveCompletionTracker
var saving: bool = false
var pending_edits: bool = false

func _node(f: VoxelGraphFunction, kind: String) -> int:
	return f.create_node(types[kind],Vector2.ZERO)
func _binary(f: VoxelGraphFunction, kind: String, a: int, b: int = -1, val: float = 0.0) -> int:
	var id := _node(f,kind)
	f.add_connection(a,0,id,0)
	if b >= 0:
		f.add_connection(b,0,id,1)
	else:
		f.set_node_default_input(id,1,val)
	return id
func _generator(n: int) -> VoxelGeneratorGraph:
	var gen := VoxelGeneratorGraph.new()
	var f := gen.get_main_function()
	for i in range(f.get_node_type_count()):
		types[String(f.get_node_type_info(i)["name"])] = i
	var x := _node(f,"InputX")
	var y := _node(f,"InputY")
	var z := _node(f,"InputZ")
	var h := _node(f,"Image")
	f.set_node_param(h,0,image)
	f.add_connection(x,0,h,0)
	f.add_connection(z,0,h,1)
	var scaled := _binary(f,"Multiply",h,-1,height_range)
	var height := _binary(f,"Add",scaled,-1,height_start)
	var sdf := _binary(f,"Subtract",y,height)
	# Intersect height surface with a finite 200 m square and a flat bedrock datum.
	var nx := _binary(f,"Multiply",x,-1,-1.0)
	var nz := _binary(f,"Multiply",z,-1,-1.0)
	var px := _binary(f,"Subtract",x,-1,float(n-1))
	var pz := _binary(f,"Subtract",z,-1,float(n-1))
	var sides := _binary(f,"Max",_binary(f,"Max",nx,px),_binary(f,"Max",nz,pz))
	var bottom := _binary(f,"Subtract",_binary(f,"Multiply",y,-1,-1.0),-1,depth/spacing)
	var bounded := _binary(f,"Max",_binary(f,"Max",sdf,sides),bottom)
	var out := _node(f,"OutputSDF")
	f.add_connection(bounded,0,out,0)
	var result := gen.compile()
	print("GRAPH ",result)
	if not result.get("success",false):
		push_error("Native SDF graph compile failed: "+str(result))
		return null
	return gen

func configure(cm: int, depth_m: float, profile: String, reset: bool) -> bool:
	spacing = float(cm)/100.0
	depth = depth_m
	var info: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://voxel_heights.json"))
	var h: Dictionary = info[str(cm)]
	var n := int(h["size"])
	height_start = float(h["height_start"])
	height_range = float(h["height_range"])
	image = Image.create_from_data(n,n,false,Image.FORMAT_RF,FileAccess.get_file_as_bytes("res://height_%dcm.rf"%cm))
	if image.is_empty():
		push_error("Missing float heightfield")
		return false
	var generator := _generator(n)
	if generator == null:
		return false
	save_path = "user://mazeworld_%s_%dcm_%dmm.sqlite"%[profile,cm,roundi(depth*1000)]
	if reset:
		for suffix in ["","-wal","-shm","-journal"]:
			var path: String = save_path+str(suffix)
			if FileAccess.file_exists(path):
				var err := DirAccess.remove_absolute(ProjectSettings.globalize_path(path))
				if err != OK:
					push_error("Cannot reset "+path)
					return false
	var stream := VoxelStreamSQLite.new()
	stream.database_path = save_path
	stream.save_generator_output = false
	stream.set_key_cache_enabled(true)
	terrain = VoxelLodTerrain.new()
	terrain.name = "NativeTransvoxel"
	terrain.position = Vector3(-100,0,-100)
	terrain.scale = Vector3.ONE*spacing
	terrain.generator = generator
	terrain.stream = stream
	terrain.mesher = VoxelMesherTransvoxel.new()
	terrain.lod_count = 6
	terrain.lod_distance = 48.0
	terrain.mesh_block_size = 16
	terrain.generate_collisions = true
	terrain.collision_lod_count = 2
	terrain.collision_update_delay = 0
	terrain.collision_margin = 0.02/spacing
	terrain.collision_layer = 1
	terrain.collision_mask = 2
	terrain.threaded_update_enabled = true
	terrain.cache_generated_blocks = false
	terrain.view_distance = ceili(145.0/spacing)
	var margin: int = 32
	var low := -ceili(depth/spacing)-margin
	terrain.voxel_bounds = AABB(Vector3(-margin,low,-margin),Vector3(n+2*margin,ceili(10.0/spacing)-low+margin,n+2*margin))
	var mat := ShaderMaterial.new()
	mat.shader = preload("res://voxel_soil.gdshader")
	mat.set_shader_parameter("soil_albedo",preload("res://soil/dirt_diff_4k.jpg"))
	mat.set_shader_parameter("soil_normal",preload("res://soil/dirt_nor_gl_4k.jpg"))
	mat.set_shader_parameter("soil_roughness",preload("res://soil/dirt_rough_4k.jpg"))
	mat.set_shader_parameter("soil_ao",preload("res://soil/dirt_ao_4k.jpg"))
	terrain.material = mat
	add_child(terrain)
	tool = terrain.get_voxel_tool()
	tool.channel = VoxelBuffer.CHANNEL_SDF
	print("TERRAIN_READY ",cm,"cm depth=",depth," bounds=",terrain.voxel_bounds," save=",save_path)
	return true

func original_height(x: float,z: float) -> float:
	var p := Vector2((x+100.0)/spacing,(z+100.0)/spacing)
	var ix := clampi(floori(p.x),0,image.get_width()-2)
	var iz := clampi(floori(p.y),0,image.get_height()-2)
	var a := clampf(p.x-ix,0,1)
	var b := clampf(p.y-iz,0,1)
	var r := lerpf(lerpf(image.get_pixel(ix,iz).r,image.get_pixel(ix+1,iz).r,a),lerpf(image.get_pixel(ix,iz+1).r,image.get_pixel(ix+1,iz+1).r,a),b)
	return (r*height_range+height_start)*spacing

func sample_surface(origin: Vector3, direction: Vector3, distance: float) -> Dictionary:
	var q := PhysicsRayQueryParameters3D.create(origin,origin+direction.normalized()*distance,1)
	var hit := get_world_3d().direct_space_state.intersect_ray(q)
	if not hit.is_empty():
		return {"position":hit.position,"normal":hit.normal,"material_id":0}
	return {}

func apply_brush(center: Vector3, radius: float, remove: bool, protected_body: CharacterBody3D = null) -> bool:
	if saving or radius <= 0 or absf(center.x)+radius >= 100 or absf(center.z)+radius >= 100 or center.y-radius <= -depth or center.y+radius >= 8:
		return false
	if not remove and is_instance_valid(protected_body):
		var a := protected_body.global_position+Vector3.UP*0.34
		var b := protected_body.global_position+Vector3.UP*1.46
		if center.distance_to(Geometry3D.get_closest_point_to_segment(center,a,b)) <= radius+0.39:
			return false
	var v := terrain.to_local(center)
	var r := radius/spacing
	var pad := Vector3.ONE*(r+3.0)
	if not tool.is_area_editable(AABB(v-pad,pad*2.0)):
		return false
	tool.mode = VoxelTool.MODE_REMOVE if remove else VoxelTool.MODE_ADD
	tool.sdf_scale = 1.0
	tool.sdf_strength = 1.0
	var t := Time.get_ticks_usec()
	tool.do_sphere(v,r)
	last_edit_ms = float(Time.get_ticks_usec()-t)/1000.0
	edit_count += 1
	pending_edits = true
	var extra := Vector3.ONE*(radius+spacing*3.0)
	var bounds := AABB(center-extra,extra*2.0)
	terrain_modified.emit(bounds,remove)
	chunks_modified.emit(bounds,terrain.voxel_to_data_block_position(terrain.to_local(bounds.position),0),terrain.voxel_to_data_block_position(terrain.to_local(bounds.end),0))
	surface_invalidated.emit(bounds,&"removed" if remove else &"added")
	return true

func sdf_at(world: Vector3) -> float:
	return tool.get_voxel_f(Vector3i(terrain.to_local(world).round()))*spacing

func save_now() -> bool:
	if saving:
		while saving:
			await get_tree().process_frame
		return not pending_edits
	saving = true
	tracker = terrain.save_modified_blocks()
	while not tracker.is_complete() and not tracker.is_aborted():
		await get_tree().process_frame
	var success := not tracker.is_aborted()
	if success:
		pending_edits = false
	saving = false
	return success

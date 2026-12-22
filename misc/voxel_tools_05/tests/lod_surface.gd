extends SceneTree
## Actual Forward+ image-space crack probe + mixed-LOD mask coherence.
const Ground = preload("res://voxel_ground.gd")
func _initialize() -> void: run.call_deferred()
func run() -> void:
	if DisplayServer.get_name()=="headless":
		print("LOD_PROBE_REQUIRES_GPU");quit(2);return
	var g=Ground.new();root.add_child(g)
	if not g.configure(20,12.0,"05_lod",true):quit(2);return
	var t:VoxelLodTerrain=g.terrain
	var env:=WorldEnvironment.new()
	env.environment=Environment.new()
	env.environment.background_mode=Environment.BG_COLOR
	env.environment.background_color=Color(1,0,1)
	env.environment.ambient_light_source=Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color=Color.WHITE;env.environment.ambient_light_energy=0.8
	root.add_child(env)
	var viewer:=VoxelViewer.new();viewer.view_distance=ceili(145/g.spacing)
	viewer.position=Vector3(0,1,0);root.add_child(viewer)
	var cam:=Camera3D.new();cam.projection=Camera3D.PROJECTION_ORTHOGONAL;cam.size=55.0
	cam.rotation.x=-PI/2;cam.position=Vector3(0,40,0)
	root.add_child(cam);cam.current=true
	var target:=Time.get_ticks_usec()+20_000_000
	while Time.get_ticks_usec()<target:await process_frame
	var active:=0;var mismatches:=0;var mixed:=0;var masks:={}
	var queried:={}
	for lod in 4:
		var step:int=16<<lod
		for z in range(-35,36,2):
			for x in range(-35,36,2):
				var wy:float=g.original_height(x,z)
				var p:=Vector3i((t.to_local(Vector3(x,wy,z))/step).floor())
				for dy in [-1,0,1]:
					var q:=p+Vector3i(0,dy,0)
					var key:=str(lod)+":"+str(q)
					if queried.has(key):continue
					queried[key]=true
					var b:=t.debug_get_mesh_block_info(Vector3(q),lod)
					if not b.get("visual_active",false) or not b.get("meshed",false):continue
					active+=1
					var mask:int=b.transition_mask
					if mask!=int(b.recomputed_transition_mask):mismatches+=1
					if mask!=0:mixed+=1;masks[str(mask)]=int(masks.get(str(mask),0))+1
	var dir:=ProjectSettings.globalize_path("user://native05-results")
	DirAccess.make_dir_recursive_absolute(dir)
	await RenderingServer.frame_post_draw
	var im:=root.get_texture().get_image()
	var save_error:=im.save_png(dir+"/mixed-lod-overhead.png")
	var magenta:=0
	# Only the central half; the entire projected region lies strictly inside the original 200 m pad.
	for y in range(im.get_height()/4,3*im.get_height()/4):
		for x in range(im.get_width()/4,3*im.get_width()/4):
			var c:=im.get_pixel(x,y)
			if c.r>0.65 and c.b>0.65 and c.g<0.25:magenta+=1
	cam.position.x=2000
	await RenderingServer.frame_post_draw
	await RenderingServer.frame_post_draw
	var clear_image:=root.get_texture().get_image()
	var clear:=clear_image.get_pixel(clear_image.get_width()/2,clear_image.get_height()/2)
	var calibrated:=clear.r>0.65 and clear.b>0.65 and clear.g<0.25
	print("NATIVE05_LOD ",JSON.stringify({"probed_active_blocks":active,"transition_blocks":mixed,"mask_mismatch":mismatches,
		"transition_masks":masks,"background_pixels":magenta,"detector_calibrated":calibrated,"png":save_error}))
	quit(0 if mixed>0 and mismatches==0 and calibrated and magenta==0 and save_error==OK else 1)


extends Node
var world
var ground
var player
var phase: Label
var root_dir := "user://native05-results"
func tick(n: int) -> void:
	for i in range(n):
		await get_tree().physics_frame
func capture(name: String) -> void:
	await RenderingServer.frame_post_draw
	var error:=get_viewport().get_texture().get_image().save_png(root_dir+"/Review_"+name+".png")
	print("DEMO CAPTURE ",name," ",error)
func aim_at(x: float,z: float) -> bool:
	var h: Dictionary=ground.sample_surface(Vector3(x,4,z),Vector3.DOWN,16)
	if h.is_empty(): return false
	player.camera.look_at(h.position,Vector3.UP)
	return true
func wait_spawn() -> bool:
	var deadline:=Time.get_ticks_msec()+30000
	while Time.get_ticks_msec()<deadline:
		await get_tree().physics_frame
		if player.armed and player.is_on_floor(): return true
	return false
func run(w,_kind):
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(root_dir))
	world=w
	ground=w.ground
	player=w.player
	var hud:=CanvasLayer.new()
	add_child(hud)
	phase=Label.new()
	phase.position=Vector2(16,75)
	phase.add_theme_color_override("font_shadow_color",Color.BLACK)
	phase.add_theme_constant_override("shadow_offset_x",2)
	phase.add_theme_constant_override("shadow_offset_y",2)
	hud.add_child(phase)
	phase.text="MazeWorld  |  original hydraulically eroded ground"
	if not await wait_spawn():
		get_tree().quit(1)
		return
	player.camera.rotation.x=-0.20
	await tick(60)
	await capture("Original")
	player.auto_move=Vector2(0,-1)
	await tick(35)
	player.auto_move=Vector2.ZERO
	await tick(15)
	var x:float=player.global_position.x+0.5
	var z:float=player.global_position.z-1.05
	phase.text="Shovel: left mouse / remove soil"
	for i in range(3):
		if aim_at(x+float(i)*0.12,z):
			player.start_swing(true)
			await tick(32)
	await capture("ShovelHole")
	await tick(24)
	phase.text="Shovel: right mouse / deposit soil"
	for i in range(2):
		if aim_at(x+float(i)*0.12,z):
			player.start_swing(false)
			await tick(32)
	await capture("ShovelFill")
	await tick(30)
	phase.text="Development volume test: create a cross-chunk trench"
	player.global_position=Vector3(-2.0,3,1.6)
	player.velocity=Vector3.ZERO
	player.armed=false
	await wait_spawn()
	var base:float=ground.original_height(-2,1.6)
	var view:=Camera3D.new()
	view.fov=74
	world.add_child(view)
	view.global_position=Vector3(-5.0,2.6,5.2)
	view.look_at(Vector3(-2.1,base-0.5,1.6),Vector3.UP)
	view.current=true
	player.shovel.visible=false
	for j in range(3):
		for i in range(5):
			ground.apply_brush(Vector3(-3.0+float(i)*0.45,base-0.35-float(j)*0.60,1.6),0.78,true)
			await tick(4)
	await tick(60)
	await capture("Trench")
	phase.text="Development volume test: underground tunnel with intact roof"
	var cy:=base-2.25
	for i in range(11):
		ground.apply_brush(Vector3(-2.25+float(i)*0.40,cy,1.6),1.30,true)
		await tick(3)
	await tick(50)
	player.global_position=Vector3(-2.15,cy-1.08,1.6)
	player.velocity=Vector3.ZERO
	player.armed=true
	player.rotation.y=-PI/2
	player.camera.rotation=Vector3.ZERO
	player.camera.fov=88
	player.camera.current=true
	player.shovel.visible=true
	view.queue_free()
	await tick(40)
	phase.text="First-person: walk into the excavated tunnel"
	await capture("TunnelEntrance")
	player.auto_move=Vector2(0,-1)
	await tick(54)
	player.auto_move=Vector2.ZERO
	await tick(15)
	# Turn back toward the entrance, making the passage and roof visible.
	for i in range(45):
		player.rotate_y(PI/45.0)
		await tick(1)
	await tick(30)
	await capture("TunnelInterior")
	phase.text="Actual voxel geometry and collision; no static heightfield"
	await tick(60)
	await ground.save_now()
	print("DEMO COMPLETE edits=",ground.edit_count)
	get_tree().quit()

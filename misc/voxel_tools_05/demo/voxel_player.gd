extends CharacterBody3D
var ground
var camera: Camera3D
var shovel: Node3D
var armed := false
var jump_held := false
var swing: float = -1.0
var removing := true
var did_contact := false
var reach := 2.8
var brush_radius := 0.19
var interval := 0.42
var contact_at := 0.15
var last_result := ""
var automated := false
var auto_move := Vector2.ZERO
var auto_sprint := false
var auto_jump := false

func setup(g) -> void:
	ground = g
	name = "Player"
	collision_layer = 2
	collision_mask = 1
	floor_snap_length = 0.24
	floor_max_angle = deg_to_rad(48)
	var collider := CollisionShape3D.new()
	var capsule := CapsuleShape3D.new()
	capsule.radius = 0.34
	capsule.height = 1.8
	collider.shape = capsule
	collider.position.y = 0.9
	add_child(collider)
	camera = Camera3D.new()
	camera.position.y = 1.62
	camera.fov = 76
	camera.near = 0.035
	camera.far = 350
	add_child(camera)
	var lamp := SpotLight3D.new()
	lamp.light_energy = 0.65
	lamp.spot_range = 9.0
	lamp.spot_angle = 58
	lamp.shadow_enabled = false
	camera.add_child(lamp)
	var viewer := VoxelViewer.new()
	viewer.view_distance = ceili(145.0/ground.spacing)
	add_child(viewer)
	shovel = preload("res://voxel_shovel.gd").new()
	camera.add_child(shovel)
	shovel.position = Vector3(0.38,-0.42,-0.85)
	shovel.rotation_degrees = Vector3(102,0,-20)
	if not OS.get_cmdline_user_args().any(func(a): return a.begins_with("--qa=")):
		Input.mouse_mode = Input.MOUSE_MODE_CAPTURED

func _unhandled_input(event: InputEvent) -> void:
	if automated: return
	if event is InputEventKey and event.pressed and not event.echo and event.physical_keycode == KEY_ESCAPE:
		Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	if event is InputEventMouseButton and event.pressed and Input.mouse_mode != Input.MOUSE_MODE_CAPTURED:
		Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
		get_viewport().set_input_as_handled()
	if event is InputEventMouseMotion and Input.mouse_mode == Input.MOUSE_MODE_CAPTURED:
		rotate_y(-event.relative.x*0.0022)
		camera.rotation.x = clampf(camera.rotation.x-event.relative.y*0.0022,-1.50,1.50)

func start_swing(remove: bool) -> void:
	if swing >= 0.0:
		return
	swing = 0.0
	removing = remove
	did_contact = false

func _contact() -> void:
	var hit: Dictionary = ground.sample_surface(camera.global_position,-camera.global_basis.z,reach)
	if hit.is_empty():
		last_result = "No ground in reach"
		return
	var center: Vector3 = hit.position+hit.normal*(-0.055 if removing else 0.045)
	var success: bool = ground.apply_brush(center,brush_radius,removing,self)
	last_result = ("Dug" if removing else "Filled") if success else "Not editable / occupied"

func _physics_process(delta: float) -> void:
	if not armed:
		var hit: Dictionary = ground.sample_surface(global_position+Vector3.UP*0.2,Vector3.DOWN,depth_for_spawn())
		if not hit.is_empty():
			global_position.y = hit.position.y+0.12
			armed = true
		return
	var captured := Input.mouse_mode == Input.MOUSE_MODE_CAPTURED
	var input := Vector2.ZERO
	if automated:
		input = auto_move
	elif captured:
		input = Vector2(float(Input.is_physical_key_pressed(KEY_D))-float(Input.is_physical_key_pressed(KEY_A)),float(Input.is_physical_key_pressed(KEY_S))-float(Input.is_physical_key_pressed(KEY_W)))
	var speed := 5.8 if (auto_sprint if automated else Input.is_physical_key_pressed(KEY_SHIFT)) else 3.4
	var dir := global_basis*Vector3(input.x,0,input.y).normalized()
	velocity.x = move_toward(velocity.x,dir.x*speed,delta*26)
	velocity.z = move_toward(velocity.z,dir.z*speed,delta*26)
	var jump := auto_jump if automated else (captured and Input.is_physical_key_pressed(KEY_SPACE))
	if is_on_floor():
		if jump and not jump_held:
			velocity.y = 4.5
		else:
			velocity.y = -0.3
	else:
		velocity.y -= 9.81*delta
	jump_held = jump
	move_and_slide()
	if global_position.y < -ground.depth-4 or absf(global_position.x)>105 or absf(global_position.z)>105:
		global_position = Vector3(0,3,0)
		armed = false
		velocity = Vector3.ZERO
	if swing < 0.0 and captured and not automated:
		if Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT):
			start_swing(true)
		elif Input.is_mouse_button_pressed(MOUSE_BUTTON_RIGHT):
			start_swing(false)
	if swing >= 0.0:
		swing += delta
		var a := sin(clampf(swing/interval,0,1)*PI)
		shovel.rotation_degrees = Vector3(102-49*a,-10*a,-20+12*a)
		shovel.position = Vector3(0.38-0.14*a,-0.42-0.07*a,-0.85-0.20*a)
		if not did_contact and swing >= contact_at:
			did_contact = true
			_contact()
		if swing >= interval:
			swing = -1.0

func depth_for_spawn() -> float:
	return ground.depth+8

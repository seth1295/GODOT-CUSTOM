extends Node3D
const GroundScript = preload("res://voxel_ground.gd")
const PlayerScript = preload("res://voxel_player.gd")
var ground
var player
var cm: int = 10
var depth: float = 12.0
var profile := "play"
var reset := false
var closing := false
var label: Label
var elapsed := 0.0
var autosave_elapsed := 0.0
var qa := ""
func _ready() -> void:
	for arg in OS.get_cmdline_user_args():
		if arg.begins_with("--voxel-cm="): cm=int(arg.get_slice("=",1))
		if arg.begins_with("--depth-m="): depth=float(arg.get_slice("=",1))
		if arg == "--reset-terrain": reset=true
		if arg.begins_with("--qa="): qa=arg.get_slice("=",1)
	if not cm in [10,20,25] or depth<4 or depth>40:
		push_error("Use 10, 20 or 25 cm; depth 4-40 m")
		get_tree().quit(2)
		return
	if qa != "": profile="demo" if qa=="demo" else "qa"
	get_tree().auto_accept_quit=false
	ground=GroundScript.new()
	ground.name="EditableGround"
	add_child(ground)
	if not ground.configure(cm,depth,profile,reset):
		get_tree().quit(3)
		return
	player=PlayerScript.new()
	player.setup(ground)
	player.position=Vector3(0,3,0)
	player.automated=qa!=""
	add_child(player)
	player.camera.current=true
	var hud:=CanvasLayer.new()
	add_child(hud)
	label=Label.new()
	label.position=Vector2(16,12)
	label.add_theme_color_override("font_shadow_color",Color.BLACK)
	label.add_theme_constant_override("shadow_offset_x",1)
	label.add_theme_constant_override("shadow_offset_y",1)
	hud.add_child(label)
	var cross:=Label.new()
	cross.text="+"
	cross.horizontal_alignment=HORIZONTAL_ALIGNMENT_CENTER
	cross.vertical_alignment=VERTICAL_ALIGNMENT_CENTER
	cross.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	cross.mouse_filter=Control.MOUSE_FILTER_IGNORE
	hud.add_child(cross)
	if qa!="":
		var tester=load("res://voxel_demo.gd" if qa=="demo" else "res://voxel_qa.gd").new()
		add_child(tester)
		tester.run(self,qa)
func _process(delta: float) -> void:
	if not is_instance_valid(player): return
	elapsed+=delta
	autosave_elapsed+=delta
	if elapsed>=0.2:
		elapsed=0
		label.text="%d cm | WASD / Shift / Space | LMB dig / RMB fill | Esc cursor | F5 save\n%s | %d FPS%s"%[cm,player.last_result,Engine.get_frames_per_second()," | loading ground" if not player.armed else ""]
	if autosave_elapsed>=5 and ground.pending_edits and not ground.saving and qa=="":
		autosave_elapsed=0
		ground.save_now()
func _unhandled_key_input(event: InputEvent) -> void:
	if event is InputEventKey and event.pressed and not event.echo and event.physical_keycode==KEY_F5:
		ground.save_now()
func _notification(what: int) -> void:
	if what==NOTIFICATION_WM_CLOSE_REQUEST and not closing:
		closing=true
		if is_instance_valid(player): player.armed=false
		if is_instance_valid(ground):
			var ok: bool=await ground.save_now()
			if not ok:
				closing=false
				push_error("Save failed; refusing automatic close")
				return
		get_tree().quit()

extends SceneTree
func _initialize():
	call_deferred("run_clock")

func run_clock() -> void:
	var w := AtmosphereWeather.new()
	var n := AtmosphereClock.new()
	n.weather = w
	n.time_scale = 2.0
	root.add_child(n)
	var initial := w.elapsed
	for i in range(8):
		await physics_frame
	var moved := w.elapsed - initial
	var rate := Engine.physics_ticks_per_second
	n.set_physics_process_internal(false)
	var stop := w.elapsed
	for i in range(4):
		await physics_frame
	var ok := moved >= 2.0*6.0/rate and moved <= 2.0*9.0/rate and is_equal_approx(stop,w.elapsed)
	print("Native clock advance/sleep: ",moved," s; paused elapsed ",w.elapsed)
	quit(0 if ok else 1)

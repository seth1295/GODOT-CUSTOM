extends SceneTree
func _initialize():
	var ocean = ClassDB.instantiate("MinamoOcean")
	if ocean == null or not ocean.configure(256,true,1337):
		quit(1)
		return
	var swell = PackedVector3Array([Vector3(.22,55,deg_to_rad(120))])
	if not ocean.add_weather(0,5,20000,deg_to_rad(100),swell) or not ocean.add_weather(60,15,120000,1.0,swell):
		quit(2)
		return
	var probes = PackedVector3Array([Vector3.ZERO,Vector3(2,-10,1)])
	var before = ocean.sample_batch(probes,10.)
	var later = ocean.sample_batch(probes,1000000.)
	var replay = ocean.sample_batch(probes,10.)
	if before.size()!=2 or before!=replay or before==later or not later[0].normal.is_finite() or before[1].submergence<5:
		quit(3)
		return
	print("PASS native replay ",before[0])
	quit(0)

extends SceneTree
func _initialize():
	var host=load("res://ocean_session.gd").new()
	var peer=load("res://ocean_session.gd").new()
	var swell=PackedVector3Array([Vector3(.22,55,deg_to_rad(120)),Vector3(.31,160,.13)])
	if not host.configure(1337,true,600,60) or not host.add("key",[0.,5.,20000.,deg_to_rad(100),swell]) or not host.add("key",[60.,15.,120000.,1.,swell]):
		quit(1)
		return
	if not host.add("medium",[Vector2(.1,.05),1025.]) or not host.add("storm",[Vector2(-10.,0.),Vector2(1.,0.),120.,.08,1.,.8]) or not host.add("packet",[Vector2.ZERO,9.8,1.,.3,2.,.4,3.]):
		quit(2)
		return
	if not peer.restore(host.snapshot()) or peer.apply_event(5,"packet",host.history.actions.back()[2]) or peer.seconds(1200)!=10.:
		quit(3)
		return
	var probes=PackedVector3Array([Vector3.ZERO,Vector3(2,-10,1)])
	var before=host.ocean.sample_batch(probes,host.seconds(1200))
	var later=host.ocean.sample_batch(probes,1000000.)
	var replay=host.ocean.sample_batch(probes,10.)
	var remote=peer.ocean.sample_batch(probes,peer.seconds(1200))
	if before.size()!=2 or before!=replay or before!=remote or before==later or not later[0].normal.is_finite() or before[1].submergence<5 or before[0].rain<.79:
		quit(4)
		return
	print("PASS native replay, duplicate rejection and local snapshot sync ",before[0])
	quit(0)

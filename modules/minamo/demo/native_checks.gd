extends SceneTree
# Offline validation only. Readback is forbidden in runtime physics.
var script_result=0
var lengths=[250.,37.,7.3,1861.]
var report=[]
func _initialize():
	RenderingServer.call_on_render_thread(run_tests)

func sample_layer(layer,n,loc,c):
	var p=loc*(float(n)/lengths[c])-Vector2(.5,.5)
	var base=Vector2i(floor(p.x),floor(p.y))
	var f=p-Vector2(base)
	var weights=[]
	for q in [f.x,f.y]:
		var a=1.-q
		if c==2:
			weights.append([a*a*a/6.,(4.-6.*q*q+3.*q*q*q)/6.,(4.-6.*a*a+3.*a*a*a)/6.,q*q*q/6.])
		else:
			weights.append([a,q])
	if c==2:
		base-=Vector2i.ONE
	var result=Vector3.ZERO
	for y in weights[1].size():
		for x in weights[0].size():
			var index=(((base.y+y)&(n-1))*n+((base.x+x)&(n-1)))*4
			result+=Vector3(layer[index],layer[index+1],layer[index+2])*weights[0][x]*weights[1][y]
	return result

func check_spectrum(n,extended):
	var ocean=ClassDB.instantiate("MinamoOcean")
	if ocean==null or not ocean.configure(n,extended,1337):
		return false
	var swell=PackedVector3Array([Vector3(.22,55,deg_to_rad(120))])
	if not ocean.add_weather(0.,5.,20000.,deg_to_rad(100),swell) or not ocean.add_weather(300.,5.3,28000.,2.3,swell) or not ocean.gpu_init():
		return false
	var worst=0.
	var checked=0
	for t in ([0.,1.5,127.99,128.01,7200.,1000000.] if n==256 else [2.5]):
		ocean.gpu_step(t)
		var layers=[]
		for c in (4 if extended else 3):
			var raw=ocean.inspect_layer(c)
			if raw.size()!=16*n*n:
				ocean.gpu_release()
				return false
			layers.append(raw.to_float32_array())
		var probes=PackedVector3Array()
		for i in 72:
			probes.append(Vector3(8.7*cos(5.*i),0.,12.*sin(i*2.)))
		var samples=ocean.sample_batch(probes,t)
		for i in probes.size():
			var s=samples[i]
			var coord=Vector2(probes[i].x-s.displacement.x,probes[i].z-s.displacement.z)
			var d=Vector3.ZERO
			for j in layers.size():
				d+=sample_layer(layers[j],n,coord,j)
			if not d.is_finite() or not s.displacement.is_finite():
				ocean.gpu_release()
				return false
			# Horizontal inversion is ambiguous in a folded breaking crest.
			# Filter by solver residual and report coverage separately.
			if s.residual_m<.00005:
				worst=max(worst,d.distance_to(s.displacement))
				checked+=1
	ocean.gpu_release()
	report.append(["grid",n,"extended",extended,"points",checked,"max_error_m",worst])
	return checked>=(350 if n==256 else 50) and worst<.002

func run_tests():
	for n in [64,128,256,512]:
		if not check_spectrum(n,n==256):
			script_result=1
	print("Native GPU vs world sample checks ",report)
	quit.call_deferred(script_result)

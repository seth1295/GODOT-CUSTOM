extends SceneTree
const Oracle=preload("res://tests/lab_weather_reference.gd")
const Island=preload("res://Island.gd")
var failed:=0
var compared:=0
func expect(ok:bool, label:String):
	if not ok:
		failed+=1
		if failed<=10: printerr(label)
func compare(a:Dictionary,b:Dictionary,tag:String):
	expect(a.size()==b.size(),tag+" size")
	for k in a:
		compared+=1
		if not b.has(k):
			expect(false, tag+" missing "+k)
		elif a[k] is Vector3:
			expect((a[k] as Vector3).distance_to(b[k]) <= 0.00005*maxf(1.0,(a[k] as Vector3).length()), tag+" "+k)
		else:
			expect(absf(float(a[k])-float(b[k])) <= 0.000005*maxf(1.0,absf(float(b[k]))),tag+" "+k)
func _initialize():
	var a=AtmosphereWeather.new()
	var b=Oracle.new()
	for w in [a,b]:
		w.terrain=Island.height
		w.coast_provider=Island.coast
	for test_seed in [-17,49123,8241]:
		for w in [a,b]: w.configure_seed(test_seed)
		for lat in [-70,-17,0,51,70]:
			for hour in [0.0,5.85,12.0,18.3]:
				for w in [a,b]:
					w.latitude=lat
					w.utc=1797890400.0+hour*3600.0
					w.target_severity=0.87
					w.advance(1.0/60.0)
				var ac=a.celestial()
				var bc=b.celestial()
				compare(ac,bc,"celestial")
				for p in [Vector3(0,0,0),Vector3(4500,212,-3000),Vector3(1200,4900,1800),Vector3(-6000,400,6000)]:
					compare(a.sample(p,ac),b.sample(p,bc),"weather")
	var p=Vector3(110,900,-250)
	var w_before=a.sample(p)
	for q in range(3):
		var params=a.shader_parameters(p,q,0.0)
		expect(params["quality"]==q and a.sample(p)==w_before,"quality changed simulation")
	var im=a.make_weather_map(Vector2.ZERO,Vector2(32000,32000),3)
	expect(im!=null and im.get_size()==Vector2i(3,3),"weather map")
	for s in [AtmosphereWeather.PASS_SKY,AtmosphereWeather.PASS_CLOUD_DEPTH,AtmosphereWeather.PASS_TERRAIN]:
		var shader=a.make_shader(s)
		expect(shader!=null and shader.code.find("void ")>=0 and shader.code.find("res://")==-1,"export shader is not self-contained")
	var tmp="user://native09_roundtrip.tres"
	expect(ResourceSaver.save(a,tmp)==OK,"save state")
	var restored=ResourceLoader.load(tmp,"AtmosphereWeather",ResourceLoader.CACHE_MODE_IGNORE)
	expect(restored is AtmosphereWeather,"load state")
	if restored is AtmosphereWeather:
		restored.terrain=Island.height
		restored.coast_provider=Island.coast
		restored.advance(60.0)
		a.advance(60.0)
		compare(restored.sample(p),a.sample(p),"restored replay")
	print("Native parity: ",compared," component/field comparisons, failures=",failed)
	quit(1 if failed else 0)

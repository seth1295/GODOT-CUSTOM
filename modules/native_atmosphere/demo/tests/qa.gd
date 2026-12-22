extends SceneTree
const Weather = AtmosphereWeather
const Island = preload("res://Island.gd")
var passed: int=0
var failed: int=0
func check(ok: bool,title: String) -> void:
	if ok:
		passed+=1
		print("PASS ",title)
	else:
		failed+=1
		printerr("FAIL ",title)
func _initialize() -> void:
	var a=Weather.new()
	var b=Weather.new()
	a.terrain=Island.height
	b.terrain=Island.height
	a.coast_provider=Island.coast
	b.coast_provider=Island.coast
	var pos:=Vector3(1000,700,1000)
	check(a.sample(pos)==b.sample(pos),"same seed, time, position gives identical output")
	b.configure_seed(a.seed+1)
	check(a.sample(pos)!=b.sample(pos),"distinct seed changes field")
	var c: Dictionary=a.celestial()
	check(is_equal_approx(Vector3(c.sun_direction).length(),1.0) and is_equal_approx(Vector3(c.moon_direction).length(),1.0),"normalized celestial vectors")
	check(float(c.moon_fraction)>=0 and float(c.moon_fraction)<=1,"lunar fraction bounded")
	a.latitude=0.0
	a.longitude=0.0
	a.utc=1710936000.0
	check(Vector3(a.celestial().sun_direction).y>0.98,"equatorial equinox noon solar elevation")
	a.latitude=70.0
	a.utc=1718971200.0
	check(float(a.celestial().day_length_h)>23.5,"polar summer day length")
	a.utc=1734782400.0
	check(float(a.celestial().day_length_h)<0.5,"polar winter day length")
	a.latitude=-17.0
	a.longitude=145.0
	a.utc=1797890400.0
	var low: Dictionary=a.sample(Vector3(10000,100,10000))
	var high: Dictionary=a.sample(Vector3(10000,1100,10000))
	check(float(high.pressure_hpa)<float(low.pressure_hpa),"hydrostatic pressure falls with elevation")
	check(absf(float(low.temperature_c)-float(high.temperature_c)-6.5)<0.001,"temperature lapse rate is 6.5 K/km")
	a.severity=0.0
	a.target_severity=1.0
	a.advance(300.0)
	check(a.severity>0.0 and a.severity<1.0,"weather transition continuous, not instant")
	check(is_equal_approx(a.severity,1.0-exp(-1.0)),"weather relaxation law")
	a.severity=0.0
	var clear_total: float=0.0
	var storm_total: float=0.0
	var min_rain: float=INF
	var max_rain: float=0.0
	var bounded: bool=true
	for z in range(-8000,8001,1000):
		for x in range(-8000,8001,1000):
			a.severity=0.0
			var point:=Vector3(x,maxf(0.0,Island.height(x,z)),z)
			clear_total+=float(a.sample(point).rain_mm_h)
			a.severity=1.0
			var sample: Dictionary=a.sample(point)
			var rate: float=sample.rain_mm_h
			storm_total+=rate
			min_rain=minf(min_rain,rate)
			max_rain=maxf(max_rain,rate)
			bounded=bounded and rate>=0.0 and float(sample.relative_humidity)>=0.0 and float(sample.relative_humidity)<=1.0 and float(sample.cloud_coverage)>=0.0 and float(sample.cloud_coverage)<=1.0 and float(sample.visibility_m)>0.0
	check(bounded,"289 grid positions: bounded humidity, cloud, precipitation and visibility")
	check(storm_total>clear_total+10.0,"storm produces more rainfall than clear regime")
	check(max_rain-min_rain>1.0,"spatial variation in rainfall")
	a.terrain=func(x: float,z: float): return x*0.25
	var up: Dictionary=a.sample(Vector3(0,100,0))
	a.terrain=func(x: float,z: float): return -x*0.25
	var down: Dictionary=a.sample(Vector3(0,100,0))
	check(float(up.rain_mm_h)>float(down.rain_mm_h),"windward terrain wetter than leeward slope")
	print("RESULT: ",passed," passed; ",failed," failed")
	quit(0 if failed==0 else 1)

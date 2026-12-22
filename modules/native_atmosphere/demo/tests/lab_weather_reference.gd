extends RefCounted

# World units: metres. +X east, -Z north, Y up. UTC simulation time.
var seed: int = 49123
var latitude: float = -17.0
var longitude: float = 145.0
var utc: float = 1797890400.0
var elapsed: float = 0.0
var severity: float = 0.35
var target_severity: float = 0.35
var tropical: bool = true
var fog_bias: float = 0.0
var rain_scale: float = 1.0
var advection: Vector2 = Vector2.ZERO
var terrain: Callable
# Optional coast provider returns (inland east, signed inland distance in m, inland south).
var coast_provider: Callable
var noise: FastNoiseLite = FastNoiseLite.new()

func _init() -> void:
	configure_seed(seed)

func configure_seed(value: int) -> void:
	seed = value
	noise.seed = value
	noise.frequency = 0.00025
	noise.fractal_octaves = 3

func advance(seconds: float) -> void:
	if seconds < 0.0:
		return
	var new_severity: float=lerpf(severity,target_severity,1.0-exp(-seconds/300.0))
	var heading: float=0.5+0.5*sin((elapsed+seconds*0.5)/17000.0+float(seed%71))
	advection+=Vector2(cos(heading),sin(heading))*(3.0+12.0*(severity+new_severity)*0.5)*seconds
	utc += seconds
	elapsed += seconds
	severity = new_severity

func height_at(x: float, z: float) -> float:
	return float(terrain.call(x,z)) if terrain.is_valid() else 0.0

func celestial() -> Dictionary:
	var days: float = utc / 86400.0 - 10957.5
	var g: float = deg_to_rad(fposmod(357.529 + 0.98560028*days,360.0))
	var l: float = deg_to_rad(fposmod(280.459 + 0.98564736*days + 1.915*sin(g)+0.020*sin(2.0*g),360.0))
	var ob: float = deg_to_rad(23.439-0.00000036*days)
	var ra: float = atan2(cos(ob)*sin(l),cos(l))
	var dec: float = asin(sin(ob)*sin(l))
	var lst: float = deg_to_rad(fposmod(280.46061837+360.98564736629*days+longitude,360.0))
	var h: float = lst-ra
	var lat: float = deg_to_rad(latitude)
	var sun: Vector3 = Vector3(-cos(dec)*sin(h),sin(lat)*sin(dec)+cos(lat)*cos(dec)*cos(h),-(cos(lat)*sin(dec)-sin(lat)*cos(dec)*cos(h))).normalized()
	# Low-order geocentric lunar orbit; no parallax/perturbations.
	var lm: float = deg_to_rad(fposmod(218.316+13.176396*days+6.289*sin(deg_to_rad(fposmod(134.963+13.064993*days,360.0))),360.0))
	var bm: float = deg_to_rad(5.128*sin(deg_to_rad(fposmod(93.272+13.229350*days,360.0))))
	var mr: float = atan2(sin(lm)*cos(ob)-tan(bm)*sin(ob),cos(lm))
	var md: float = asin(sin(bm)*cos(ob)+cos(bm)*sin(ob)*sin(lm))
	var mh: float = lst-mr
	var moon: Vector3 = Vector3(-cos(md)*sin(mh),sin(lat)*sin(md)+cos(lat)*cos(md)*cos(mh),-(cos(lat)*sin(md)-sin(lat)*cos(md)*cos(mh))).normalized()
	var day_length: float = 24.0*acos(clampf(-tan(lat)*tan(dec),-1.0,1.0))/PI
	var season: float = sin(l)*signf(latitude)
	return {"sun_direction":sun,"moon_direction":moon,"moon_fraction":0.5*(1.0-sun.dot(moon)),"solar_elevation_deg":rad_to_deg(asin(sun.y)),"solar_azimuth_deg":fposmod(rad_to_deg(atan2(sun.x,-sun.z)),360.0),"day_length_h":day_length,"season":season,"utc_unix_s":utc}

func sample(world: Vector3, cel: Dictionary = {}) -> Dictionary:
	if cel.is_empty():
		cel = celestial()
	var x: float = world.x
	var z: float = world.z
	var ground: float = height_at(x,z)
	var alt: float = maxf(world.y,ground)
	var sun: Vector3 = cel.sun_direction
	var day: float = maxf(0.0,sun.y)
	var s: float = severity
	var heading: float = 0.5+0.5*sin(elapsed/17000.0+float(seed%71))
	var mean: Vector2 = Vector2(cos(heading),sin(heading))*(3.0+19.0*s)
	var up: Vector2 = mean.normalized()
	var slope: Vector2 = Vector2(height_at(x+100.0,z)-height_at(x-100.0,z),height_at(x,z+100.0)-height_at(x,z-100.0))/200.0
	var coast_data: Vector3 = coast_provider.call(x,z) if coast_provider.is_valid() else Vector3(-Vector2(x,z).normalized().x,ground*20.0,-Vector2(x,z).normalized().y)
	var coast: float = exp(-absf(coast_data.y)/2500.0)
	var marine: float = 1.0 if ground<0.0 else coast
	var inland: Vector2 = Vector2(coast_data.x,coast_data.z).normalized()
	mean += inland*coast*4.0*(2.0*day-0.5)
	var lift: float = maxf(0.0,slope.dot(up))
	var shadow: float = maxf(0.0,-slope.dot(up))
	var shelter: float = exp(-2.0*shadow*exp(-maxf(0.0,alt-ground)/300.0))
	mean *= shelter*(1.0+0.12*log(1.0+maxf(0.0,alt-ground)/100.0))
	var adv: Vector2 = Vector2(x,z)-advection
	var n: float = noise.get_noise_2d(adv.x,adv.y)
	var front: float = 0.5+0.5*sin((adv.x*0.8+adv.y*0.6)/4400.0+float(seed%13))
	var temp: float = (26.0 if tropical else 13.0)+float(cel.season)*(2.0 if tropical else 9.0)+(day-0.35)*lerpf(7.0,2.0,marine)-0.0065*alt-3.0*s
	var humidity: float = clampf(0.43+0.26*marine+0.34*s+0.22*n+0.12*front+0.35*lift-0.22*shadow+0.00012*minf(alt,1500.0)-0.00012*maxf(0.0,alt-2200.0),0.08,1.0)
	var pressure: float = (1016.0-28.0*s-6.0*front+3.0*n)*exp(-9.80665*alt/(287.05*(temp+273.15)))
	var cloud: float = clampf((humidity-0.70)*0.95+0.92*s+0.20*n-0.10,0.0,1.0)
	var rain: float = maxf(0.0,cloud-0.55)*maxf(0.0,humidity-0.72)*280.0*smoothstep(0.40,0.95,s)*(1.0+2.0*lift)*rain_scale
	rain*=1.0-smoothstep(2200.0+2600.0*s,3300.0+2600.0*s,alt)
	var near_ground: float=exp(-maxf(0.0,alt-ground)/180.0)
	var valley: float=near_ground*maxf(0.0,0.35-day)*humidity*1.6
	var mountain: float=smoothstep(500.0,1200.0,ground)*near_ground*smoothstep(0.82,1.0,humidity)*0.7
	var fog: float=clampf(maxf(0.0,humidity-0.90)*5.0*near_ground+valley+mountain+rain/170.0+fog_bias,0.0,1.0)
	var gust: Vector2 = mean.normalized()*(1.0+8.0*s)*noise.get_noise_3d(x,z,elapsed*250.0)*2.0
	var wind: Vector3 = Vector3(mean.x,lift*mean.length()*0.25,mean.y)
	return {"temperature_c":temp,"relative_humidity":humidity,"pressure_hpa":pressure,"wind_mps":wind,"gust_mps":Vector3(gust.x,0.0,gust.y),"turbulence_mps":gust.length(),"rain_mm_h":rain,"cloud_coverage":cloud,"visibility_m":maxf(120.0,95000.0*exp(-5.0*fog-rain/22.0)),"fog":fog,"solar_irradiance_w_m2":1361.0*day*exp(-0.15/maxf(day,0.03))*(1.0-0.8*cloud),"season":cel.season,"utc_unix_s":utc}

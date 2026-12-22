class_name AtmosphereIsland
extends RefCounted

# Representative analytic test landform only; replace with terrain-provider callback.
static func height(x: float,z: float) -> float:
	var r: float = sqrt(pow(x/7200.0,2.0)+pow(z/5100.0,2.0))
	var island: float = maxf(0.0,1.0-r)
	var ridge: float = exp(-pow((x-1000.0)/2200.0,2.0)-pow((z+500.0)/1500.0,2.0))
	var west: float = exp(-pow((x+1900.0)/1750.0,2.0)-pow((z-350.0)/1100.0,2.0))
	var north: float = exp(-pow((x+300.0)/1800.0,2.0)-pow((z+2100.0)/1300.0,2.0))
	var foothills: float=90.0*sin(x/780.0)*sin(z/610.0)+45.0*sin((x+z)/320.0)*sin((x-z)/430.0)
	var gullies: float=130.0*absf(sin(x/310.0+z/720.0))*smoothstep(0.25,0.75,island)
	var shape: float = pow(island,1.45)*(290.0+1450.0*ridge+950.0*west+730.0*north+foothills-gullies)
	return shape-20.0

# Elliptical shore proxy for this test island; the reusable weather core accepts any provider.
static func coast(x: float,z: float) -> Vector3:
	var r: float = sqrt(pow(x/7200.0,2.0)+pow(z/5100.0,2.0))
	var inward: Vector2 = -Vector2(x/(7200.0*7200.0),z/(5100.0*5100.0)).normalized()
	return Vector3(inward.x,(0.87-r)*6000.0,inward.y)

extends RefCounted
# Port of the MIT Minamo sequence.js camera. Centripetal Catmull-Rom
# evaluated directly from position and look-at keys, in seconds.
const KEYS=[
[0,Vector3(-1.6,1.3,9),Vector3(2.2,0.5,23)],
[4,Vector3(-1.2,0.8,10.8),Vector3(2.4,0.4,23)],
[7,Vector3(-1,0.05,12.2),Vector3(2.5,0.1,23)],
[13,Vector3(-0.8,0,13.4),Vector3(2.5,-0.1,23)],
[16,Vector3(-0.6,-0.9,14.2),Vector3(2.5,-1.4,23)],
[19.5,Vector3(0.2,-1.5,15.5),Vector3(5,-1.2,22)],
[23,Vector3(0.6,-1.4,16.8),Vector3(6,3,26)],
[26,Vector3(0.4,-0.5,17.4),Vector3(2.6,0,23)],
[28.5,Vector3(0.3,0.03,17.8),Vector3(2.6,0.1,23)],
[32,Vector3(0.2,0.5,18),Vector3(2.6,0.45,23)],
[37,Vector3(0,0.75,18.2),Vector3(2.6,0.55,23)],
]
var lag=0.
func point(k,i,t):
	var b=KEYS[i][k]
	var c=KEYS[i+1][k]
	var a=KEYS[i-1][k] if i>0 else 2.*b-c
	var d=KEYS[i+2][k] if i+2<KEYS.size() else 2.*c-b
	var u=sqrt(a.distance_to(b))
	var v=sqrt(b.distance_to(c))
	var w=sqrt(c.distance_to(d))
	var m=v*((b-a)/u-(c-a)/(u+v)+(c-b)/v)
	var n=v*((c-b)/v-(d-b)/(v+w)+(d-c)/w)
	return b+(m+(3.*(c-b)-2.*m-n+(2.*(b-c)+m+n)*t)*t)*t

func apply(camera,t,dt,ocean):
	var i=0
	while i<KEYS.size()-2 and t>KEYS[i+1][0]:
		i+=1
	var f=clampf(float(t-KEYS[i][0])/(KEYS[i+1][0]-KEYS[i][0]),0.,1.)
	f=.5*f+.5*f*f*(3.-2.*f)
	var pos=point(1,i,f)
	camera.position=pos
	camera.look_at(point(2,i,f))
	if abs(pos.y)<2. and ocean!=null:
		var height=ocean.sample_batch(PackedVector3Array([pos]),t)[0].height
		lag=lerpf(lag,height,1.-exp(-dt/.35))
		camera.position.y+=lag*exp(-abs(pos.y)/.8)*.85

extends Node3D
var effect
var ocean
var cam=Camera3D.new()
var water=MeshInstance3D.new()
var mat=ShaderMaterial.new()
var tex=[]
var t=0.0
var frame=0
var ready_to_run=false
var args=OS.get_cmdline_user_args()
var fixture="--fixture" in args
var capture="--capture" in args
var review="--review" in args
var extended="--extended" in args
var count=4 if extended else 3
var packets=[]
var output=ProjectSettings.globalize_path("res://")+"../../../../"
var sky_mat=ProceduralSkyMaterial.new()
var start_usec=0
var times=[]
func _ready():
	if fixture:
		ocean=load("res://fixture.gd").new()
		count=3
	else:
		ocean=ClassDB.instantiate("MinamoOcean")
		if ocean==null or not ocean.configure(256,extended,1337):
			push_error("Run with the Minamo engine")
			get_tree().quit(1)
			return
		var swell=PackedVector3Array([Vector3(.22,55,deg_to_rad(120))])
		ocean.add_weather(0,5,20000,deg_to_rad(100),swell)
		if "--weather" in args:
			ocean.add_weather(12,1,2000,.1,swell)
			ocean.add_weather(42,13,80000,1.2,PackedVector3Array([Vector3(.8,55,2.),Vector3(.55,105,1.)]))
			ocean.add_weather(72,5,20000,2.4,PackedVector3Array([Vector3(.75,85,1.)]))
			ocean.add_weather(110,1,2000,1.,swell)
	var world=WorldEnvironment.new()
	world.environment=Environment.new()
	world.environment.background_mode=Environment.BG_SKY
	world.environment.sky=Sky.new()
	sky_mat.sky_top_color=Color(.34,.57,.78)
	sky_mat.sky_horizon_color=Color(.86,.918,.98)
	sky_mat.sky_curve=.33
	world.environment.sky.sky_material=sky_mat
	world.environment.tonemap_mode=Environment.TONE_MAPPER_ACES
	effect=load("res://medium.gd").new()
	effect.ocean=ocean
	effect.layers=count
	world.compositor=Compositor.new()
	world.compositor.compositor_effects=[effect]
	add_child(world)
	var light=DirectionalLight3D.new()
	add_child(light)
	light.look_at(-Vector3(.35,.42,-.837),Vector3.UP)
	cam.near=.035
	cam.far=64000.
	cam.fov=64.
	add_child(cam)
	cam.current=true
	water.mesh=radial(512 if "--cinematic" in args else 256)
	water.custom_aabb=AABB(Vector3(-33000,-90,-33000),Vector3(66000,180,66000))
	mat.shader=load("res://water.gdshader")
	water.material_override=mat
	water.visible=false
	add_child(water)
	for i in 3:
		tex.append(Texture2DArrayRD.new())
	RenderingServer.call_on_render_thread(_initialize_rd)

func _initialize_rd():
	if not ocean.gpu_init():
		get_tree().quit.call_deferred(2)
		return
	ocean.gpu_step(0.)
	for i in 3:
		tex[i].texture_rd_rid=ocean.gpu_texture(i)
	_bound.call_deferred()

func _bound():
	for i in 3:
		mat.set_shader_parameter(["disp_map","deriv_map","foam_map"][i],tex[i])
	mat.set_shader_parameter("layers",count)
	water.visible=true
	ready_to_run=true
	start_usec=Time.get_ticks_usec()

func radial(segments):
	var verts=PackedVector3Array([Vector3.ZERO])
	var indices=PackedInt32Array()
	var radius=.008
	var row=0
	var growth=1.+TAU/segments
	while radius<33000.:
		var base=verts.size()
		for i in segments:
			var a=(i+.5*(row%2))*TAU/segments
			verts.append(Vector3(cos(a)*radius,0.,sin(a)*radius))
			var j=(i+1)%segments
			if row==0:
				indices.append_array(PackedInt32Array([0,base+j,base+i]))
			else:
				var k=base-segments
				indices.append_array(PackedInt32Array([k+i,k+j,base+i,base+i,k+j,base+j]))
		row+=1
		radius*=growth
	var data=[]
	data.resize(Mesh.ARRAY_MAX)
	data[Mesh.ARRAY_VERTEX]=verts
	data[Mesh.ARRAY_INDEX]=indices
	var mesh=ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES,data)
	return mesh

func _input(event):
	if event.is_action_pressed("ui_cancel"):
		get_tree().quit()
	if event is InputEventMouseButton and event.pressed and not fixture:
		var origin=cam.project_ray_origin(event.position)
		var ray=cam.project_ray_normal(event.position)
		if ray.y<-.01 and origin.y>0:
			var p=origin-ray*origin.y/ray.y
			add_packet(Vector2(p.x,p.z))

func add_packet(p):
	if packets.size()>=16:
		return
	if ocean.inject(p,t,.7,.26,1.2,1.65,4.):
		packets.append([Vector4(p.x,p.y,t,.7),Vector4(.26,1.2,1.65,4.)])
		var a=PackedVector4Array()
		var b=PackedVector4Array()
		for pair in packets:
			a.append(pair[0])
			b.append(pair[1])
		a.resize(16)
		b.resize(16)
		mat.set_shader_parameter("event_a",a)
		mat.set_shader_parameter("event_b",b)
		mat.set_shader_parameter("events",packets.size())

func _process(dt):
	if not ready_to_run:
		return
	if frame>5:
		times.append(dt)
	t=frame/30. if capture else t+min(dt,.1)
	var phase=fmod(t,37.)
	var h=3.2-3.2*smoothstep(2.,9.,phase)-3.*smoothstep(12.,17.,phase)+3.*smoothstep(22.,28.,phase)+3.2*smoothstep(30.,36.,phase)
	if review:
		h=[3.,.02,-1.4,300.,2000.][mini(4,frame/9)]
		t=frame/30.
	cam.position=Vector3(2.5,h,-t*.32)
	cam.rotation.x=lerp(-.19,.72,smoothstep(0.,2.,-h))-.74*smoothstep(10.,800.,h)
	water.position=Vector3(cam.position.x,0.,cam.position.z)
	mat.set_shader_parameter("camera_side",1. if h>8. else (-1. if h< -8. else 0.))
	mat.set_shader_parameter("seconds",t)
	if "--weather" in args:
		mat.set_shader_parameter("squall",Vector4((t-44.)*20.,-90.,275.,.9))
	RenderingServer.call_on_render_thread(ocean.gpu_step.bind(t))
	RenderingServer.call_on_render_thread(effect.update_view.bind(t,cam.global_transform,cam.fov,cam.near,packets.duplicate(true),[Vector2.ZERO,Vector2.ZERO,Vector2.ZERO,Vector2.ZERO],Vector3(.42,.065,.025),Vector3(.02,.03,.045)))
	if capture or (review and frame%9==7):
		RenderingServer.frame_post_draw.connect(_record.bind(frame),CONNECT_ONE_SHOT)
	frame+=1
	if (review and frame>=45) or (capture and frame>=1111):
		times.sort()
		print("Test frames ",frame," median ms ",times[times.size()/2]*1000.," P95 ms ",times[int(times.size()*.95)]*1000.)
		get_tree().quit()

func _record(i):
	var path=output+("frames/" if capture else ("reference_" if fixture else "native_"))
	var err=get_viewport().get_texture().get_image().save_png(path+("%04d.png"%i))
	if err!=OK:
		push_error(error_string(err))

func _exit_tree():
	if effect:
		RenderingServer.call_on_render_thread(effect.release)
	if ready_to_run:
		for texture in tex:
			texture.texture_rd_rid=RID()
		RenderingServer.call_on_render_thread(ocean.gpu_release)

extends Node3D
var effect
var session
var ocean
var track=load("res://sequence.gd").new()
var cam=Camera3D.new()
var water=MeshInstance3D.new()
var mat=ShaderMaterial.new()
var particles=[]
var back
var tex=[]
var t=0.0
var frame=0
var ready_to_run=false
var args=OS.get_cmdline_user_args()
var fixture="--fixture" in args
var checks="--checks" in args
var errors=0
var samples=0
var check_times=[0.,12.,26.,39.,44.,60.,80.,104.,120.,135.,167.,200.]
var capture="--capture" in args
var review="--review" in args
var reference_path="--sequence" in args or capture
var extended="--extended" in args
var count=4 if extended else 3
var packets=[]
var output=ProjectSettings.globalize_path("res://")+"../../../../"
var sky_mat=ProceduralSkyMaterial.new()
var start_usec=0
var times=[]
func _ready():
	if capture:
		DirAccess.make_dir_recursive_absolute(output+"frames")
	if fixture:
		ocean=load("res://fixture.gd").new()
		count=3
	else:
		session=load("res://ocean_session.gd").new()
		if not session.configure(1337,extended,0,60):
			push_error("Run with the Minamo engine")
			get_tree().quit(1)
			return
		ocean=session.ocean
		var swell=PackedVector3Array([Vector3(.22,55,deg_to_rad(120))])
		session.add("key",[0,5,20000,deg_to_rad(100),swell])
		if "--weather" in args:
			session.add("medium",[Vector2(.29,-.08),1025.])
			session.add("storm",[Vector2(-880.,-90.),Vector2(20.,0.),275.,.17,.75,.9])
			session.add("key",[12,1,2000,.1,swell])
			session.add("key",[42,13,80000,1.2,PackedVector3Array([Vector3(.8,55,2.),Vector3(.55,105,1.)])])
			session.add("key",[72,5,20000,2.4,PackedVector3Array([Vector3(.75,85,1.)])])
			session.add("key",[110,1,2000,1.,swell])
			session.add("key",[135,33,210000,3.4,PackedVector3Array([Vector3(2.2,185,1.1),Vector3(1.4,112,2.55)])])
			session.add("key",[167,7,20000,4.3,PackedVector3Array([Vector3(2.1,185,1.1),Vector3(1.35,112,2.55)])])
			session.add("key",[200,2,8000,4.3,PackedVector3Array([Vector3(.95,185,1.1),Vector3(.25,112,2.55)])])
			if checks:
				for i in 9:
					session.add("packet",[Vector2(-3.+.45*i,-6.),25.15+.07*i,.52,.22,1.6,1.21,2.])
	var world=WorldEnvironment.new()
	world.environment=Environment.new()
	world.environment.background_mode=Environment.BG_SKY
	world.environment.sky=Sky.new()
	sky_mat.sky_top_color=Color(.34,.57,.78)
	sky_mat.sky_horizon_color=Color(.86,.918,.98)
	sky_mat.ground_horizon_color=sky_mat.sky_horizon_color
	sky_mat.ground_bottom_color=sky_mat.sky_horizon_color
	sky_mat.sky_curve=.33
	world.environment.sky.sky_material=sky_mat
	world.environment.tonemap_mode=Environment.TONE_MAPPER_ACES
	effect=load("res://medium.gd").new()
	effect.ocean=ocean
	effect.layers=count
	effect.air_limit=24. if "--weather" in args else 8.
	effect.steps=5 if "--low" in args else (40 if "--cinematic" in args else 16)
	world.compositor=Compositor.new()
	world.compositor.compositor_effects=[effect]
	add_child(world)
	var light=DirectionalLight3D.new()
	add_child(light)
	light.look_at(-Vector3(.55428135,.74180053,.37749723),Vector3.UP)
	cam.near=.05 if reference_path else .035
	cam.far=64000.
	cam.fov=55. if reference_path else 64.
	add_child(cam)
	cam.current=true
	water.mesh=radial(512 if "--cinematic" in args else (128 if "--low" in args else 256))
	water.custom_aabb=AABB(Vector3(-33000,-90,-33000),Vector3(66000,180,66000))
	mat.shader=load("res://water.gdshader")
	if not fixture and ProjectSettings.get_setting("rendering/minamo/split_surface",false) and get_viewport().msaa_3d==Viewport.MSAA_DISABLED:
		var shared_source=FileAccess.get_file_as_string("res://surface.gdshaderinc")
		var source=FileAccess.get_file_as_string("res://water.gdshader").replace('#include "res://surface.gdshaderinc"',shared_source)
		back=ShaderMaterial.new()
		back.shader=Shader.new()
		back.shader.code=source.replace("cull_disabled","cull_front")
		back.render_priority=-128
		mat.shader=Shader.new()
		mat.shader.code=source.replace("cull_disabled","cull_back")
		mat.render_priority=-127
		back.next_pass=mat
	if FileAccess.file_exists(output+"sky.rgbh"):
		var img=Image.create_from_data(2048,1024,false,Image.FORMAT_RGBH,FileAccess.get_file_as_bytes(output+"sky.rgbh"))
		img.generate_mipmaps()
		var sky_tex=ImageTexture.create_from_image(img)
		var sky=ShaderMaterial.new()
		sky.shader=load("res://sky.gdshader")
		sky.set_shader_parameter("radiance_tex",sky_tex)
		world.environment.sky.sky_material=sky
		set_water("radiance_tex",sky_tex)
		set_water("sky_enabled",true)
	water.material_override=back if back else mat
	water.visible=false
	add_child(water)
	if not "--low" in args:
		for i in 3:
			var node=MultiMeshInstance3D.new()
			node.multimesh=MultiMesh.new()
			node.multimesh.transform_format=MultiMesh.TRANSFORM_3D
			node.multimesh.mesh=QuadMesh.new()
			node.multimesh.instance_count=[32768 if "--cinematic" in args else 8192,1024,512][i]
			node.custom_aabb=water.custom_aabb
			node.cast_shadow=GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
			node.material_override=ShaderMaterial.new()
			node.material_override.shader=load("res://spray.gdshader")
			node.material_override.render_priority=5
			node.material_override.set_shader_parameter("mode",i)
			node.visible=false
			particles.append(node)
			add_child(node)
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
		set_water(["disp_map","deriv_map","foam_map"][i],tex[i])
	set_water("layers",count)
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
	for k in range(0,indices.size(),3):
		var swap=indices[k+1]
		indices[k+1]=indices[k+2]
		indices[k+2]=swap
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
	session.add("packet",[p,t,.7,.26,1.2,1.65,4.])

func set_state(state):
	packets=state.packets
	var a=PackedVector4Array()
	var b=PackedVector4Array()
	for pair in packets:
		a.append(pair[0])
		b.append(pair[1])
	a.resize(16)
	b.resize(16)
	set_water("event_a",a)
	set_water("event_b",b)
	set_water("events",packets.size())
	for key in ["squall","gust","shift","phases"]:
		set_water(key,state[key])

func _process(dt):
	if not ready_to_run:
		return
	if frame>5 and times.size()<4096:
		times.append(dt)
	t=frame/30. if capture else t+min(dt,.1)
	var phase=fmod(t,37.)
	var h=3.2-3.2*smoothstep(2.,9.,phase)-3.*smoothstep(12.,17.,phase)+3.*smoothstep(22.,28.,phase)+3.2*smoothstep(30.,36.,phase)
	if review:
		h=[3.,.02,-1.4,300.,2000.][mini(4,frame/9)]
		t=frame/30.
	if checks:
		t=check_times[mini(check_times.size()-1,frame/11)]+(frame%11)*.01
		h=5. if t<110. else 13.
	cam.position=Vector3(2.5,h,-t*.32)
	if checks:
		cam.position.z=0.
	cam.rotation.x=lerp(-.19,.72,smoothstep(0.,2.,-h))-.74*smoothstep(10.,800.,h)
	if reference_path and not review:
		track.apply(cam,phase,1./30. if capture else dt,null if fixture else ocean)
		h=cam.position.y
	water.position=Vector3(cam.position.x,0.,cam.position.z)
	var limit=24. if "--weather" in args else 8.
	set_water("camera_side",1. if h>limit else (-1. if h< -limit else 0.))
	set_water("seconds",t)
	var state={"packets":[],"shift":PackedVector2Array([Vector2.ZERO,Vector2.ZERO,Vector2.ZERO,Vector2.ZERO]),"squall":Vector4.ZERO,"gust":Vector4.ZERO,"phases":PackedFloat32Array([0.,0.,0.,0.,0.])}
	if not fixture:
		state=ocean.view_state(t,0.,0.)
	set_state(state)
	for i in particles.size():
		var node=particles[i]
		node.visible=(i==0 and "--weather" in args and h<18. and h>-.3) or (i==1 and not packets.is_empty() and h>=0.) or (i==2 and not packets.is_empty() and h<0.)
		if node.visible:
			node.material_override.set_shader_parameter("wind_speed",5.+10.*smoothstep(12.,42.,t)*(1.-smoothstep(42.,72.,t))+28.*smoothstep(110.,135.,t)*(1.-smoothstep(135.,167.,t)))
			node.material_override.set_shader_parameter("wind_dir",Vector2.from_angle(1.2))
	RenderingServer.call_on_render_thread(ocean.gpu_step.bind(t))
	RenderingServer.call_on_render_thread(effect.update_view.bind(t,cam.global_transform,cam.fov,cam.near,packets,state,Vector3(.42,.065,.025),Vector3(.02,.03,.045)))
	if checks and frame%11==9:
		var batch=ocean.sample_batch(PackedVector3Array([Vector3.ZERO,Vector3(0.,0.,-6.)]),t)
		if batch.size()!=2 or not batch[0].normal.is_finite() or not is_finite(batch[0].height) or (t>44. and t<45. and batch[0].rain<.55):
			errors+=1
		if t>26. and t<27. and state.packets.size()!=9:
			errors+=1
		samples+=1
		print("Weather t ",t," rain ",batch[0].rain," height ",batch[0].height," events ",state.packets.size())
	if (capture and frame<1110) or (review and frame%9==7) or (checks and frame%11==9):
		RenderingServer.frame_post_draw.connect(_record.bind(frame),CONNECT_ONE_SHOT)
	frame+=1
	if checks and frame>=11*check_times.size():
		if errors==0 and samples==check_times.size():
			print("PASS weather")
		get_tree().quit(errors)
	if (review and frame>=45) or (capture and frame>=1111):
		times.sort()
		print("Test frames ",frame," median ms ",times[times.size()/2]*1000.," P95 ms ",times[int(times.size()*.95)]*1000.)
		get_tree().quit()

func _record(i):
	var path=output+("frames/" if capture else ("reference_" if fixture else "native_"))
	if checks:
		path=output+"weather_"
	var err=get_viewport().get_texture().get_image().save_png(path+("%04d.png"%i))
	if err!=OK:
		errors+=1
		push_error(error_string(err))

func _exit_tree():
	if effect:
		RenderingServer.call_on_render_thread(effect.release)
	if ready_to_run:
		for texture in tex:
			texture.texture_rd_rid=RID()
		RenderingServer.call_on_render_thread(ocean.gpu_release)

func set_water(key,value):
	mat.set_shader_parameter(key,value)
	if back:
		back.set_shader_parameter(key,value)
	for node in particles:
		if key!="camera_side":
			node.material_override.set_shader_parameter(key,value)

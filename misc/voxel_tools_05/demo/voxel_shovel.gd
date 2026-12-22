extends Node3D
## Original low-poly solid shovel geometry; uniform authored PBR materials.
func _mat(c: Color,metal: float,rough: float) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color=c
	m.metallic=metal
	m.roughness=rough
	return m
func _cylinder(a: Vector3,b: Vector3,r0: float,r1: float,mat: Material) -> void:
	var mi:=MeshInstance3D.new()
	var mesh:=CylinderMesh.new()
	mesh.bottom_radius=r0
	mesh.top_radius=r1
	mesh.height=a.distance_to(b)
	mesh.radial_segments=16
	mi.mesh=mesh
	mi.material_override=mat
	mi.cast_shadow=GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(mi)
	mi.position=(a+b)*0.5
	var y: Vector3=(b-a).normalized()
	var x: Vector3=y.cross(Vector3.FORWARD).normalized()
	if x.length_squared()<0.1: x=y.cross(Vector3.RIGHT).normalized()
	mi.basis=Basis(x,y,x.cross(y)).orthonormalized()
func _ready() -> void:
	var steel := _mat(Color(0.32,0.34,0.36),0.82,0.34)
	var dark := _mat(Color(0.075,0.081,0.086),0.65,0.58)
	var ash := _mat(Color(0.42,0.27,0.12),0.0,0.72)
	var grip := _mat(Color(0.12,0.13,0.12),0.0,0.8)
	_cylinder(Vector3(0,-0.08,0),Vector3(0,0.69,0),0.015,0.016,ash)
	_cylinder(Vector3(0,-0.23,0),Vector3(0,0.025,0),0.027,0.02,dark)
	_cylinder(Vector3(0,0.66,0),Vector3(0,0.72,0),0.022,0.022,dark)
	_cylinder(Vector3(0,0.70,0),Vector3(-0.075,0.79,0),0.015,0.013,dark)
	_cylinder(Vector3(0,0.70,0),Vector3(0.075,0.79,0),0.015,0.013,dark)
	_cylinder(Vector3(-0.075,0.79,0),Vector3(0.075,0.79,0),0.018,0.018,grip)
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var rows := PackedFloat32Array([0.045,0.108,0.119,0.108,0.078,0.032,0.002])
	var grid: Array[Vector3]=[]
	for j in range(rows.size()):
		var t := float(j)/float(rows.size()-1)
		for i in range(7):
			var u := float(i)/3.0-1.0
			grid.append(Vector3(u*rows[j],-0.16-t*0.30,0.028*(u*u)-0.035*sin(t*PI)))
	var faces: Array[Vector3i]=[]
	for j in range(rows.size()-1):
		for i in range(6):
			var k := j*7+i
			faces.append(Vector3i(k,k+7,k+1))
			faces.append(Vector3i(k+1,k+7,k+8))
	for side in range(2):
		var offset := Vector3(0,0,0.003 if side==0 else -0.003)
		for f in faces:
			var a := grid[f.x]+offset
			var b := grid[f.y]+offset
			var c := grid[f.z]+offset
			st.add_vertex(a)
			st.add_vertex(b if side==0 else c)
			st.add_vertex(c if side==0 else b)
	var rim: Array[int]=[]
	for i in range(7): rim.append(i)
	for j in range(1,7): rim.append(j*7+6)
	for i in range(5,-1,-1): rim.append(42+i)
	for j in range(5,0,-1): rim.append(j*7)
	for j in range(rim.size()):
		var a := grid[rim[j]]
		var b := grid[rim[(j+1)%rim.size()]]
		var up := Vector3(0,0,0.003)
		for v in [a+up,b+up,a-up,b+up,b-up,a-up]: st.add_vertex(v)
	st.generate_normals()
	var blade:=MeshInstance3D.new()
	blade.mesh=st.commit()
	blade.material_override=steel
	blade.cast_shadow=GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(blade)

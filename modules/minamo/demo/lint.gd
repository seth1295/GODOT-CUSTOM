extends SceneTree
func _initialize():
	var spray=load("res://spray.gdshader")
	print(spray.get_shader_uniform_list().size()," spray uniforms")
	var shader=load("res://water.gdshader")
	print(shader.get_shader_uniform_list().size()," uniforms")
	quit()

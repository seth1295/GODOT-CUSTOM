extends SceneTree
func _initialize():
	var shader=load("res://water.gdshader")
	print(shader.get_shader_uniform_list().size()," uniforms")
	quit()

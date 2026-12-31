extends SceneTree
func _init()->void:
	call_deferred("run")
func fail(why:String)->void:
	printerr("INHERITED_FAIL ",why);quit(2)
func run()->void:
	for n in ["NTIslandStore","MinamoOcean","MinamoOptics","BotanicalSimulator","BotanicalWorld3D","CSharpScript","VoxelBuffer","VoxelLodTerrain","VoxelMesherTransvoxel","VoxelStreamSQLite"]:
		if not ClassDB.class_exists(n):fail("class "+n);return
	var nt=ClassDB.instantiate("NTIslandStore")
	if not nt.open_archive("D:/GROK/NativeTerrainLab/data/Island09",67108864,2):fail("open real terrain archive");return
	var v:float=nt.sample_height(2802.08,8320.03,0)
	if not is_finite(v) or absf(v-273.37)>30.:fail("Island09 known site "+str(v));return
	var plants=ClassDB.instantiate("BotanicalSimulator")
	if plants.catalogue().size()!=183:fail("Botanica catalogue");return
	var ocean=ClassDB.instantiate("MinamoOcean")
	if not ocean.has_method("request_live_swell"):fail("native swell endpoint");return
	if not ocean.configure(64,true,42) or not ocean.add_weather(0.,5.,20000.,0.,PackedVector3Array([Vector3(.5,8.,0.)])):fail("Minamo initial swell");return
	var state:Dictionary=ocean.live_swell_state()
	if state.is_empty() or absf(state.settled.x-.5)>.001:fail("Minamo initial swell state");return
	if not ocean.request_live_swell(Vector3(.8,9.,.2),1):fail("Minamo live swell request");return
	if ocean.sample_batch(PackedVector3Array([Vector3.ZERO]),0.).size()!=1:fail("Minamo native water sample");return
	if state.is_empty():fail("Minamo native state");return
	var b=ClassDB.instantiate("VoxelBuffer");b.create(8,8,8)
	b.set_channel_depth(VoxelBuffer.CHANNEL_SDF,VoxelBuffer.DEPTH_32_BIT)
	b.set_voxel_f(-.5,2,3,4,VoxelBuffer.CHANNEL_SDF)
	if absf(b.get_voxel_f(2,3,4,VoxelBuffer.CHANNEL_SDF)+.5)>.01:fail("voxel R/W");return
	
	print("INHERITED_OK height=",v," botanica=",plants.catalogue().size()," swell=",state);quit(0)

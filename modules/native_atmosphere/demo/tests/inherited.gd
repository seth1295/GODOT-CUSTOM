extends SceneTree
# Runtime registration and small non-destructive compatibility probes, not a replay
# of all four inherited modules' independent acceptance suites.
func _initialize():
	var required=["AtmosphereWeather","AtmosphereClock","BotanicalSimulator","MinamoOcean","MinamoOptics","NTIslandStore","VoxelBuffer","VoxelTerrain","VoxelMesherTransvoxel","VoxelStreamSQLite"]
	for name in required:
		if not ClassDB.class_exists(name):
			printerr("Missing inherited class: ",name)
			quit(1)
			return
	var buf=ClassDB.instantiate("VoxelBuffer")
	buf.create(8,8,8)
	buf.set_voxel(123,1,2,3)
	var plants=ClassDB.instantiate("BotanicalSimulator")
	var store=ClassDB.instantiate("NTIslandStore")
	var good=buf.get_voxel(1,2,3)==123 and not plants.catalogue().is_empty() and store.has_method("sample_height")
	print("Inherited voxel round-trip, Botanica catalogue, terrain/ocean registrations: ",good)
	quit(0 if good else 1)

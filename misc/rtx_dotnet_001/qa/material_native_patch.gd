extends SceneTree
# Synthetic cross-block native terrain + material journal acceptance.
const ORIGIN = Vector3i(15,-1,15)
const SIZE = Vector3i(2,2,2)
const SPACING = 0.5
const WORLD_ORIGIN = Vector3(10,2,30)
const MATERIAL = 17
var terrain: VoxelLodTerrain
var viewer: VoxelViewer
var fails := 0
var checks := 0
var invalidations: Array = []

func _initialize() -> void:
	run.call_deferred()

func check(label: String, ok: bool) -> bool:
	checks += 1
	print("CHECK ",label,": ",ok)
	if not ok: fails += 1
	return ok

func finish() -> void:
	print("RTXQA_MATERIAL_NATIVE ",JSON.stringify({"checks":checks,"failures":fails}))
	quit(0 if fails == 0 else 1)

func run() -> void:
	var generator := VoxelGeneratorFlat.new()
	generator.height = 0
	var stream := VoxelStreamSQLite.new()
	stream.database_path = "user://material-patch-voxel.sqlite"
	terrain = VoxelLodTerrain.new()
	terrain.generator = generator
	terrain.stream = stream
	terrain.mesher = VoxelMesherTransvoxel.new()
	terrain.lod_count = 3
	terrain.lod_distance = 32
	terrain.view_distance = 96
	terrain.cache_generated_blocks = false
	terrain.voxel_bounds = AABB(Vector3(-2048,-128,-2048),Vector3(4096,256,4096))
	terrain.scale = Vector3.ONE * SPACING
	terrain.position = WORLD_ORIGIN
	root.add_child(terrain)
	viewer = VoxelViewer.new()
	viewer.view_distance = 64
	viewer.position = terrain.to_global(Vector3(16,3,16))
	root.add_child(viewer)
	var deadline := Time.get_ticks_msec() + 60000
	while not terrain.read_material_patch(ORIGIN,SIZE).get("ok",false):
		if Time.get_ticks_msec() > deadline:
			check("native LOD0 resident",false)
			finish()
			return
		await physics_frame
	check("native LOD0 resident",true)
	var sdf := PackedFloat32Array()
	var ids := PackedInt32Array()
	sdf.resize(8)
	ids.resize(8)
	sdf.fill(-0.25)
	ids.fill(MATERIAL)
	if not check("seed paired cross-block patch",terrain.commit_material_patch(ORIGIN,SIZE,sdf,ids)==OK):
		finish()
		return
	var before := terrain.read_material_patch(ORIGIN,SIZE)
	var world := MaterialPhysicsWorld.new()
	if not check("open fresh journal",world.open_world("user://material-patch-journal.sqlite","assignment001-native-type-v1",SPACING,WORLD_ORIGIN)):
		finish()
		return
	check("register test material",world.configure_material({"id":MATERIAL,"porosity":0.38,"dry_bulk_density_kg_m3":1643.0}))
	if not check("lease actual native TYPE and metre SDF",world.lease_voxels(terrain,ORIGIN,SIZE,Callable())):
		finish()
		return
	var state := world.get_cell_state(ORIGIN)
	var mass := int(state.get("mass_mg",0))
	var expected_mass := int(floor(clampf(0.5-float(before["sdf_metres"][0])/SPACING,0.0,1.0)*SPACING*SPACING*SPACING*1643.0*1000000.0))
	print("LEASE_SDF_M=",before["sdf_metres"][0]," expected_mass_mg=",expected_mass," actual_mass_mg=",mass," state=",state)
	check("native material and quantized-cell mass",int(state.get("material_id",0))==MATERIAL and expected_mass>0 and absi(mass-expected_mass)<=1)
	check("all eight cells leased",world.get_diagnostics().get("leased_cells",0)==8)
	world.surface_invalidated.connect(func(bounds: AABB): invalidations.append(bounds))
	check("excavate exact mineral mass",world.excavate(ORIGIN,MATERIAL,mass)==mass)
	check("commit through native paired patch API",world.commit_voxels(terrain))
	var after := terrain.read_material_patch(ORIGIN,SIZE)
	check("excavated cell air and positive SDF",after["material_ids"][0]==0 and after["sdf_metres"][0]>0.0)
	var untouched := true
	for i in range(1,8):
		untouched = untouched and after["material_ids"][i]==before["material_ids"][i] and after["sdf_metres"][i]==before["sdf_metres"][i]
	check("other seven cells unchanged",untouched)
	check("mass ledger conserved",world.get_diagnostics().get("conserved",false))
	check("world bounds invalidation",invalidations.size()==1 and invalidations[0].position.is_equal_approx(terrain.to_global(Vector3(ORIGIN))))
	world = null
	var reopened := MaterialPhysicsWorld.new()
	if not check("reopen persistent material journal",reopened.open_world("user://material-patch-journal.sqlite","assignment001-native-type-v1",SPACING,WORLD_ORIGIN)):
		finish()
		return
	check("restore original terrain before replay",terrain.commit_material_patch(ORIGIN,SIZE,sdf,ids)==OK)
	check("absolute afterimage replay",reopened.replay_voxels(terrain))
	var restored := terrain.read_material_patch(ORIGIN,SIZE)
	check("replayed native channels identical",restored["material_ids"]==after["material_ids"] and restored["sdf_metres"]==after["sdf_metres"])
	check("second replay idempotent",reopened.replay_voxels(terrain) and terrain.read_material_patch(ORIGIN,SIZE)["material_ids"]==after["material_ids"])
	check("reopened mass ledger conserved",reopened.get_diagnostics().get("conserved",false))
	finish()

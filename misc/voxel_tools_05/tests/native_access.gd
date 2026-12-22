extends SceneTree
## Native module acceptance, against a fresh test DB selected by --database=...
var fails := 0
var checks := 0
var t: VoxelLodTerrain
var viewer: VoxelViewer
var events: Array = []
const ORIGIN := Vector3i(15,-1,15)
const SIZE := Vector3i(3,3,3)
func _initialize() -> void: run.call_deferred()
func check(label: String, ok: bool) -> void:
	checks += 1
	print("CHECK ", label, " ", ok)
	if not ok: fails += 1
func wait_until(predicate: Callable, seconds: float = 40.0) -> bool:
	var end := Time.get_ticks_msec() + roundi(seconds*1000)
	while not predicate.call():
		if Time.get_ticks_msec() > end: return false
		await physics_frame
	return true
func loaded() -> bool: return bool(t.read_material_patch(ORIGIN, SIZE).get("ok",false))
func on_invalidated(b: AABB,vo: Vector3i,vs: Vector3i) -> void: events.append([b,vo,vs])
func run() -> void:
	var database := "user://native05-regression.sqlite"
	var mode := "write"
	for arg in OS.get_cmdline_user_args():
		if arg.begins_with("--mode="): mode=arg.get_slice("=",1)
		if arg.begins_with("--database="): database=arg.trim_prefix("--database=")
	if mode not in ["write","verify"]: quit(2);return
	var gen:=VoxelGeneratorFlat.new()
	gen.height=0
	var store:=VoxelStreamSQLite.new()
	store.database_path=database
	store.save_generator_output=false
	t=VoxelLodTerrain.new()
	t.generator=gen; t.stream=store; t.mesher=VoxelMesherTransvoxel.new()
	t.lod_count=3; t.lod_distance=32; t.view_distance=96
	t.cache_generated_blocks=false
	t.voxel_bounds=AABB(Vector3(-2048,-128,-2048),Vector3(4096,256,4096))
	t.scale=Vector3.ONE*0.5; t.position=Vector3(10,2,30)
	t.volume_invalidated.connect(on_invalidated)
	root.add_child(t)
	viewer=VoxelViewer.new(); viewer.view_distance=64
	viewer.position=t.to_global(Vector3(16,3,16))
	root.add_child(viewer)
	if not await wait_until(loaded):check("load",false);quit(1);return
	var first:=t.read_material_patch(ORIGIN,SIZE)
	var before:PackedFloat32Array = first["sdf_metres"]
	var orig_ids:PackedInt32Array=first["material_ids"]
	check("native classes registered",ClassDB.class_exists("VoxelStreamSQLite") and ClassDB.class_exists("VoxelGeneratorNTBase"))
	check("before shape",before.size()==27 and orig_ids.size()==27 and is_equal_approx(float(first["spacing_metres"]),0.5))
	var sdf:=PackedFloat32Array()
	var ids:=PackedInt32Array()
	for z in 3:
		for x in 3:
			for y in 3:
				sdf.append(float(y-1)*0.4+float(z-x)*0.02)
				ids.append(17+z*9+x*3+y)
	if mode=="write":
		var bad:=ids.duplicate();bad[26]=-1
		check("reject invalid trailing id, no partial write",t.commit_material_patch(ORIGIN,SIZE,sdf,bad)==ERR_INVALID_PARAMETER and t.read_material_patch(ORIGIN,SIZE)["material_ids"]==orig_ids)
		check("bad bounds",not t.read_material_patch(Vector3i(1<<30,0,0),SIZE)["ok"])
		check("atomic two-channel patch",t.commit_material_patch(ORIGIN,SIZE,sdf,ids)==OK)
		await process_frame; await process_frame
		var seen:=false
		for event in events:
			if event[1]==ORIGIN and event[2]==SIZE and event[0].position.is_equal_approx(t.to_global(Vector3(ORIGIN))):seen=true
		check("correct world-space invalidation",seen)
	else:check("fresh process loaded",first["material_ids"]==ids)
	var got:=t.read_material_patch(ORIGIN,SIZE)
	check("all 27 ids across X/Z and Y block seams",got["material_ids"]==ids)
	var maxerr:float=0
	for i in 27:maxerr=maxf(maxerr,absf(float(got["sdf_metres"][i])-sdf[i]))
	# Validate each stored pair against the native SDF16 format, in addition to its derived metric bound.
	var oracle:=VoxelBuffer.new();oracle.create(3,3,3)
	var exact:=true
	for z in 3:
		for x in 3:
			for y in 3:
				var index: int=(z*3+x)*3+y
				oracle.set_voxel_f(sdf[index]/0.5,x,y,z,VoxelBuffer.CHANNEL_SDF)
				if float(got["sdf_metres"][index])!=oracle.get_voxel_f(x,y,z,VoxelBuffer.CHANNEL_SDF)*0.5:exact=false
	check("sdf in metres, native encoding exact and within one quantization step",exact and maxerr<=0.5*500.0/32767.0+0.000001)
	var cell:=ORIGIN+Vector3i(2,1,1)
	var sample:=t.sample_world_material(t.to_global(Vector3(cell)))
	check("world conversion ZXY",sample["ok"] and int(sample["material_id"])==ids[16])
	if mode=="write":
		var tr:= t.save_modified_blocks()
		check("save acknowledged",await wait_until(func():return tr.is_complete() or tr.is_aborted()) and not tr.is_aborted())
		var home:=viewer.position
		viewer.position+=Vector3(510,0,510)
		check("observed actual LOD0 eviction",await wait_until(func():return int(t.debug_get_data_block_info(Vector3(1,0,1),0)["loading_state"])==0))
		var unavailable:=t.read_material_patch(ORIGIN,SIZE)
		check("no base fallback or partial write after true eviction",not bool(unavailable.get("ok",true)) and unavailable.get("error")==ERR_BUSY and t.commit_material_patch(ORIGIN,SIZE,sdf,ids)==ERR_BUSY)
		viewer.position=home
		check("re-read original 27 ids after re-load",await wait_until(loaded) and t.read_material_patch(ORIGIN,SIZE)["material_ids"]==ids)
	print("NATIVE05_ACCESS_RESULT ",JSON.stringify({"mode":mode,"checks":checks,"failures":fails,"sdf_max_error_m":maxerr}))
	quit(0 if fails==0 else 1)


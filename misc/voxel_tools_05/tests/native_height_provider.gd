extends SceneTree
## NativeTerrain's actual archived Float32 source -> built-in CPU voxel generator test.
func _initialize() -> void:
	var store:=NTIslandStore.new()
	var path:=""
	for arg in OS.get_cmdline_user_args():
		if arg.begins_with("--archive="): path=arg.trim_prefix("--archive=")
	if path.is_empty() or not store.open_archive(path,64*1024*1024,2):
		print("ARCHIVE_OPEN_FAILED"); quit(1);return
	var gen:=VoxelGeneratorNTBase.new()
	var offset:=Vector3(12.5,17,-41.5)
	var scale_m:=0.5
	if gen.configure(store,scale_m,offset,18)!=OK:
		print("GENERATOR_CONFIG_FAILED");quit(1);return
	var tested:=0
	var maxerr:=0.0
	var failures:=0
	for lod in [0,1]:
		var stride:int=1<<lod
		var base:=Vector3i(-4,0,6)
		var hs:=store.block_heights(base,Vector3i(4,5,4),lod,scale_m,Vector2(offset.x,offset.z))
		if hs.size()!=16:quit(1);return
		base.y=floori((hs[0]-offset.y)/scale_m)-2
		var vox:=VoxelBuffer.new(); vox.create(4,5,4)
		gen.generate_block(vox,Vector3(base),lod)
		for z in 4:
			for x in 4:
				for y in 5:
					var expect:float=offset.y+(base.y+y*stride)*scale_m-hs[z*4+x]
					var got:=vox.get_voxel_f(x,y,z,VoxelBuffer.CHANNEL_SDF)*scale_m
					# Fixed-point SDF saturates away from the surface; only numeric near-surface values are compared.
					if absf(expect)<3:
						tested+=1;maxerr=maxf(maxerr,absf(got-expect))
					if (got<0)!=(expect<0) and absf(expect)>0.003:failures+=1
					if vox.get_voxel(x,y,z,VoxelBuffer.CHANNEL_TYPE)!=(18 if expect<0 else 0):failures+=1
	if maxerr>0.003 or tested==0:failures+=1
	print("NATIVE05_NTBASE ",JSON.stringify({"lods":[0,1],"near_samples":tested,"error_m":maxerr,"failures":failures}))
	quit(0 if failures==0 else 1)


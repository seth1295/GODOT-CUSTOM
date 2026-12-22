extends SceneTree
## Compare the native provider with the actual archive, independently packing SDF16 and Float32.
func _initialize() -> void:
	var store:=NTIslandStore.new()
	var path:=""
	for arg in OS.get_cmdline_user_args():
		if arg.begins_with("--archive="): path=arg.trim_prefix("--archive=")
	if path.is_empty() or not store.open_archive(path,64*1024*1024,2):
		print("ARCHIVE_OPEN_FAILED");quit(1);return
	var gen:=VoxelGeneratorNTBase.new()
	var offset:=Vector3(12.5,17,-41.5)
	var scale_m:=0.5
	if gen.configure(store,scale_m,offset,18)!=OK:quit(1);return
	var failures:=0
	var actuals: Array=[]
	for depth in [VoxelBuffer.DEPTH_16_BIT,VoxelBuffer.DEPTH_32_BIT]:
		var checked:=0
		var maxerr:=0.0
		for lod in [0,1]:
			var stride:int=1<<lod
			var base:=Vector3i(-4,0,6)
			var hs:=store.block_heights(base,Vector3i(4,5,4),lod,scale_m,Vector2(offset.x,offset.z))
			if hs.size()!=16:quit(1);return
			base.y=floori((hs[0]-offset.y)/scale_m)-2
			var vox:=VoxelBuffer.new()
			vox.set_channel_depth(VoxelBuffer.CHANNEL_SDF,depth)
			vox.create(4,5,4)
			var oracle:=VoxelBuffer.new()
			oracle.set_channel_depth(VoxelBuffer.CHANNEL_SDF,depth)
			oracle.create(4,5,4)
			gen.generate_block(vox,Vector3(base),lod)
			for z in 4:
				for x in 4:
					for y in 5:
						var expect:float=offset.y+(base.y+y*stride)*scale_m-hs[z*4+x]
						oracle.set_voxel_f(expect/scale_m,x,y,z,VoxelBuffer.CHANNEL_SDF)
						if vox.get_voxel(x,y,z,VoxelBuffer.CHANNEL_SDF)!=oracle.get_voxel(x,y,z,VoxelBuffer.CHANNEL_SDF):failures+=1
						var got:=vox.get_voxel_f(x,y,z,VoxelBuffer.CHANNEL_SDF)*scale_m
						maxerr=maxf(maxerr,absf(got-expect))
						if vox.get_voxel(x,y,z,VoxelBuffer.CHANNEL_TYPE)!=(18 if expect<0 else 0):failures+=1
						checked+=1
		# Upstream's 16-bit format truncates toward zero on a 1/(0.002*32767) voxel lattice.
		# Float32 retains the stricter metric requirement; both depths must already be bit-identical above.
		var bound:float=(scale_m*500.0/32767.0+0.000001) if depth==VoxelBuffer.DEPTH_16_BIT else 0.00001
		if maxerr>bound or checked!=160:failures+=1
		actuals.append({"depth":depth,"samples":checked,"maxerror_m":maxerr,"bound_m":bound})
	print("NATIVE05_NTBASE ",JSON.stringify({"lods":[0,1],"profiles":actuals,"failures":failures}))
	quit(0 if failures==0 else 1)

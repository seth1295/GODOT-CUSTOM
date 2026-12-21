extends VoxelGeneratorScript
# Analytical fixtures exercise local mechanics; Island mode queries the immutable NativeTerrain archive instead.
var provider: RefCounted
var offset:=Vector2.ZERO
var spacing:=0.5
func _get_used_channels_mask()->int:
	return (1<<VoxelBuffer.CHANNEL_SDF)|(1<<VoxelBuffer.CHANNEL_INDICES)
func bench_height(x:float,z:float)->float:
	var distance:=maxf(absf(z)-3.5,0.)
	var station:=posmod(roundi(x/16.),10)
	var local:=x-16.*roundf(x/16.)
	if station==2 or station==5:
		return maxf(0.,3.2-0.65*absf(local+0.8)-distance)
	return maxf(0.,2.6-maxf(absf(local)-2.,0.)*3.-distance)
func fixture_material(x:float,y:float,h:float)->int:
	if y< -0.9:return 21
	var j:=posmod(roundi(x/16.),10)
	match j:
		0: return 11
		1,4,5,6: return 14
		2: return 15 if y>h-1.4 else 6
		3,7: return 15
		8: return 3
		_: return 12
func _generate_block(b:VoxelBuffer,o:Vector3i,lod:int)->void:
	var s:=b.get_size()
	var stride:int=1<<lod
	var heights:=PackedFloat32Array()
	if provider:
		heights=provider.block_heights(o,s,lod,spacing,offset)
		if heights.size()!=s.x*s.z:
			push_error("Island09 block unavailable");return
	# As in the inherited Island 09 generator, keep exact values in the surface band.
	# Entire homogeneous blocks outside it need one native fill, not thousands of script calls.
	var low:=0.
	var high:=3.2
	if provider:
		low=float(heights[0]);high=low
		for v in heights:
			low=minf(low,v);high=maxf(high,v)
	var y0:=float(o.y)*spacing
	var y1:=float(o.y+(s.y-1)*stride)*spacing
	var band:=4.*float(stride)*spacing
	if y0>high+band:
		b.fill_f(100.,VoxelBuffer.CHANNEL_SDF);b.fill(0,VoxelBuffer.CHANNEL_INDICES);return
	if y1<low-band and ((provider and y1<low-3.) or (not provider and y1<-.9)):
		b.fill_f(-100.,VoxelBuffer.CHANNEL_SDF);b.fill(21,VoxelBuffer.CHANNEL_INDICES);return
	for z in s.z:
		for x in s.x:
			var wx:float=offset.x+(o.x+x*stride)*spacing
			var wz:float=offset.y+(o.z+z*stride)*spacing
			var h:=float(heights[z*s.x+x]) if provider else bench_height(wx,wz)
			for y in s.y:
				var wy:float=(o.y+y*stride)*spacing
				var d:float=wy-h
				var id:=0
				if d<=0.:
					id=(11 if h-wy<1.3 else (6 if h-wy<3.0 else 21)) if provider else fixture_material(wx,wy,h)
				b.set_voxel_f(d/spacing,x,y,z,VoxelBuffer.CHANNEL_SDF)
				b.set_voxel(id,x,y,z,VoxelBuffer.CHANNEL_INDICES)
	b.compress_uniform_channels()

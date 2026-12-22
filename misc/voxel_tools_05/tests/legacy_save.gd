extends SceneTree
## Read only the standalone COPY supplied by the harness, never the original save.
func _initialize() -> void:
	var manifest := ""
	for arg in OS.get_cmdline_user_args():
		if arg.begins_with("--manifest="): manifest=arg.trim_prefix("--manifest=")
	var expected: Dictionary=JSON.parse_string(FileAccess.get_file_as_string(manifest))
	var stream:=VoxelStreamSQLite.new()
	stream.database_path=expected["copy_path"]
	var passed:=0
	for row in expected["blocks"]:
		var q: Array=row["key"]
		var buf:=VoxelBuffer.new()
		buf.create(16,16,16)
		var rc:=stream.load_voxel_block(buf,Vector3i(int(q[0]),int(q[1]),int(q[2])),int(q[3]))
		if rc!=VoxelStream.RESULT_BLOCK_FOUND: continue
		var wire:=VoxelBlockSerializer.serialize_to_byte_array(buf,VoxelBlockSerializer.COMPRESSION_LZ4)
		var ctx:=HashingContext.new()
		ctx.start(HashingContext.HASH_SHA256)
		ctx.update(wire)
		if ctx.finish().hex_encode()==row["sha256"]:passed+=1
	var total:int=expected["blocks"].size()
	print("NATIVE05_LEGACY ",JSON.stringify({"blocks":total,"byte_identical":passed,"failures":total-passed,"legacy_db_sha256":expected["source_sha256"]}))
	quit(0 if total>0 and passed==total else 1)

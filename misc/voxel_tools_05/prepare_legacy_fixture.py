from pathlib import Path
import argparse,datetime,hashlib,json,sqlite3
p=argparse.ArgumentParser(description='Make an isolated copy of an existing MazeWorld QA save. Never open a player save for writing.')
p.add_argument('source',type=Path);p.add_argument('out',type=Path)
a=p.parse_args();src=a.source.resolve();out=a.out.resolve();out.mkdir(parents=True,exist_ok=True)
if not src.is_file() or not src.name.startswith('mazeworld_qa_'): raise SystemExit('A pre-existing QA save is required')
if any(Path(str(src)+ext).exists() for ext in ['-wal','-shm','-journal']):raise SystemExit('Close the reference QA database before taking an immutable snapshot.')
stamp=datetime.datetime.now().strftime('%Y%m%d-%H%M%S-%f'); db=out/('legacy-qa-copy-'+stamp+'.sqlite')
with sqlite3.connect(src.as_uri()+'?mode=ro&immutable=1',uri=True) as reference,sqlite3.connect(db) as isolated:
 if reference.execute('pragma quick_check').fetchall()!=[('ok',)]:raise SystemExit('Invalid reference DB')
 meta=reference.execute('SELECT version,block_size_po2,coordinate_format FROM meta').fetchone()
 if meta!=(1,4,2):raise SystemExit('This probe expects the original v1, 16-cell, text-coordinate QA fixture')
 reference.backup(isolated)
 blocks=[]
 for loc,data in reference.execute('SELECT loc,vb FROM blocks WHERE vb IS NOT NULL ORDER BY loc'):
  if data[0]!=2:raise SystemExit('Expected LZ4-LE data in original QA fixture')
  blocks.append(dict(key=list(map(int,loc.split(','))),sha256=hashlib.sha256(data).hexdigest()))
 if not blocks:raise SystemExit('No legacy edited blocks')
manifest=out/'legacy-qa-manifest.json';manifest.write_text(json.dumps(dict(copy_path=db.as_posix(),source_sha256=hashlib.sha256(src.read_bytes()).hexdigest(),blocks=blocks),indent=2))
print(manifest)

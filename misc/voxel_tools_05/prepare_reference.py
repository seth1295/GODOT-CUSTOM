"""Stage existing photograph/float fixtures for the native demo. Never modifies or regenerates the originals."""
import argparse,hashlib,pathlib,shutil,json
p=argparse.ArgumentParser()
p.add_argument("--source",type=pathlib.Path,default=pathlib.Path(r"D:\GROK\MazeWorld\ground_pad"))
p.add_argument("--demo",type=pathlib.Path,default=pathlib.Path(__file__).parent/"demo")
a=p.parse_args()
manifest=json.loads((pathlib.Path(__file__).parent/"fixture-sha256.json").read_text(encoding="utf8"))
for rel,expected in manifest.items():
 src=a.source/rel
 if not src.is_file() or hashlib.sha256(src.read_bytes()).hexdigest()!=expected:raise SystemExit("Original missing or digest changed: "+str(src))
 if rel=="height_meters.npy":continue # validate authoritative data, do not duplicate it in the demo
 dst=a.demo/rel
 if dst.resolve()==src.resolve():raise SystemExit("Refusing to modify the source")
 dst.parent.mkdir(exist_ok=True,parents=True)
 if not dst.exists() or hashlib.sha256(dst.read_bytes()).hexdigest()!=expected:shutil.copyfile(src,dst)
print("Original float and photographic fixture hashes verified; source untouched.")


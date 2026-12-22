"""Package an existing successful run; never launches Godot, builds the engine, or changes the source tree."""
import argparse, datetime, hashlib, json, pathlib, re, shutil, struct
p=argparse.ArgumentParser()
p.add_argument("--engine",type=pathlib.Path,required=True)
p.add_argument("--evidence",type=pathlib.Path,required=True,help="Directory containing runtime and build logs")
p.add_argument("--out",type=pathlib.Path,required=True)
p.add_argument("--build-revision",required=True,help="Full Git hash of the built native engine")
a=p.parse_args()
root=a.engine.resolve(); evidence=a.evidence.resolve(); run=evidence/"runtime"; out=a.out.resolve()
def insist(ok,msg):
 if not ok:raise SystemExit(msg)
def read(path):return path.read_text(encoding="utf8",errors="replace")
def record(label,marker):
 text=read(run/(label+".log"))
 rows=[s[len(marker):].strip() for s in text.splitlines() if s.startswith(marker)]
 insist(len(rows)==1,"missing or duplicate marker: "+marker);return json.loads(rows[0])
def sha(path):
 with path.open("rb") as f:return hashlib.file_digest(f,"sha256").hexdigest()
def pe(path):
 b=path.read_bytes(); off=struct.unpack_from("<I",b,60)[0]
 insist(b[off:off+4]==b"PE\0\0","not a PE executable: "+str(path))
 machine,n=struct.unpack_from("<HH",b,off+4);opt=off+24
 insist(machine==0x8664 and struct.unpack_from("<H",b,opt)[0]==0x20b,"expected x64 PE32+")
 header_size=struct.unpack_from("<H",b,off+20)[0]
 sections=opt+header_size
 def raw(rva):
  for i in range(n):
   size,va,rawsize,pos=struct.unpack_from("<IIII",b,sections+i*40+8)
   if va<=rva<va+max(size,rawsize):return pos+rva-va
  raise ValueError("RVA has no section")
 irva,isz=struct.unpack_from("<II",b,opt+112+8)
 clr=struct.unpack_from("<II",b,opt+112+14*8)
 deps=[]
 if irva:
  pos=raw(irva)
  for k in range(isz//20+1):
   row=struct.unpack_from("<IIIII",b,pos+k*20)
   if not any(row):break
   s=raw(row[3]);deps.append(b[s:b.index(b"\0",s)].decode("ascii"))
 insist(clr==(0,0) and not any(x.lower() in ("mscoree.dll","coreclr.dll","hostfxr.dll") for x in deps),"existing CLR dependency")
 return {"pe":"AMD64 PE32+","clr_directory":list(clr),"imports":deps}
insist(re.fullmatch("[0-9a-f]{40}",a.build_revision),"exact native Git revision required")
expected={
 "editor":{"fresh-editor-import","visible-full-editor","upstream-native-tests","native-cross-chunk-write","native-cross-chunk-verify","real-island-native-base","copy-original-QA-save","read-legacy-QA-save","original-10-full","original-10-persist","original-10-reset","original-20-bench","original-25-bench","transition-masks-render"},
 "export":{"export-debug","native-export-dig-and-fill"},"benchmark":{"warmed-three-profiles-one-launch"}}
checks={}
for phase,labels in expected.items():
 rs=json.loads(read(run/(phase+"-checks.json")))
 insist(len(rs)==len(labels) and {v['label'] for v in rs}==labels and all(v['ok'] and v['exit']==0 for v in rs),"incomplete/failed "+phase+" checks")
 checks[phase]=rs
 for row in rs:
  if row["label"]!="copy-original-QA-save":
   txt=read(run/(row["label"]+".log"))
   insist("custom_build."+a.build_revision[:9] in txt, "wrong native revision in "+row["label"])
bench=record("warmed-three-profiles-one-launch","NATIVE05_SUITE ")
insist(bench["launches"]==1 and bench["failures"]==0 and len(bench["profiles"])==3 and all(p["measured_s"]>=45 and p["frames"]>0 and p["edits"]>0 for p in bench["profiles"]),"invalid warmed suite")
sourcefiles=[p for p in (root/"bin").glob("godot.windows.*.x86_64*.exe") if "editor." in p.name or "template_debug." in p.name]
insist(len(sourcefiles)==4,"expected matched editor and template, normal and console")
exp=run/"windows-export"; sourcefiles.extend([exp/"VoxelTools05.exe",exp/"VoxelTools05.console.exe",exp/"VoxelTools05.pck"])
cmps={}
for target in ("editor","template_debug"):
 logs=sorted(evidence.glob(target+"-*.log"))
 insist(logs,"no build logs")
 final=logs[-1]
 insist(final.with_suffix(".exit").is_file() and read(final.with_suffix(".exit")).strip()=="0" and "scons: done building targets." in read(final),"build result missing: "+target)
 cmps[target]={"log":final.name,"last":read(final).splitlines()[-1]}
out.mkdir(exist_ok=True,parents=True)
insist(out.parent!=out and root not in out.parents,"handover must be outside the source tree")
binaryinfo={}
for src in sourcefiles:
 dest=out/("engine" if src.parent!=exp else "play")/src.name
 dest.parent.mkdir(parents=True,exist_ok=True)
 shutil.copyfile(src,dest)
 binaryinfo[str(dest.relative_to(out))]={"bytes":dest.stat().st_size,"sha256":sha(dest)}
 if dest.suffix==".exe":binaryinfo[str(dest.relative_to(out))].update(pe(dest))
for src in run.iterdir():
 if src.suffix.lower() in (".png",".json",".log") and src.is_file():
  dst=out/("captures" if src.suffix==".png" else "logs")/src.name;dst.parent.mkdir(exist_ok=True);shutil.copyfile(src,dst)
for m in cmps.values():shutil.copyfile(evidence/m["log"],out/"logs"/m["log"])
for src in (root/"misc/voxel_tools_05").glob("*.md"):
 dst=out/"docs"/src.name;dst.parent.mkdir(exist_ok=True);shutil.copyfile(src,dst)
for src in [root/"LICENSE.txt",root/"COPYRIGHT.txt",root/"modules/voxel/LICENSE.md",root/"modules/voxel/thirdparty/fast_noise_2/LICENSE",root/"modules/voxel/thirdparty/lz4/LICENSE",root/"modules/voxel/thirdparty/meshoptimizer/LICENSE.md"]:
 dst=out/"licenses"/src.relative_to(root);dst.parent.mkdir(exist_ok=True,parents=True);shutil.copyfile(src,dst)
for source,filename,lines in [("fast_noise/FastNoiseLite.h","FastNoiseLite-LICENSE.txt",22),("sqlite/sqlite3.h","SQLite-notice.txt",22)]:
 text=read(root/"modules/voxel/thirdparty"/source).splitlines()[:lines]
 (out/"licenses"/filename).write_text(chr(10).join(text)+chr(10),encoding="utf8")
native=read(run/"upstream-native-tests.log");testnames=re.findall(r"^Running test \x60([^\x60]+)\x60",native,re.M)
insist(len(testnames)>50 and len(set(testnames))==len(testnames) and "Voxel tests end" in native,"native tests incomplete")
results={"native_git_revision":a.build_revision,"builds":cmps,"native_upstream_tests":testnames,"checks":checks,"artifacts":binaryinfo,"benchmark":bench,
"legacy":record("read-legacy-QA-save","NATIVE05_LEGACY "),"transitions":record("transition-masks-render","NATIVE05_LOD "),
"island":record("real-island-native-base","NATIVE05_NTBASE "),"material_write":record("native-cross-chunk-write","NATIVE05_ACCESS_RESULT "),"material_restart":record("native-cross-chunk-verify","NATIVE05_ACCESS_RESULT ")}
(out/"REVIEW.json").write_text(json.dumps(results,indent=2)+"\n")
print("Complete:",out/"REVIEW.json",flush=True)

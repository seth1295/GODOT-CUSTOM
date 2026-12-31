"""Run isolated inherited module and native material adapter QA.
Never edits donor projects or uses their writable user:// data.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]

def sha(p):
    with p.open("rb") as f:
        return hashlib.file_digest(f,"sha256").hexdigest()

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ("editor","template-debug","voxel-fixtures","terrain-archive","out"):
        parser.add_argument("--"+name,type=Path,required=True)
    parser.add_argument("--legacy-db",type=Path)
    parser.add_argument("--height-source",type=Path,required=True)
    args=parser.parse_args()
    editor,template,fixtures,archive,out=(getattr(args,k).resolve() for k in
        ("editor","template_debug","voxel_fixtures","terrain_archive","out"))
    if not editor.is_file() or not template.is_file() or not archive.is_dir():
        parser.error("required engine artifacts/terrain archive missing")
    out.mkdir(parents=True,exist_ok=False)
    env=os.environ.copy()
    for key,name in (("APPDATA","appdata"),("LOCALAPPDATA","localappdata")):
        folder=out/name
        folder.mkdir()
        env[key]=str(folder)
    results={"editor_sha256":sha(editor),"template_sha256":sha(template),"checks":[]}
    def run(label,command,cwd,markers=(),timeout=240,delegated=False):
        command=[str(x) for x in command]
        start=time.monotonic()
        log=out/(label+".log")
        with log.open("w",encoding="utf8") as f:
            f.write(subprocess.list2cmdline(command)+"\n")
            f.flush()
            try:
                process=subprocess.run(command,cwd=cwd,env=env,stdout=f,stderr=subprocess.STDOUT,timeout=timeout)
                rc=process.returncode
            except subprocess.TimeoutExpired:
                rc=-1
        txt=log.read_text(encoding="utf8",errors="replace")
        # The unmodified upstream voxel runner owns its precisely scoped negative-test gate.
        errors=[] if delegated else [l for l in txt.splitlines() if any(t in l for t in
            ("ERROR:","Parse Error:","FATAL:","CrashHandler"))]
        missing=[m for m in markers if m not in txt]
        rec={"label":label,"exit":rc,"seconds":round(time.monotonic()-start,2),
             "errors":errors,"missing":missing,"ok":rc==0 and not errors and not missing}
        results["checks"].append(rec)
        (out/"regression-results.json").write_text(json.dumps(results,indent=2),encoding="utf8")
        print(label,rec["ok"],rc,errors[:3],missing,flush=True)
        return rec["ok"]
    def copy(source,dest):
        return Path(shutil.copytree(source,dest,ignore=shutil.ignore_patterns(".godot",".git","bin","obj","__pycache__")))
    def script(label,project,relative,markers=(),headless=True,extra=()):
        flags=["--headless"] if headless else ["--rendering-method","forward_plus","--rendering-driver","vulkan","--audio-driver","Dummy","--resolution","960x540"]
        return run(label,[editor,"--path",project,*flags,"--script",project/relative,*extra],project,markers)
    ocean=copy(ROOT/"modules/minamo/demo",out/"ocean")
    atmosphere=copy(ROOT/"modules/native_atmosphere/demo",out/"atmosphere")
    vox=copy(ROOT/"misc/voxel_tools_05",out/"voxel")
    empty=out/"native-adapter"
    empty.mkdir()
    (empty/"project.godot").write_text('[application]\nconfig/name="Assignment001 Native Adapter"\n[rendering]\nrenderer/rendering_method="forward_plus"\n',encoding="utf8")
    shutil.copy2(HERE/"material_native_patch.gd",empty/"material_native_patch.gd")
    checks=json.loads((vox/"fixture-sha256.json").read_text(encoding="utf8"))
    results["voxel_fixtures"]={}
    for name,digest in checks.items():
        src=args.height_source.resolve() if name=="height_meters.npy" else fixtures/name
        if not src.is_file() or sha(src)!=digest:
            raise RuntimeError("missing/mismatched original fixture: "+str(src))
        dst=vox/"demo"/name
        dst.parent.mkdir(parents=True,exist_ok=True)
        shutil.copy2(src,dst)
        results["voxel_fixtures"][name]=digest
    if args.legacy_db and args.legacy_db.is_file():
        dst=Path(env["APPDATA"])/"Godot/app_userdata/MazeWorld - Ground Pad/mazeworld_qa_20cm_12000mm.sqlite"
        dst.parent.mkdir(parents=True)
        # SQLite backup reads a consistent committed snapshot without altering the source.
        import sqlite3
        with sqlite3.connect(args.legacy_db.resolve().as_uri()+"?mode=ro",uri=True) as src, sqlite3.connect(dst) as dest:
            src.backup(dest)
        results["legacy_db_snapshot_sha256"]=sha(dst)
    for name,project in (("ocean",ocean),("atmosphere",atmosphere)):
        # Do not require the historical non-Mono preset for imported source fixtures.
        preset=project/"export_presets.cfg"
        if preset.is_file():preset.unlink()
        run(name+"-import",[editor,"--headless","--path",project,"--editor","--import"],project)
    script("minamo-native-replay",ocean,"headless.gd",("PASS native replay",))
    script("minamo-gpu-grid",ocean,"native_checks.gd",("Native GPU vs world sample checks",),False)
    run("minamo-weather",[editor,"--path",ocean,"--rendering-driver","vulkan","--audio-driver","Dummy","--resolution","960x540","--quit-after","500","--","--weather","--extended","--checks"],ocean,("PASS weather",))
    script("atmosphere-original",atmosphere,"tests/qa.gd",("RESULT: 15 passed; 0 failed",))
    script("atmosphere-parity",atmosphere,"tests/parity.gd",("failures=0",))
    script("atmosphere-clock",atmosphere,"tests/clock.gd",("Native clock advance/sleep:",))
    script("inherited-classes",atmosphere,"tests/inherited.gd",("registrations: true",))
    script("material-native-patch",empty,"material_native_patch.gd",("RTXQA_MATERIAL_NATIVE",'"failures":0'))
    common=[sys.executable,vox/"run_acceptance.py","--editor",editor,"--template",template,"--archive",archive]
    for phase in ("editor","export"):
        run("voxel-"+phase,common+["--out",out/("voxel-"+phase),"--phase",phase],vox,timeout=2400,delegated=True)
    return 0 if all(r["ok"] for r in results["checks"]) else 1

if __name__=="__main__":
    sys.exit(main())

"""Windows-only reproducible build/validation driver. No writes in reference projects."""
from pathlib import Path
import argparse, datetime, hashlib, json, os, shutil, subprocess, sys, time, uuid
parser=argparse.ArgumentParser()
parser.add_argument("--root",type=Path,default=Path(r"D:\GROK\MaterialPhysicsLab"))
parser.add_argument("--phase",choices=["baseline","native","package"],required=True)
a=parser.parse_args()
R=a.root.resolve(); E=R/"engine"; Q=R/"qa"; M=E/"misc/material_physics_lab"; B=E/"bin"
revision=subprocess.check_output(["git","-C",str(E),"rev-parse","HEAD"],text=True).strip()
if len(revision)!=40 or any(c not in "0123456789abcdef" for c in revision):raise SystemExit("Not a pinned Git revision")
feed_path=R/"nuget-feed"/revision
feature_packages=R/"nuget-feature-demo"/revision
L=M if M.is_dir() else R/"staging"; Q.mkdir(exist_ok=True)
env=os.environ.copy();env.update(TEMP=str(R/"temp"),TMP=str(R/"temp"),NUGET_PACKAGES=str(R/"nuget-packages"),DOTNET_CLI_HOME=str(R/"dotnet-home"),DOTNET_PROCESSOR_COUNT="4",DOTNET_CLI_TELEMETRY_OPTOUT="1",DOTNET_NOLOGO="1",UseSharedCompilation="false",MSBUILDDISABLENODEREUSE="1",BUILD_JOBS="4")
e=B/"godot.windows.editor.x86_64.mono.exe"
def run(label,argv,cwd=E,timeout=None):
    args=list(map(str,argv)); print(f"{label}: {subprocess.list2cmdline(args)}",flush=True)
    start=time.monotonic()
    progress={"step":label,"state":"running","utc":datetime.datetime.now(datetime.timezone.utc).isoformat(),"free_bytes":shutil.disk_usage(R).free,"command":args}
    (Q/"last-stage.json").write_text(json.dumps(progress,indent=2),"utf-8")
    with (Q/(label+".log")).open("w",encoding="utf-8",errors="replace") as w:
        if label.startswith("review-") and label!="review-summary" and os.name=="nt":
            # Sample only this test process; no system-wide or unrelated-agent telemetry.
            import ctypes
            from ctypes import wintypes
            class Mem(ctypes.Structure):
                _fields_=[("cb",wintypes.DWORD),("faults",wintypes.DWORD)]+[(n,ctypes.c_size_t) for n in ["peak_ws","ws","peak_paged","paged","peak_nonpaged","nonpaged","commit","peak_commit"]]
            query=ctypes.WinDLL("psapi").GetProcessMemoryInfo
            query.argtypes=[wintypes.HANDLE,ctypes.POINTER(Mem),wintypes.DWORD]
            p=subprocess.Popen(args,cwd=cwd,env=env,stdout=w,stderr=subprocess.STDOUT);memory=[]
            while p.poll() is None:
                m=Mem();m.cb=ctypes.sizeof(m)
                if query(int(p._handle),ctypes.byref(m),m.cb):memory.append([time.monotonic()-start,m.ws,m.peak_ws,m.commit])
                if timeout and time.monotonic()-start>timeout:p.kill();p.wait();raise SystemExit(label+" timed out")
                time.sleep(.25)
            (Q/(label+"-rss.json")).write_text(json.dumps({"columns":["elapsed_s","working_set_bytes","peak_working_set_bytes","private_commit_approx_bytes"],"rows":memory}))
        else:
            p=subprocess.run(args,cwd=cwd,env=env,stdout=w,stderr=subprocess.STDOUT,timeout=timeout)
    with (Q/"job-status.jsonl").open("a",encoding="utf-8") as w:
        w.write(json.dumps(dict(step=label,exit=p.returncode,elapsed=round(time.monotonic()-start,2),utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),command=args))+"\n")
    progress.update(state="passed" if not p.returncode else "failed",exit=p.returncode,elapsed=round(time.monotonic()-start,2))
    (Q/"last-stage.json").write_text(json.dumps(progress,indent=2),"utf-8")
    if p.returncode:raise SystemExit(f"{label} failed ({p.returncode}), see {Q/(label+'.log')}")
def scons(target):
    run("build-"+target,[sys.executable,"-m","SCons","platform=windows","arch=x86_64","target="+target,"d3d12=no","accesskit=no","optimize=speed","debug_symbols=no","module_mono_enabled=yes","-j4"])
def managed(prefix,feed=True):
    run(prefix+"-glue",[e,"--headless","--generate-mono-glue",E/"modules/mono/glue"],timeout=180)
    args=[sys.executable,E/"modules/mono/build_scripts/build_assemblies.py","--godot-output-dir",B,"--godot-platform","windows"]
    if feed:args+=["--push-nupkgs-local",feed_path]
    run(prefix+"-assemblies",args)
    if feed:
        # The fork's assembly driver owns package locations; push its generated SDK and bindings to a private local feed.
        packages={p.name.lower() for p in feed_path.rglob("*.nupkg")}
        expected=["godot.net.sdk.","godotsharp.","godotsharpeditor.","godot.sourcegenerators."]
        missing=[n for n in expected if not any(f.startswith(n) for f in packages)]
        if missing:raise SystemExit(f"Custom NuGet feed missing {missing}; available: {sorted(packages)}")
        env["NUGET_PACKAGES"]=str(feature_packages)
def inherited(prefix):
    run(prefix+"-inherited",[e,"--headless","--path",R/"baseline-probe","-s","res://inherited_probe.gd"],timeout=180)
    if "INHERITED_OK" not in (Q/(prefix+"-inherited.log")).read_text(errors="replace"):raise SystemExit("Inherited probe lacked success marker")
def terminal(script):return ["powershell.exe","-NoProfile","-File",script,"-Root",R,"-Feed",feed_path]
run("prepare-"+a.phase,terminal(L/"scripts/prepare.ps1"))
if a.phase=="baseline":
    fmt=shutil.which("clang-format")
    source=R/"staging"
    if fmt and source.exists():
        cpp=[str(p) for folder in ["module","tests"] for p in (source/folder).iterdir() if p.suffix in [".h",".cpp"]]
        if cpp:run("format-new-source",[fmt,"-i","-style=file:"+str(E/".clang-format"),*cpp])
    managed("baseline",False); inherited("baseline");sys.exit(0)
if a.phase=="native":
    run("mechanics",["cmd.exe","/d","/c",str(L/"scripts/mechanics_tests.cmd"),str(R)])
    scons("editor");managed("feature");inherited("feature")
    run("managed-demo",["dotnet","build","-c","Debug","--force","-m:4","-p:UseSharedCompilation=false"],R/"demo")
    run("import",[e,"--headless","--editor","--import","--path",R/"demo"],timeout=240)
    run("typed-csharp",[e,"--headless","--path",R/"demo","res://BindingProbe.tscn"],timeout=150)
    if "MPL_TYPED_CSHARP=True" not in (Q/"typed-csharp.log").read_text(errors="replace"):raise SystemExit("C# smoke lacked success marker")
    profile="qa-"+uuid.uuid4().hex[:8]
    for scene in ["stations","island"]:
        for phase in ["edit","reload"]:
            cmd=[e,"--headless","--path",R/"demo","--","--qa="+phase,"--profile="+profile]
            if scene=="island":cmd.append("--island")
            label="real-"+scene+"-"+phase;run(label,cmd,timeout=360)
            ok="MPL_RELOAD" if phase=="reload" else "MPL_REAL_VOXELS_OK"
            if ok not in (Q/(label+".log")).read_text(errors="replace"):raise SystemExit(label+" lacks success marker")

    # Registered renderer/physics on the real PC, not generated or composited illustration.
    for scene,station in [("stations",i) for i in range(10)]+[("island",0)]:
        label=f"review-{scene}-{station}"
        target=Q/"captures"/label;target.mkdir(parents=True,exist_ok=True)
        cmd=[e,"--path",R/"demo","--rendering-method","forward_plus","--resolution","960x540"]
        if scene=="island" or station==2:cmd+=["--write-movie",target/"live.avi","--fixed-fps","20"]
        cmd+=["--","--review",f"--station={station}","--profile="+profile+"-"+label,"--out="+str(target)]
        if scene=="island":cmd.append("--island")
        run(label,cmd,timeout=240)
        if "MPL_REVIEW_OK" not in (Q/(label+".log")).read_text(errors="replace"):raise SystemExit("visual run lacked success marker")
        if not (target/"before.png").is_file() or not (target/"after.png").is_file():raise SystemExit("Missing render")
    run("review-summary",[sys.executable,L/"scripts/review_results.py",Q])
    sys.exit(0)
env["NUGET_PACKAGES"]=str(feature_packages)
scons("template_debug");scons("template_release")
out=R/"dist";out.mkdir(exist_ok=True)
for f in B.glob("godot.windows.*.x86_64.mono*.exe"):shutil.copy2(f,out/f.name)
shutil.copytree(B/"GodotSharp",out/"GodotSharp",dirs_exist_ok=True)
for f in B.glob("*.dll"):shutil.copy2(f,out/f.name)
notice=out/"notices";notice.mkdir(exist_ok=True)
for f in [E/"LICENSE.txt",E/"COPYRIGHT.txt",R/"demo/addons/zylann.voxel/LICENSE.md",M/"docs/DEPENDENCIES.md"]:
    if f.is_file():shutil.copy2(f,notice/("VoxelTools-LICENSE.md" if f.name=="LICENSE.md" else f.name))
run("commit-id",["git","rev-parse","HEAD"])
(R/"dist/SOURCE-REVISION.txt").write_text((Q/"commit-id.log").read_text().strip()+"\n")
engine_sha=(Q/"commit-id.log").read_text().strip()
dist_editor=out/e.name
dist_console=out/"godot.windows.editor.x86_64.mono.console.exe"
bins=[dist_editor,dist_console]+[out/("godot.windows.template_"+t+".x86_64.mono.exe") for t in ["debug","release"]]
if any(not b.is_file() for b in bins):raise SystemExit("Missing required editor/console/template: "+str([b for b in bins if not b.is_file()]))
if not (out/"GodotSharp/Api/Debug/GodotSharp.dll").is_file():raise SystemExit("Packaged assembly is missing")
def digest(p):
    h=hashlib.sha256()
    with p.open("rb") as f:
        for b in iter(lambda:f.read(1024*1024),b""):h.update(b)
    return h.hexdigest()
(out/"BINARIES-SHA256.txt").write_text("".join(digest(p)+"  "+p.name+"\n" for p in bins))
run("dist-console-version",[dist_console,"--version"],cwd=out,timeout=80)
if engine_sha[:9] not in (Q/"dist-console-version.log").read_text(errors="replace"):raise SystemExit("Shipped console/editor does not report the recorded revision")
run("dist-editor-project",[dist_editor,"--editor","--path",R/"demo","res://MaterialLab.tscn","--rendering-method","forward_plus","--resolution","960x540","--quit-after","90"],cwd=out,timeout=240)
run("dist-typed-csharp",[dist_editor,"--headless","--path",R/"demo","res://BindingProbe.tscn"],cwd=out,timeout=150)
if "MPL_TYPED_CSHARP=True" not in (Q/"dist-typed-csharp.log").read_text(errors="replace"):raise SystemExit("Shipped editor did not run typed .NET binding")
for typ in ["debug","release"]:
    exe=R/"out"/(typ+"/MaterialPhysicsLab.exe");exe.parent.mkdir(exist_ok=True,parents=True)
    run("export-"+typ,[dist_editor,"--headless","--path",R/"demo","--export-"+typ,"Windows Desktop",exe],timeout=900)
    run("run-export-"+typ,[exe,"--headless","res://BindingProbe.tscn"],cwd=exe.parent,timeout=180)
    if "MPL_TYPED_CSHARP=True" not in (Q/("run-export-"+typ+".log")).read_text(errors="replace"):raise SystemExit("exported C# success marker missing")

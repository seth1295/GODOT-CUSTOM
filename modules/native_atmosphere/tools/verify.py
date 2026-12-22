"""Build, validate, export and run the original atmosphere suite. Always run from a visible terminal."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time

MODULE = Path(__file__).resolve().parents[1]
ENGINE = MODULE.parents[1]
def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("phase", choices=["build", "test", "benchmark"])
    ap.add_argument("--out", type=Path, required=True)
    ap.add_argument("--cache", type=Path)
    args = ap.parse_args()
    out = args.out.resolve()
    if out == ENGINE or ENGINE in out.parents:
        ap.error("--out must be outside the engine worktree")
    out.mkdir(parents=True, exist_ok=True)
    for n in ["temp", "logs", "export"]:
        (out/n).mkdir(exist_ok=True)
    env = dict(os.environ, TMP=str(out / "temp"), TEMP=str(out / "temp"), PYTHONUNBUFFERED="1")
    runtime_errors=("SCRIPT ERROR:", "SHADER ERROR:", "ERROR:")
    def run(name, cmd, cwd=ENGINE, check_errors=True):
        cmd = list(map(str,cmd))
        start = time.time()
        with (out/"logs"/(name+".log")).open("w",encoding="utf-8") as fp:
            def emit(s):
                print(s,flush=True)
                print(s,file=fp,flush=True)
            emit("COMMAND "+subprocess.list2cmdline(cmd))
            errors=[]
            p=subprocess.Popen(cmd,cwd=cwd,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,errors="replace")
            for ln in p.stdout:
                line=ln.rstrip()
                emit(line)
                if any(e in line for e in runtime_errors): errors.append(line)
            code=p.wait()
            emit(f"EXIT {code} WALL_S {time.time()-start:.3f}")
            if code or (check_errors and errors):
                raise SystemExit(f"{name}: process {code}, diagnostics: {errors[:4]}")
    suffix = "windows.{}.x86_64"
    editor=ENGINE/"bin"/("godot."+suffix.format("editor")+".console.exe")
    template=ENGINE/"bin"/("godot."+suffix.format("template_debug")+".exe")
    proj=out/"demo"
    export=out/"export"/"NativeAtmosphere.exe"
    if args.phase=="build":
        for target in ("editor","template_debug"):
            command=[sys.executable, "-u", "-m", "SCons", "platform=windows","arch=x86_64","target="+target,"module_mono_enabled=no","optimize=speed","debug_symbols=no","angle=no","d3d12=no","accesskit=no","-j4"]
            if (ENGINE/"modules"/"voxel"/"config.py").exists():
                command.extend(["voxel_sqlite=yes","voxel_tests="+("yes" if target=="editor" else "no")])
            if args.cache:
                command.extend(["--cache-readonly","cache_path="+args.cache.resolve().as_posix(),"cache_limit=0"])
            run("build-"+target,command,check_errors=False)
        return
    phase_start = time.time()
    if args.phase=="test":
        shutil.copytree(MODULE/"demo",proj,dirs_exist_ok=True,ignore=shutil.ignore_patterns(".godot","Review","*.pck","*.exe"))
        preset=proj/"export_presets.cfg"
        text=preset.read_text(encoding="utf-8").replace("[preset.0.options]","[preset.0.options]\ncustom_template/debug=\""+template.as_posix()+"\"\napplication/modify_resources=false")
        preset.write_text(text,encoding="utf-8")
        run("editor-import",[editor,"--headless","--path",proj,"--import"])
        for script in ("qa","parity","clock","inherited"):
            run(script,[editor,"--headless","--path",proj,"--script",f"res://tests/{script}.gd"])
        run("editor-open",[editor,"--editor","--path",proj,"--rendering-method","forward_plus","--rendering-driver","vulkan","--quit-after","120","res://Viewer.tscn"])
        run("windows-export",[editor,"--headless","--path",proj,"--export-debug","Windows Desktop", export])
        run("export-smoke",[export,"--rendering-method","forward_plus","--rendering-driver","vulkan","--","--smoke09"],cwd=export.parent)
    else:
        run("benchmark-30",[export,"--rendering-method","forward_plus","--rendering-driver","vulkan","--resolution","1280x720","--","--benchmark"],cwd=export.parent)
    review=Path(os.environ["APPDATA"])/"Godot"/"app_userdata"/"Native Atmosphere 09"/"Review"
    if review.exists():
        # Keep test and benchmark evidence separate; never rewrite prior unrelated results.
        dest=out/("captures-"+args.phase)
        dest.mkdir(exist_ok=True)
        if args.phase=="test":
            smoke = review/"smoke09.png"
            if smoke.stat().st_mtime < phase_start - 2:
                raise SystemExit("Stale export smoke capture")
            shutil.copy2(smoke, dest)
        else:
            import csv
            table=review/"benchmark_native.csv"
            if table.stat().st_mtime < phase_start - 2:
                raise SystemExit("Stale benchmark evidence")
            rows=list(csv.DictReader(table.read_text(encoding="utf-8").splitlines()))
            if len({(r["case"],r["quality"]) for r in rows})!=30 or any(float(r["mean_viewport_gpu_ms"])<=0 for r in rows):
                raise SystemExit("Benchmark incomplete or has missing GPU timestamps")
            for f in [table]+list(review.glob("depth_*.png"))+list(review.glob("diagnostic_*.png")):
                shutil.copy2(f,dest)
    else:
        raise SystemExit("Expected review directory not created")
if __name__ == "__main__":
    main()

"""Run identical visible render workloads on separately built binaries.
Never run during compilation, recording, or other GPU workloads. No source
project or user settings are modified. GPU profile collection is enabled
in every matched run and its overhead is therefore part of the measurement.
"""
import argparse
import ctypes
from ctypes import wintypes
import hashlib
import json
import math
import os
import re
from pathlib import Path
import shutil
import statistics
import subprocess
import time

HERE = Path(__file__).resolve().parent

class Counters(ctypes.Structure):
    _fields_ = [("cb", wintypes.DWORD), ("PageFaultCount", wintypes.DWORD)] + [
        (n, ctypes.c_size_t) for n in ("PeakWorkingSetSize", "WorkingSetSize",
         "QuotaPeakPagedPoolUsage", "QuotaPagedPoolUsage", "QuotaPeakNonPagedPoolUsage",
         "QuotaNonPagedPoolUsage", "PagefileUsage", "PeakPagefileUsage", "PrivateUsage")]

def memory(process):
    if os.name != "nt":
        return None
    c = Counters()
    c.cb = ctypes.sizeof(c)
    if not ctypes.windll.psapi.GetProcessMemoryInfo(wintypes.HANDLE(int(process._handle)),
                                                    ctypes.byref(c), c.cb):
        return None
    return {"working_set_bytes": c.WorkingSetSize, "private_bytes": c.PrivateUsage,
            "peak_working_set_bytes": c.PeakWorkingSetSize}

def gpu_state():
    try:
        r = subprocess.run(["nvidia-smi", "--query-gpu=name,driver_version,memory.total,memory.used,temperature.gpu,pstate,power.draw",
                            "--format=csv,noheader,nounits"], capture_output=True, text=True, timeout=10)
        return {"exit": r.returncode, "raw": r.stdout.strip(), "error": r.stderr.strip()}
    except (OSError, subprocess.TimeoutExpired) as e:
        return {"unavailable": str(e)}

def percentile(values, p):
    v = sorted(values)
    pos = (len(v)-1)*p
    lo, hi = math.floor(pos), math.ceil(pos)
    return v[lo] + (v[hi]-v[lo])*(pos-lo)

def stats(values):
    return {"mean": statistics.fmean(values), "p50": percentile(values, .50),
            "p95": percentile(values, .95), "p99": percentile(values, .99), "max": max(values)}

def sha(path):
    h=hashlib.sha256()
    with path.open("rb") as f:
        for b in iter(lambda:f.read(1024*1024),b""):
            h.update(b)
    return h.hexdigest()

def run(binary, root, label, mode, workload, args, renderer="forward_plus"):
    folder=root/label
    folder.mkdir()
    project=folder/"project"
    shutil.copytree(HERE/"render",project,ignore=shutil.ignore_patterns(".godot"))
    env=os.environ.copy()
    env["APPDATA"]=str(folder/"appdata")
    env["LOCALAPPDATA"]=str(folder/"localappdata")
    for k in ("APPDATA","LOCALAPPDATA"):
        Path(env[k]).mkdir()
    driver="vulkan" if renderer=="forward_plus" else "opengl3"
    cmd=[str(binary),"--path",str(project),"--rendering-method",renderer,"--rendering-driver",driver,
         "--fullscreen","--resolution","3440x1440","--audio-driver","Dummy","--disable-vsync",
         "--gpu-profile","--log-file",str(folder/"engine.log"),"--script","res://bench.gd","--","--mode="+mode,
         "--workload="+workload,"--out="+folder.as_posix(),"--warmup-seconds="+str(args.warmup_seconds),
         "--measure-seconds="+str(args.measure_seconds)]
    report={"label":label,"command":cmd,"binary_sha256":sha(binary),"gpu_before":gpu_state(),
            "memory_samples":[],"errors":[]}
    start=time.monotonic()
    deadline=min(start+args.timeout,getattr(args,"deadline",float("inf")))
    with (folder/"run.log").open("w",encoding="utf-8") as f:
        proc=subprocess.Popen(cmd,env=env,cwd=project,stdout=f,stderr=subprocess.STDOUT)
        while proc.poll() is None:
            sample=memory(proc)
            if sample:
                sample["seconds"]=time.monotonic()-start
                report["memory_samples"].append(sample)
            if time.monotonic()>=deadline:
                proc.terminate()
                try: proc.wait(timeout=2)
                except subprocess.TimeoutExpired:
                    proc.kill();proc.wait()
                report["errors"].append("timeout")
                break
            time.sleep(.25)
        report["exit"]=proc.wait()
    report["gpu_after"]=gpu_state()
    report["seconds"]=time.monotonic()-start
    log=(folder/"run.log").read_text(encoding="utf-8",errors="replace")
    if (folder/"engine.log").is_file():
        log+="\n"+(folder/"engine.log").read_text(encoding="utf-8",errors="replace")
    report["errors"] += [l for l in log.splitlines() if any(s in l for s in
        ("SCRIPT ERROR:","Parse Error:","ERROR:","FATAL:","CrashHandler"))]
    if report["exit"]!=0 or "RTXQA_RENDER_COMPLETE" not in log:
        report["errors"].append("process exit or completion marker failed")
    try:
        result=json.loads((folder/"frames.json").read_text(encoding="utf-8"))
        rows=result["samples"]
        if result["size"]!=[3440,1440] or not result.get("fullscreen") or not rows:
            report["errors"].append("unexpected fullscreen resolution or empty frame samples")
        if result.get("warmup_seconds",0)<args.warmup_seconds or result.get("measurement_seconds",0)<args.measure_seconds:
            report["errors"].append("minimum timed warmup/measurement not met")
        if result["renderer"]!=renderer or result["driver"]!=driver or result["mode_requested"]!=mode:
            report["errors"].append("unexpected rendering configuration")
        if mode in ("rtx","rtx-dlss") and not (result["pathtracing_requested"] and result["rt_pipeline_capability"]):
            report["errors"].append("RTX request/capability not established")
        # Marker is emitted at the actual path-tracing dispatch site, not just when enabled.
        marker="Pathtracer" in result.get("timestamp_names",[]) or bool(re.search(r"(?m)^\s*-?Pathtracer:\s*[0-9.]+ms",log))
        report["pathtracer_dispatch_marker"]=marker
        if mode in ("rtx","rtx-dlss") and not marker:
            report["errors"].append("no path-tracing dispatch evidence")
        if mode in ("raster","dlss") and marker:
            report["errors"].append("unexpected path-tracing dispatch in raster run")
        if mode in ("dlss","rtx-dlss"):
            report["dlss_dispatch_marker"]="DLSS" in result.get("timestamp_names",[]) or bool(re.search(r"(?m)^\s*-?DLSS:\s*[0-9.]+ms",log))
            if not report["dlss_dispatch_marker"] or abs(result.get("scaling_scale",1)-0.667)>0.01:
                report["errors"].append("DLSS dispatch/scaling evidence missing")
        if not (folder/"frame.png").is_file():
            report["errors"].append("missing viewport screenshot")
        metrics={}
        for key in ("frame_ms","render_cpu_ms","setup_cpu_ms","gpu_ms","engine_ram_bytes","engine_video_bytes"):
            values=[float(x[key]) for x in rows]
            if not values or any(not math.isfinite(x) or x<0 for x in values):
                raise ValueError("invalid "+key)
            metrics[key]=stats(values)
        if renderer=="forward_plus" and (metrics["gpu_ms"]["p50"]<=0 or metrics["render_cpu_ms"]["p50"]<=0):
            report["errors"].append("missing valid CPU/GPU render timers")
        report["metrics"]=metrics
        if workload=="mixed":
            report["focused_frame_fraction"]=sum(bool(x.get("focused")) for x in rows)/len(rows)
            if report["focused_frame_fraction"]<0.95:
                report["errors"].append("fullscreen foreground not maintained")
            phases={}
            for phase in ("static","orbit"):
                selected=[x for x in rows if x.get("workload_phase")==phase]
                elapsed=sum(x["frame_ms"] for x in selected)/1000
                if not selected or elapsed<args.measure_seconds/2-0.5:
                    report["errors"].append("incomplete "+phase+" segment")
                else:
                    phases[phase]={"seconds":elapsed,"frames":len(selected),"frame_ms":stats([x["frame_ms"] for x in selected])}
            report["workload_segments"]=phases
        report["configuration"]={k:v for k,v in result.items() if k!="samples"}
    except (OSError,ValueError,KeyError,TypeError) as e:
        report["errors"].append("invalid frame evidence: "+str(e))
    if report["memory_samples"]:
        report["peak_working_set_bytes"]=max(s["peak_working_set_bytes"] for s in report["memory_samples"])
        report["max_sampled_private_bytes"]=max(s["private_bytes"] for s in report["memory_samples"])
    else:
        report["errors"].append("process RAM sampling unavailable")
    report["ok"]=not report["errors"]
    (folder/"report.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
    print(label, "PASS" if report["ok"] else "FAIL", report["errors"][:3],flush=True)
    return report

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--baseline",type=Path,required=True)
    p.add_argument("--integrated",type=Path,required=True)
    p.add_argument("--out",type=Path,required=True)
    p.add_argument("--repeats",type=int,default=3)
    p.add_argument("--warmup-seconds",type=float,default=30.0)
    p.add_argument("--measure-seconds",type=float,default=60.0)
    p.add_argument("--timeout",type=int,default=900)
    p.add_argument("--plan-only",action="store_true")
    a=p.parse_args()
    if min(a.repeats,a.timeout)<1 or a.warmup_seconds<30 or a.measure_seconds<60: p.error("positive settings and at least 30s warmup / 60s measurement required")
    a.baseline=a.baseline.resolve();a.integrated=a.integrated.resolve()
    a.out=a.out.resolve()
    configs=[("baseline",a.baseline,"raster"),("integrated-off",a.integrated,"raster"),
             ("integrated-on",a.integrated,"rtx")]
    if a.plan_only:
        print(json.dumps({"configs":[(n,str(b),m) for n,b,m in configs],
                         "workloads":["static","orbit"],"resolution":[3440,1440],"fullscreen":True,
                         "repeats":a.repeats,"warmup_seconds":a.warmup_seconds,"measure_seconds":a.measure_seconds},indent=2))
        return 0
    if not a.baseline.is_file() or not a.integrated.is_file(): p.error("missing engine executable")
    if any(b.name.lower().endswith(".console.exe") for b in (a.baseline,a.integrated)):
        p.error("use actual GUI binaries, not console launchers, for process RAM measurements")
    if a.baseline==a.integrated or sha(a.baseline)==sha(a.integrated): p.error("baseline and integrated binaries must differ")
    a.out.mkdir(parents=True,exist_ok=False)
    reports=[]
    for rep in range(a.repeats):
        order=configs[rep%len(configs):]+configs[:rep%len(configs)]
        for workload in ("static","orbit"):
            for name,binary,mode in order:
                reports.append(run(binary,a.out,f"{name}-{workload}-{rep+1}",mode,workload,a))
                (a.out/"all-runs.json").write_text(json.dumps(reports,indent=2),encoding="utf-8")
                time.sleep(5)
    reports.append(run(a.integrated,a.out,"integrated-compatibility","raster","static",a,"gl_compatibility"))
    (a.out/"all-runs.json").write_text(json.dumps(reports,indent=2),encoding="utf-8")
    return 0 if all(r["ok"] for r in reports) else 1

if __name__=="__main__":
    raise SystemExit(main())

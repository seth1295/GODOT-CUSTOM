"""Visible native-resolution integration QA, with a hard 600-second suite budget.
All distinct rendering modes retained; one mixed static/orbit sample per mode.
Missing or interrupted cases are recorded, never treated as passes.
"""
import argparse,json,time,shutil,sys
from pathlib import Path
from types import SimpleNamespace
import run_render

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for name in ("editor","baseline","out"):p.add_argument("--"+name,type=Path,required=True)
    a=p.parse_args()
    start=time.monotonic()
    deadline=start+600
    editor=a.editor.resolve()
    baseline=a.baseline.resolve()
    out=a.out.resolve()
    if not editor.is_file():p.error("missing integrated editor")
    out.mkdir(parents=True,exist_ok=False)
    stripped=out/"no-vendor"
    stripped.mkdir()
    bare=Path(shutil.copy2(editor,stripped/editor.name))
    if (editor.parent/"GodotSharp").is_dir():shutil.copytree(editor.parent/"GodotSharp",stripped/"GodotSharp")
    (stripped/"_sc_").touch()
    cases=[
        ("streamline-rtx",editor,"rtx","forward_plus"),
        ("streamline-dlss",editor,"dlss","forward_plus"),
        ("streamline-ray-reconstruction",editor,"rtx-dlss","forward_plus"),
        ("streamline-raster",editor,"raster","forward_plus"),
        ("no-vendor-rtx",bare,"rtx","forward_plus"),
        ("no-vendor-raster",bare,"raster","forward_plus"),
        ("compatibility",editor,"raster","gl_compatibility"),
        ("baseline-raster",baseline,"raster","forward_plus")]
    reports=[]
    def save():
        (out/"suite.json").write_text(json.dumps({"cap_seconds":600,"elapsed_seconds":time.monotonic()-start,
          "warmup_seconds":8,"measurement_seconds":20,"resolution":[3440,1440],
          "planned_cases":[x[0] for x in cases],"results":reports},indent=2),encoding="utf8")
    save()
    for i,(label,binary,mode,renderer) in enumerate(cases):
        if not binary.is_file():
            reports.append({"label":label,"ok":False,"status":"blocked","errors":["exact baseline executable not built"]})
        elif deadline-time.monotonic()<35:
            reports.append({"label":label,"ok":False,"status":"not run","errors":["suite time cap"]})
        else:
            print("START",label,flush=True)
            args=SimpleNamespace(warmup_seconds=8.0,measure_seconds=20.0,
                timeout=min(65.0,max(1.0,deadline-time.monotonic()-12)),deadline=deadline-12)
            try:
                reports.append(run_render.run(binary,out,label,mode,"mixed",args,renderer))
            except Exception as e:
                reports.append({"label":label,"ok":False,"errors":[repr(e)]})
        save()
    print("COMPLETE",round(time.monotonic()-start,2),"seconds",flush=True)
    return 0 if all(r["ok"] for r in reports) else 1
if __name__=="__main__":sys.exit(main())

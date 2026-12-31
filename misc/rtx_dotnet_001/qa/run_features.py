"""Timed integrated renderer feature checks, NOT matched performance results."""
import argparse
import json
from pathlib import Path
import shutil
from types import SimpleNamespace
import run_render

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--editor",type=Path,required=True)
    p.add_argument("--out",type=Path,required=True)
    a=p.parse_args()
    editor=a.editor.resolve()
    out=a.out.resolve()
    if not editor.is_file() or editor.name.endswith(".console.exe"):
        p.error("provide the exact native editor binary")
    out.mkdir(parents=True,exist_ok=False)
    args=SimpleNamespace(warmup=120,frames=300,warmup_seconds=30.0,measure_seconds=60.0,timeout=900)
    # Copy the exact native executable and managed support, but no proprietary vendor DLLs.
    stripped=out/"no-vendor"
    stripped.mkdir()
    bare=Path(shutil.copy2(editor,stripped/editor.name))
    if (editor.parent/"GodotSharp").is_dir():
        shutil.copytree(editor.parent/"GodotSharp",stripped/"GodotSharp")
    (stripped/"_sc_").touch()
    reports=[]
    for label,binary,mode,renderer in [
        ("no-vendor-raster",bare,"raster","forward_plus"),
        ("no-vendor-rtx",bare,"rtx","forward_plus"),
        ("streamline-raster",editor,"raster","forward_plus"),
        ("streamline-rtx",editor,"rtx","forward_plus"),
        ("streamline-dlss",editor,"dlss","forward_plus"),
        ("streamline-ray-reconstruction",editor,"rtx-dlss","forward_plus"),
        ("compatibility",editor,"raster","gl_compatibility")]:
        reports.append(run_render.run(binary,out,label,mode,"orbit",args,renderer))
        (out/"feature-results.json").write_text(json.dumps(reports,indent=2),encoding="utf8")
    return 0 if all(r["ok"] for r in reports) else 1

if __name__=="__main__":
    raise SystemExit(main())

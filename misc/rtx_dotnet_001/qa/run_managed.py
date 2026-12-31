"""Build and verify a C# QA project using exact editor/template artifacts.
Run from an idle workstation. Does not install global NuGet sources or templates.
"""
import argparse
from pathlib import Path
import hashlib
import json
import os
import shutil
import subprocess
import sys
import time
from xml.sax.saxutils import quoteattr

HERE=Path(__file__).resolve().parent

def digest(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f,"sha256").hexdigest()

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for name in ("editor","template-debug","template-release","feed","out"):
        p.add_argument("--"+name,type=Path,required=True)
    p.add_argument("--plan-only",action="store_true")
    a=p.parse_args()
    editor, debug, release, feed, out=[getattr(a,k).resolve() for k in
        ("editor","template_debug","template_release","feed","out")]
    project=out/"project"
    csproj=project/"Assignment001.ManagedQA.csproj"
    paths=[editor,debug,release]
    if editor.name.lower().endswith(".console.exe"):
        native_editor=editor.with_name(editor.name[:-len(".console.exe")]+".exe")
        paths.append(native_editor)
    stages=[
        ("restore",["dotnet","restore",csproj,"--configfile",project/"NuGet.Config"]),
        ("build",["dotnet","build",csproj,"--no-restore","--configuration","Debug"]),
        ("editor-import",[editor,"--headless","--path",project,"--editor","--import"]),
        ("editor-run",[editor,"--path",project,"--rendering-method","forward_plus","--rendering-driver","vulkan",
                       "--audio-driver","Dummy","--","--capture="+str(out/"editor-run.png")]),
    ]
    for kind in ("debug","release"):
        folder=out/("export-"+kind)
        exe=folder/"ManagedQA.exe"
        stages += [
            ("export-"+kind,[editor,"--headless","--path",project,"--export-"+kind,"Windows Desktop",exe]),
            ("standalone-"+kind,[exe,"--rendering-method","forward_plus","--rendering-driver","vulkan",
                                 "--audio-driver","Dummy","--","--capture="+str(out/("standalone-"+kind+".png"))])
        ]
    if a.plan_only:
        for name,cmd in stages:print(name,subprocess.list2cmdline([str(x) for x in cmd]))
        return 0
    if not all(x.is_file() for x in paths) or not feed.is_dir():p.error("missing exact build artifacts or feed")
    if not list(feed.glob("Godot.NET.Sdk*.nupkg")) and not list(feed.rglob("godot.net.sdk*.nupkg")):
        p.error("matching Godot.NET.Sdk package not found in local feed")
    out.mkdir(parents=True,exist_ok=False)
    shutil.copytree(HERE/"managed",project,ignore=shutil.ignore_patterns(".godot","bin","obj"))
    (project/"NuGet.Config").write_text(
        '<?xml version="1.0" encoding="utf-8"?>\n<configuration><packageSources><clear/>'
        '<add key="local-engine" value='+quoteattr(str(feed))+'/><add key="nuget.org" value="https://api.nuget.org/v3/index.json"/>'
        '</packageSources><packageSourceMapping><packageSource key="local-engine"><package pattern="Godot*"/></packageSource>'
        '<packageSource key="nuget.org"><package pattern="*"/></packageSource></packageSourceMapping></configuration>\n',encoding="utf-8")
    (project/"export_presets.cfg").write_text(
        '[preset.0]\nname="Windows Desktop"\nplatform="Windows Desktop"\nrunnable=true\n'
        'export_filter="all_resources"\ninclude_filter=""\nexclude_filter=""\nexport_path=""\n[preset.0.options]\ncustom_template/debug="'+debug.as_posix()+
        '"\ncustom_template/release="'+release.as_posix()+'"\nbinary_format/architecture="x86_64"\n'
        'binary_format/embed_pck=false\napplication/modify_resources=false\ndotnet/embed_build_outputs=false\n',encoding="utf-8")
    for kind in ("debug","release"):(out/("export-"+kind)).mkdir()
    env=os.environ.copy()
    for key,dirname in (("NUGET_PACKAGES","nuget-packages"),("NUGET_HTTP_CACHE_PATH","nuget-http"),
                         ("DOTNET_CLI_HOME","dotnet-home"),("APPDATA","appdata"),("LOCALAPPDATA","localappdata")):
        target=out/dirname;target.mkdir();env[key]=str(target)
    env["DOTNET_CLI_TELEMETRY_OPTOUT"]="1"
    records={"binaries":{str(x):digest(x) for x in paths},"packages":{str(x.relative_to(feed)):digest(x) for x in feed.rglob("*.nupkg")},"stages":[]}
    for label,cmd in stages:
        command=[str(x) for x in cmd]
        # Standalone tests run in the exported directory, never the editor/project root.
        cwd=Path(cmd[0]).parent if label.startswith("standalone-") else project
        start=time.monotonic()
        log=out/(label+".log")
        if label.startswith(("standalone-","editor-","export-")):
            command[1:1]=["--log-file",str(out/(label+"-engine.log"))]
        with log.open("w",encoding="utf-8") as f:
            f.write(subprocess.list2cmdline(command)+"\n");f.flush()
            try:
                result=subprocess.run(command,cwd=cwd,env=env,stdout=f,stderr=subprocess.STDOUT,timeout=300)
                code=result.returncode
            except subprocess.TimeoutExpired:code=-1
        txt=log.read_text(encoding="utf-8",errors="replace")
        engine_log=out/(label+"-engine.log")
        if engine_log.is_file():txt+="\n"+engine_log.read_text(encoding="utf-8",errors="replace")
        errors=[l for l in txt.splitlines() if any(t in l for t in ("SCRIPT ERROR:","ERROR:","Parse Error:","FATAL:","error CS","CrashHandler"))]
        if label.startswith("standalone-") or label=="editor-run":
            for marker in ("RTXQA_MANAGED_COMPLETE=true","RTXQA_TYPED_MATERIAL_PHYSICS=true","RTXQA_MANAGED_CAPTURE=true"):
                if marker.lower() not in txt.lower():errors.append("missing "+marker)
            capture=out/(label+".png")
            if not capture.is_file():errors.append("missing viewport PNG")
        if label.startswith("export-"):
            exe=out/label/"ManagedQA.exe"
            if not exe.is_file() or not exe.with_suffix(".pck").is_file():errors.append("missing Windows export outputs")
        record={"stage":label,"exit":code,"seconds":time.monotonic()-start,"errors":errors,"ok":code==0 and not errors}
        records["stages"].append(record)
        (out/"managed-results.json").write_text(json.dumps(records,indent=2),encoding="utf-8")
        print(label,record["ok"],code,errors[:3],flush=True)
        if not record["ok"]:return 1
    return 0

if __name__=="__main__":
    sys.exit(main())

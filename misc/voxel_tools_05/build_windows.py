"""Build 05 from a clean commissioned worktree. No filesystem deletion, source copying or automatic installation."""
import argparse
from pathlib import Path
import subprocess,sys
p=argparse.ArgumentParser()
p.add_argument("target",choices=["editor","template_debug"])
p.add_argument("--read-only-cache",type=Path)
a=p.parse_args(); root=Path(__file__).resolve().parents[2]
args=[sys.executable,"-u","-m","SCons","platform=windows","arch=x86_64","target="+a.target,"module_mono_enabled=no","optimize=speed","debug_symbols=no","angle=no","d3d12=no","accesskit=no","voxel_tests="+("yes" if a.target=="editor" else "no"),"voxel_sqlite=yes","-j4"]
if a.read_only_cache:
 if not a.read_only_cache.is_dir():sys.exit("Existing cache required for --read-only-cache")
 args += ["--cache-readonly","cache_path="+a.read_only_cache.resolve().as_posix(),"cache_limit=0"]
print(subprocess.list2cmdline(args),flush=True)
sys.exit(subprocess.call(args,cwd=root))

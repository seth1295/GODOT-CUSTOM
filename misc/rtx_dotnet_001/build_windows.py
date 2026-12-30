"""Isolated Windows x64 Godot .NET build driver for Assignment 001.

Run only from an independent source checkout. No automatic SDK installation,
global NuGet changes, shared cache writes, or gameplay project creation.
"""
import argparse
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
STATE = ROOT / ".rtx-build"
BIN = ROOT / "bin"


def parse_args():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stage", choices=("all", "editor", "glue", "assemblies", "templates"), default="all")
    parser.add_argument("--jobs", type=int, default=4)
    parser.add_argument("--streamline", action="store_true", help="Require an integrated Streamline-capable source tree.")
    parser.add_argument("--d3d12", action="store_true", help="Include D3D12; requires its platform SDK dependencies.")
    parser.add_argument("--read-only-cache", type=Path)
    parser.add_argument("--version-status", help="Optional identical custom version status for every stage.")
    parser.add_argument("--dry-run", action="store_true", help="Print commands only, without modifying the workspace.")
    parser.add_argument("--scons-preflight", action="store_true", help="Run the editor SCons graph in dry-run mode only.")
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error("--jobs must be positive")
    if args.read_only_cache and not args.read_only_cache.is_dir():
        parser.error("Read-only cache must already exist")
    if args.scons_preflight and (args.stage != "all" or args.dry_run):
        parser.error("--scons-preflight is exclusive with --stage or --dry-run")
    return args


def build_env(args):
    env = os.environ.copy()
    env.update({
        "NUGET_PACKAGES": str(STATE / "nuget-packages"),
        "NUGET_HTTP_CACHE_PATH": str(STATE / "nuget-http"),
        "NUGET_PLUGINS_CACHE_PATH": str(STATE / "nuget-plugins"),
        "DOTNET_CLI_HOME": str(STATE / "dotnet-home"),
        "DOTNET_CLI_TELEMETRY_OPTOUT": "1",
        "DOTNET_NOLOGO": "1",
    })
    if args.version_status:
        env["GODOT_VERSION_STATUS"] = args.version_status
    else:
        env.pop("GODOT_VERSION_STATUS", None)
    return env


def scons_command(args, target):
    source = (ROOT / "SConstruct").read_text(encoding="utf-8")
    command = [
        sys.executable, "-u", "-m", "SCons", "platform=windows", "arch=x86_64",
        "target=" + target, "module_mono_enabled=yes", "optimize=speed",
        "debug_symbols=no", "angle=no", "accesskit=no", "vulkan=yes", "opengl3=yes",
        "d3d12=" + ("yes" if args.d3d12 else "no"),
        "voxel_sqlite=yes", "voxel_tests=" + ("yes" if target == "editor" else "no"),
        "tests=" + ("yes" if target == "editor" else "no"), "-j" + str(args.jobs),
    ]
    if '"use_streamline"' in source:
        command.append("use_streamline=" + ("yes" if args.streamline else "no"))
    elif args.streamline:
        raise SystemExit("Streamline build requested, but its SCons integration is absent.")
    if '"use_aftermath"' in source:
        command.append("use_aftermath=no")
    if args.read_only_cache:
        command.extend(["--cache-readonly", "cache_path=" + args.read_only_cache.resolve().as_posix(), "cache_limit=0"])
    return command


def editor_binary(dry_run):
    candidates = (
        BIN / "godot.windows.editor.x86_64.mono.console.exe",
        BIN / "godot.windows.editor.x86_64.mono.exe",
    )
    if dry_run:
        return candidates[0]
    for binary in candidates:
        if binary.is_file():
            return binary
    raise SystemExit("Expected .NET editor not found; build the editor first.")


def execute(name, command, env, dry_run):
    print(f"[{name}] {subprocess.list2cmdline([str(v) for v in command])}", flush=True)
    if dry_run:
        return
    logs = STATE / "logs"
    logs.mkdir(parents=True, exist_ok=True)
    logfile = logs / (name + ".log")
    with logfile.open("w", encoding="utf-8") as out:
        out.write(subprocess.list2cmdline([str(v) for v in command]) + "\n")
        out.flush()
        result = subprocess.run([str(v) for v in command], cwd=ROOT, env=env, stdout=out, stderr=subprocess.STDOUT)
    print(f"[{name}] exit={result.returncode}; log={logfile}", flush=True)
    if result.returncode:
        raise SystemExit(result.returncode)


def main():
    args = parse_args()
    if os.name != "nt":
        raise SystemExit("This build driver requires Windows.")
    if ROOT.resolve() == Path(r"D:\GROK\NativeWorldEngine").resolve():
        raise SystemExit("Do not run Assignment 001 in the canonical checkout.")
    env = build_env(args)
    # Validate requested switches before writing any files.
    scons_command(args, "editor")
    if args.scons_preflight:
        execute("editor-preflight", scons_command(args, "editor") + ["-n"], env, False)
        return
    for name in ("editor", "glue", "assemblies", "templates"):
        if args.stage not in ("all", name):
            continue
        if name == "editor":
            execute("editor", scons_command(args, "editor"), env, args.dry_run)
        elif name == "glue":
            binary = editor_binary(args.dry_run)
            if not args.dry_run:
                # Keep editor user settings and export templates isolated.
                (BIN / "_sc_").touch(exist_ok=True)
            execute("glue", [binary, "--headless", "--generate-mono-glue", ROOT / "modules/mono/glue"], env, args.dry_run)
        elif name == "assemblies":
            feed = STATE / "nuget-source"
            if not args.dry_run:
                feed.mkdir(parents=True, exist_ok=True)
            execute("assemblies", [
                sys.executable, ROOT / "modules/mono/build_scripts/build_assemblies.py",
                "--godot-output-dir", BIN, "--godot-platform", "windows",
                "--push-nupkgs-local", feed,
            ], env, args.dry_run)
        else:
            for target in ("template_debug", "template_release"):
                execute(target, scons_command(args, target), env, args.dry_run)
    if args.dry_run:
        print("Dry-run only; no binaries or assemblies verified.")
    else:
        print("Requested commands exited successfully; runtime/QA acceptance remains separate.")


if __name__ == "__main__":
    main()

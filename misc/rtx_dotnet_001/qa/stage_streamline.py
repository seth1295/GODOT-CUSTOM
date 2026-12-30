"""Verify/stage the pinned official production runtime for local QA only.
Do not commit or redistribute vendor binaries. Review all bundled notices.
"""
import argparse
import hashlib
import json
from pathlib import Path
import zipfile

PIN="b0cc810c86b0335d4fd76a02d35fff53e528d2fb66c29860565130f76c9383b0"
RELEASE="https://github.com/NVIDIA-RTX/Streamline/releases/tag/v2.10.0"
DLLS=("sl.interposer.dll","sl.common.dll","sl.pcl.dll","sl.reflex.dll",
      "sl.dlss.dll","nvngx_dlss.dll","sl.dlss_d.dll","nvngx_dlssd.dll",
      "sl.dlss_g.dll","nvngx_dlssg.dll","sl.nis.dll","NvLowLatencyVk.dll")
NOTICES=("license.txt","3rd-party-licenses.md","bin/x64/nvngx_dlss.license.txt",
         "bin/x64/nis.license.txt","bin/x64/reflex.license.txt")

def digest(data):
    return hashlib.sha256(data).hexdigest()

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--archive",required=True,type=Path)
    p.add_argument("--destination",required=True,type=Path)
    p.add_argument("--plan-only",action="store_true")
    p.add_argument("--license-acknowledged",action="store_true",
                   help="Only set after authorized operator review and acceptance of applicable SDK terms.")
    a=p.parse_args()
    a.destination=a.destination.resolve()
    if not a.plan_only and not a.license_acknowledged:p.error("authorized operator must acknowledge SDK terms")
    with a.archive.open("rb") as f:
        observed=hashlib.file_digest(f,"sha256").hexdigest()
    if observed!=PIN:p.error("archive checksum mismatch")
    names=["bin/x64/"+n for n in DLLS]+list(NOTICES)
    with zipfile.ZipFile(a.archive) as z:
        if any(n not in z.namelist() for n in names):p.error("pinned production runtime layout mismatch")
        plan={"release":RELEASE,"sdk_sha256":observed,"scope":"local QA only",
              "files":{n:{"bytes":z.getinfo(n).file_size,"sha256":digest(z.read(n))} for n in names}}
        if a.plan_only:
            print(json.dumps(plan,indent=2));return
        if not a.destination.is_dir():p.error("destination must be an existing isolated editor/export directory")
        if "RTX-DotNet-Assignment001" not in str(a.destination):p.error("destination must be inside an Assignment 001 workspace")
        notice_dir=a.destination/"streamline-notices"
        outputs=[a.destination/n for n in DLLS]+[notice_dir/Path(n).name for n in NOTICES]
        if any(q.exists() for q in outputs) or (notice_dir/"runtime-manifest.json").exists():
            p.error("refusing to overwrite existing runtime or notices")
        notice_dir.mkdir(exist_ok=True)
        for n,q in zip(names,outputs):q.write_bytes(z.read(n))
        (notice_dir/"runtime-manifest.json").write_text(json.dumps(plan,indent=2),encoding="utf-8")
        print("Staged production runtime locally; no redistribution authorization implied.")
if __name__=="__main__":main()

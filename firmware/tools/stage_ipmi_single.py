#!/usr/bin/env python3
"""Stage only verified preview.7 build outputs; never publish or push."""
import argparse
import hashlib
import json
from pathlib import Path
import tempfile
import os
from ipmi_single_layout import *

def manifest(board, mode, files):
    return {"name":"PC Mini IPMI","version":VERSION,"project":"ipmi","board":board,
            "layout":LAYOUT,"mode":mode,"new_install_prompt_erase":mode=="full",
            "builds":[{"chipFamily":"ESP32-S3","parts":[
                {"path":name,"offset":off,"byteLength":len(data),
                 "sha256":hashlib.sha256(data).hexdigest(),
                 "md5":hashlib.md5(data+b"\xff"*((-len(data))%4)).hexdigest()}
                for name,off,data in files]}]}

def stage(build, site, board):
    if board not in BOARDS:
        raise ValueError("Unknown board variant")
    app,table,merged=load_build(build)
    catalog = json.loads((site/"catalog.json").read_text())
    if catalog["ipmi"]["version"] != VERSION or board not in {b["id"] for b in catalog["ipmi"]["boards"]}:
        raise ValueError("Install preview.7 web flasher overlay first")
    parent=site/"firmware";parent.mkdir(exist_ok=True)
    dest=parent/("ipmi-"+board)
    if dest.exists():
        raise FileExistsError(f"{dest} already exists; move it aside before restaging")
    with tempfile.TemporaryDirectory(dir=parent) as tmp:
        p=Path(tmp)/dest.name;p.mkdir()
        a=("app.bin",APP,app);t=("partitions.bin",TABLE,table);f=("full.bin",0,merged)
        for name,off,data in (a,t,f):
            (p/name).write_bytes(data)
        for mode,parts in (("full",[f]),("update",[a]),("migrate",[a,t])):
            (p/(mode+".json")).write_text(json.dumps(manifest(board,mode,parts),indent=2)+"\n")
        os.rename(p,dest)
    print(f"Staged {board}: {len(app):,}/{APP_SIZE:,} bytes ({len(app)/APP_SIZE:.1%}); {APP_SIZE-len(app):,} bytes spare.")
    print(f"{dest}: full, app-only, exact-layout migration manifests. Test before pushing to GitHub.")
    return dest

if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir",required=True,type=Path)
    parser.add_argument("--site-dir",required=True,type=Path)
    parser.add_argument("--board",required=True,choices=BOARDS)
    args=parser.parse_args()
    try:stage(args.build_dir,args.site_dir,args.board)
    except (ValueError,OSError,KeyError) as e:parser.exit(1,f"STOP: {e}\n")

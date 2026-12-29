#!/usr/bin/env python3
"""Convert the preview.4/.5 dual-OTA layout to preview.7, without moving data."""
import argparse
from datetime import datetime
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
from ipmi_single_layout import *
from migrate_nvs_layout import device_mac, DeviceMismatch

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--port",required=True)
    p.add_argument("--build-dir",required=True,type=Path)
    p.add_argument("--apply",action="store_true",help="Actually write after private backup and confirmation")
    p.add_argument("--baud",type=int,default=115200)
    p.add_argument("--backup-dir",type=Path)
    args=p.parse_args()
    app,table,_=load_build(args.build_dir)
    folder=(args.backup_dir or Path(os.environ.get("LOCALAPPDATA",str(Path.home())))/"PCMiniIPMI"/"FlashBackups")/datetime.now().strftime("%Y%m%d-%H%M%S-%f")
    folder.mkdir(parents=True,mode=0o700)
    print(f"PRIVATE backup folder: {folder} (contains credentials; never publish)")
    command=[sys.executable,"-m","esptool","--chip","esp32s3","--port",args.port,"--baud",str(args.baud),"--after","no-reset"]
    mac=None
    def run(*parts):
        result=subprocess.run([*command,*parts],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
        print(result.stdout,end="",flush=True)
        if result.returncode:raise RuntimeError(f"esptool {parts[0]} failed; no subsequent writes permitted")
        if mac and device_mac(result.stdout)!=mac:raise DeviceMismatch("Different device connected")
        return result.stdout
    security=run("get-security-info")
    mac=device_mac(security)
    if "Secure Boot: Disabled" not in security or "Flash Encryption: Disabled" not in security:
        raise RuntimeError("Could not confirm unencrypted, non-secure-boot device")
    if not re.search(r"Detected flash size:\s*4\s*MB\b",run("flash-id"),re.I):
        raise RuntimeError("Not a 4 MB flash device")
    # Each read is at most 64 KiB; verify twice. No full 4 MB read required.
    def read(address,length,name):
        file=folder/name
        run("read-flash",hex(address),hex(length),str(file))
        data=file.read_bytes()
        if len(data)!=length:raise RuntimeError("Incomplete read")
        return data
    regions=[(TABLE,0x1000,"partition-table"),(*HISTORY,"history"),(*NVS,"nvs")]
    data={}
    for addr,size,name in regions:
        a=read(addr,size,name+".bin")
        b=read(addr,size,name+".check.bin")
        if a!=b:raise RuntimeError(f"{name} verification mismatch")
        (folder/(name+".check.bin")).unlink()
        data[name]=a
        if addr==TABLE:verify_table(a,DUAL)
    (folder/"backup.json").write_text(json.dumps({"mac":mac,"layout":"preview4-dual","regions":[{"address":hex(a),"length":n,"file":k+".bin","sha256":hashlib.sha256(data[k]).hexdigest()} for a,n,k in regions]},indent=2))
    print("Verified exact preview.4/.5 table and private data backup. NVS/history addresses unchanged.")
    if not args.apply:
        print("READ ONLY: reset the device to resume. Rerun with --apply to migrate.")
        return
    if input("Board isolated from PC control wiring? Type MIGRATE to write: ").strip()!="MIGRATE":
        print("Cancelled; no writes performed.");return
    run("flash-id")
    app_file=folder/"new-app.bin";app_file.write_bytes(app)
    table_file=folder/"new-table.bin";table_file.write_bytes(table)
    # esptool verifies written image hashes. Table last; no erase-all.
    for addr,file in [(APP,app_file),(TABLE,table_file)]:
        run("write-flash","--flash-mode","keep","--flash-freq","keep","--flash-size","keep",hex(addr),str(file))
    for addr,size,name in regions:
        check=read(addr,size,name+".after.bin")
        if name=="partition-table":verify_table(check,SINGLE)
        elif check!=data[name]:raise RuntimeError(f"{name} changed; do not boot")
        (folder/(name+".after.bin")).unlink()
    print("Migration verified: history and NVS byte-for-byte unchanged. Manually RESET and test before reconnecting PC wiring.")
    print("Keep private backups. Old app slot is not a reliable rollback image.")

if __name__=="__main__":
    try:main()
    except (ValueError,OSError,RuntimeError,KeyboardInterrupt,EOFError) as e:
        print(f"STOP: {e}\nIf writing began, do not reconnect PC wiring. See preview.7 recovery instructions.",file=sys.stderr)
        sys.exit(1)

import hashlib,json,struct,sys,tempfile
from pathlib import Path
sys.dont_write_bytecode=True
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/"tools"))
from ipmi_single_layout import *
from stage_ipmi_single import stage

def rejects(fn):
    try:fn()
    except (ValueError,OSError):return
    raise AssertionError("unsafe input accepted")

assert APP+APP_SIZE==NVS[0]
assert HISTORY[0]+HISTORY[1]==0xe000
assert SINGLE[0]==DUAL[0] and SINGLE[-1]==DUAL[-1]
verify_table(table_bytes(DUAL),DUAL)
verify_table(table_bytes(SINGLE),SINGLE)
rejects(lambda:verify_table(table_bytes(DUAL),SINGLE))
broken=bytearray(table_bytes(SINGLE));broken[8]^=1
rejects(lambda:verify_table(bytes(broken),SINGLE))
# Synthetic valid one-segment ESP32-S3 image (only for unit tests; not flashable).
payload=(b"\x32\x54\xcd\xab"+VERSION.encode()+b"\0").ljust(128,b"\0")
header=bytearray(24);header[0]=0xe9;header[1]=1;header[12]=9;header[23]=1
raw=bytes(header)+struct.pack("<II",0x3c000020,len(payload))+payload
checksum=0xef
for x in payload:checksum^=x
app=raw+b"\0"*((15-len(raw))%16)+bytes([checksum])
app+=hashlib.sha256(app).digest()
validate_app(app)
rejects(lambda:validate_app(app[:-1]))
rejects(lambda:validate_app(app+b"\0"))
bad=bytearray(app);bad[45]^=1
rejects(lambda:validate_app(bytes(bad)))
with tempfile.TemporaryDirectory() as tmp:
    base=Path(tmp);build=base/"build";build.mkdir();site=base/"site";site.mkdir()
    (site/"catalog.json").write_text(json.dumps({"ipmi":{"version":VERSION,"boards":[{"id":"s3-4m-psram2"}]}}))
    (build/"MiniIPMIMatter.ino.bin").write_bytes(app)
    (build/"MiniIPMIMatter.ino.partitions.bin").write_bytes(table_bytes(SINGLE,0xc00))
    full=bytearray(b"\xff"*FLASH);full[0]=0xe9;full[12:14]=b"\x09\0"
    full[TABLE:TABLE+0x1000]=table_bytes(SINGLE);full[APP:APP+len(app)]=app
    (build/"MiniIPMIMatter.ino.merged.bin").write_bytes(full)
    target=stage(build,site,"s3-4m-psram2")
    for mode,offsets in [("full",[0]),("update",[APP]),("migrate",[APP,TABLE])]:
        r=json.loads((target/(mode+".json")).read_text())
        parts=r["builds"][0]["parts"]
        assert [p["offset"] for p in parts]==offsets
        for p in parts:
            b=(target/p["path"]).read_bytes()
            assert hashlib.sha256(b).hexdigest()==p["sha256"] and len(b)==p["byteLength"]
    rejects(lambda:stage(build,site,"s3-4m-psram2"))
    full[NVS[0]]=0
    (build/"MiniIPMIMatter.ino.merged.bin").write_bytes(full)
    rejects(lambda:load_build(build))
print("PASS: single-app capacity, unchanged settings regions, exact table/hash checks, complete image verification, safe staging and private-data rejection")

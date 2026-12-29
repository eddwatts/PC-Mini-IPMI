import hashlib, importlib.util, pathlib, struct, sys
sys.dont_write_bytecode = True
root = pathlib.Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("migration", root/"tools"/"migrate_nvs_layout.py")
m = importlib.util.module_from_spec(spec); spec.loader.exec_module(m)
def image(rows):
    b=bytearray(b"\xff"*m.FLASH)
    b[0]=b[m.APP]=0xe9
    t=b"".join(struct.pack("<HBBII16sI",0x50aa,typ,sub,off,size,name.encode(),flags)
               for name,typ,sub,off,size,flags in rows)
    t+=b"\xeb\xeb"+b"\xff"*14+hashlib.md5(t).digest()
    b[m.TABLE:m.TABLE+len(t)]=t
    return b
old=image(m.OLD); new=image(m.NEW)
old[m.OLD_NVS:m.OLD_NVS+m.OLD_SIZE]=bytes(range(256))*(m.OLD_SIZE//256)
out=m.prepare_image(bytes(old),bytes(new))
assert len(out)==m.FLASH and m.partitions(out)==m.NEW
assert out[m.NEW_NVS:m.NEW_NVS+m.OLD_SIZE]==old[m.OLD_NVS:m.OLD_NVS+m.OLD_SIZE]
assert out[m.NEW_NVS+m.OLD_SIZE:]==b"\xff"*(0x10000-m.OLD_SIZE)
assert out[m.OLD_NVS:m.OLD_NVS+m.OLD_SIZE]==b"\xff"*m.OLD_SIZE
assert old[m.TABLE:m.TABLE+2]==b"\xaa\x50"
for b,n in [(bytes(old),bytes(old)),(out,bytes(new)),(bytes(old[:-1]),bytes(new))]:
    try: m.prepare_image(b,n)
    except ValueError: pass
    else: raise AssertionError("Unsafe image accepted")
bad=bytearray(new);bad[m.TABLE+10]^=1
try: m.prepare_image(bytes(old),bytes(bad))
except ValueError: pass
else: raise AssertionError("Corrupt table accepted")
# Compare the custom Arduino CSV to the exact binary layout constraints.
rows=[l.split(",") for l in (root/"MiniIPMIMatter"/"partitions.csv").read_text().splitlines() if l and not l.startswith("#")]
assert [(r[0],int(r[3],0),int(r[4],0)) for r in rows]==[(r[0],r[3],r[4]) for r in [m.NEW[0],("factory",0,0,0x10000,0x3e0000,0),m.NEW[-1]]]
print("PASS: partition MD5, exact dual OTA offsets, private NVS byte-for-byte relocation, blank history partition, rejection of wrong layouts and incomplete images")

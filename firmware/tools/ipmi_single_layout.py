"""Shared exact flash layout and firmware validation for preview.7."""
import hashlib
import struct
from pathlib import Path

FLASH = 0x400000
TABLE = 0x8000
APP = 0x10000
APP_SIZE = 0x3e0000
HISTORY = (0x9000, 0x5000)
NVS = (0x3f0000, 0x10000)
SINGLE = [("ipmi_hist", 1, 2, *HISTORY, 0),
          ("factory", 0, 0, APP, APP_SIZE, 0),
          ("nvs", 1, 2, *NVS, 0)]
DUAL = [SINGLE[0], ("otadata", 1, 0, 0xe000, 0x2000, 0),
        ("app0", 0, 0x10, APP, 0x1f0000, 0),
        ("app1", 0, 0x11, 0x200000, 0x1f0000, 0), SINGLE[-1]]
VERSION = "0.4.8-matter-preview.7"
BOARDS = ("s3-4m", "s3-4m-psram2")
LAYOUT = "ipmi-single-v1"

def table_bytes(layout, size=0x1000):
    body = b"".join(struct.pack("<HBBII16sI", 0x50aa, typ, sub, off, length, label.encode(), flags)
                    for label, typ, sub, off, length, flags in layout)
    body += b"\xeb\xeb" + b"\xff"*14 + hashlib.md5(body).digest()
    return body.ljust(size, b"\xff")

def verify_table(data, layout):
    if len(data) not in (0xc00, 0x1000) or data != table_bytes(layout, len(data)):
        raise ValueError("Partition table does not match the exact expected MD5-protected layout")

def validate_app(data, version=VERSION):
    if not (40 <= len(data) <= APP_SIZE and data[0] == 0xe9
            and data[12:14] == b"\x09\0" and data[32:36] == b"\x32\x54\xcd\xab"
            and version.encode() + b"\0" in data):
        raise ValueError("Expected complete ESP32-S3 Mini IPMI application for this release and layout")
    # Validate actual ESP image segments, XOR checksum and optional appended SHA256.
    offset, checksum = 24, 0xef
    if not 1 <= data[1] <= 16 or data[23] not in (0, 1):
        raise ValueError("Invalid image header")
    for _ in range(data[1]):
        if offset+8 > len(data):
            raise ValueError("Truncated segment header")
        _, length = struct.unpack_from("<II", data, offset)
        offset += 8
        if offset+length > len(data) or length % 4:
            raise ValueError("Invalid segment length")
        for byte in data[offset:offset+length]:
            checksum ^= byte
        offset += length
    end = (offset+16)//16*16
    if end > len(data) or data[end-1] != checksum:
        raise ValueError("Invalid image checksum")
    if data[23]:
        if data[end:end+32] != hashlib.sha256(data[:end]).digest():
            raise ValueError("Missing or invalid ESP image SHA256")
        end += 32
    if end != len(data):
        raise ValueError("Unexpected trailing image data")

def load_build(directory, version=VERSION):
    app = (directory/"MiniIPMIMatter.ino.bin").read_bytes()
    table = (directory/"MiniIPMIMatter.ino.partitions.bin").read_bytes()
    merged = (directory/"MiniIPMIMatter.ino.merged.bin").read_bytes()
    validate_app(app, version)
    verify_table(table, SINGLE)
    if not APP+len(app) <= len(merged) <= FLASH or merged[0] != 0xe9 or merged[12:14] != b"\x09\0":
        raise ValueError("Invalid merged ESP32-S3 bootloader/application")
    if merged[TABLE:TABLE+len(table)] != table or merged[APP:APP+len(app)] != app:
        raise ValueError("Merged image, partition table and app do not match")
    merged = merged.ljust(FLASH, b"\xff")
    for address,size in (HISTORY,NVS):
        if merged[address:address+size] != b"\xff"*size:
            raise ValueError("Merged image contains private data in NVS/history")
    verify_table(merged[TABLE:TABLE+0x1000], SINGLE)
    if merged[APP+len(app):NVS[0]] != b"\xff"*(NVS[0]-APP-len(app)):
        raise ValueError("Merged image contains unexpected data after the application")
    return app, table.ljust(0x1000,b"\xff"), merged

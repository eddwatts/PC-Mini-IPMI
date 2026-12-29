#!/usr/bin/env python3
"""One-time USB migration of an unencrypted, stock-layout ESP32-S3 4 MB.
Creates private full-flash backups; never writes unless --apply and confirmed.
Historical stock-to-dual migration: requires a preview.4 or .5 .merged.bin, NOT preview.6.
"""
import argparse
from datetime import datetime
import hashlib
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile
import time

FLASH = 0x400000
TABLE = 0x8000
OLD_NVS = 0x9000
OLD_SIZE = 0x5000
NEW_NVS = 0x3F0000
APP = 0x10000
APP_SIZE = 0x1F0000
COMMON = [
    ("otadata", 1, 0, 0xE000, 0x2000, 0),
    ("app0", 0, 0x10, APP, APP_SIZE, 0),
    ("app1", 0, 0x11, 0x200000, APP_SIZE, 0),
]
OLD = [("nvs", 1, 2, OLD_NVS, OLD_SIZE, 0), *COMMON,
       ("coredump", 1, 3, NEW_NVS, 0x10000, 0)]
NEW = [("ipmi_hist", 1, 2, OLD_NVS, OLD_SIZE, 0), *COMMON,
       ("nvs", 1, 2, NEW_NVS, 0x10000, 0)]


def partitions(image):
    """Require a valid MD5-protected partition table and no unexpected entries."""
    table = image[TABLE:TABLE + 0x1000]
    rows = []
    for off in range(0, 0xC00, 32):
        row = table[off:off + 32]
        if row[:2] == b"\xeb\xeb":
            if row[2:16] != b"\xff" * 14 or hashlib.md5(table[:off]).digest() != row[16:]:
                raise ValueError("Partition table MD5 mismatch")
            return rows
        magic, typ, sub, start, size, label, flags = struct.unpack("<HBBII16sI", row)
        if magic != 0x50AA:
            raise ValueError("Unexpected or missing partition table entry/MD5")
        rows.append((label.split(b"\0")[0].decode("ascii"), typ, sub, start, size, flags))
    raise ValueError("No partition table MD5 marker")


def require_layout(image, expected, description):
    if partitions(image) != expected:
        raise ValueError(f"{description} is not the expected partition layout. No flash written.")


def prepare_image(backup, merged):
    if len(backup) != FLASH:
        raise ValueError("Backup must be exactly 4 MiB")
    require_layout(backup, OLD, "Device (stock 4 MB no_fs)")
    if not APP + 24 <= len(merged) <= FLASH:
        raise ValueError("Invalid merged image length")
    require_layout(merged, NEW, "Compiled firmware")
    if merged[0] != 0xE9 or merged[APP] != 0xE9:
        raise ValueError("Missing ESP32-S3 bootloader or app0 image header")
    # The normal Arduino merged full-flash image contains a fresh NVS area and
    # blank app1. Start from that image so OTA metadata selects the new app0.
    output = bytearray(merged.ljust(FLASH, b"\xff"))
    if any(b != 255 for b in output[OLD_NVS:OLD_NVS+OLD_SIZE]+output[NEW_NVS:]):
        raise ValueError("Merged image contains unexpected NVS content")
    if any(b != 255 for b in output[0x200000:NEW_NVS]):
        raise ValueError("Merged image contains an unexpected app1")
    old = backup[OLD_NVS:OLD_NVS+OLD_SIZE]
    if old == b"\xff"*OLD_SIZE:
        raise ValueError("Original NVS is empty; use fresh install only if intended")
    output[NEW_NVS:NEW_NVS+OLD_SIZE] = old
    # ipmi_hist remains blank. The new app verifies and copies history from
    # relocated main NVS before clearing only that namespace.
    return bytes(output)


def digest(data):
    return hashlib.sha256(data).hexdigest()



class DeviceMismatch(RuntimeError):
    """Do not retry a command if a different device is connected."""


def device_mac(output):
    found = re.search(r"^MAC:\s*([0-9a-f]{2}(?::[0-9a-f]{2}){5})\s*$",
                      output, re.MULTILINE | re.IGNORECASE)
    if not found:
        raise DeviceMismatch("Could not confirm the connected board MAC address")
    return found.group(1).lower()


def read_image(run, destination, chunk_size=0x40000, attempts=3, size=FLASH):
    """Read and assemble verified-size chunks. Never promote an incomplete file.

    'run' must raise on esptool failure; esptool also verifies the read checksum.
    Only the failed chunk is retried. The incomplete prefix is never used as a
    migration source or a rollback image.
    """
    partial = destination.with_name(destination.name + ".incomplete")
    with tempfile.TemporaryDirectory(dir=destination.parent) as scratch:
        chunk = Path(scratch) / "part.bin"
        with partial.open("xb") as output:
            for offset in range(0, size, chunk_size):
                length = min(chunk_size, size - offset)
                for attempt in range(1, attempts + 1):
                    chunk.unlink(missing_ok=True)
                    try:
                        run("read-flash", hex(offset), hex(length), str(chunk), quiet=True)
                        data = chunk.read_bytes()
                        if len(data) != length:
                            raise RuntimeError(f"Short flash read: {len(data)} of {length} bytes")
                    except DeviceMismatch:
                        raise
                    except (OSError, RuntimeError) as error:
                        if attempt == attempts:
                            raise RuntimeError(
                                f"Read failed at 0x{offset:06x} after {attempts} attempts; "
                                f"{partial.name} is INCOMPLETE, do not restore it"
                            ) from error
                        print(f"Read 0x{offset:06x} failed ({attempt}/{attempts}): {error}. Retrying chunk...", flush=True)
                        time.sleep(1)
                    else:
                        output.write(data)
                        output.flush()
                        print(f"Read verified chunk 0x{offset:06x}-0x{offset+length-1:06x} "
                              f"({offset+length:,}/{size:,} bytes, {100*(offset+length)/size:.1f}%)", flush=True)
                        break
            os.fsync(output.fileno())
    if partial.stat().st_size != size:
        raise RuntimeError("Incomplete image; no flash write permitted")
    partial.rename(destination)
    return destination.read_bytes()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True, help="Current ESP32-S3 USB COM port")
    parser.add_argument("--merged", required=True, type=Path, help="New MiniIPMIMatter.ino.merged.bin")
    parser.add_argument("--baud", type=int, default=115200, help="Conservative serial rate (default 115200)")
    parser.add_argument("--read-chunk", type=lambda n: int(n, 0), default=0x40000,
                        help="Read size per command, default 0x40000 (256 KiB)")
    parser.add_argument("--read-attempts", type=int, default=3, help="Attempts per read chunk (default 3)")
    parser.add_argument("--apply", action="store_true", help="Write only after making backup and explicit confirmation")
    parser.add_argument("--backup-dir", type=Path, help="Private folder outside source/GitHub; default LOCALAPPDATA/PCMiniIPMI/FlashBackups")
    args = parser.parse_args()
    if args.baud <= 0 or args.read_chunk < 0x1000 or args.read_chunk > FLASH or args.read_chunk % 0x1000:
        parser.error("baud must be positive; read-chunk must be sector aligned between 0x1000 and 0x400000")
    if not 1 <= args.read_attempts <= 10:
        parser.error("read-attempts must be 1 to 10")
    merged = args.merged.read_bytes()
    require_layout(merged, NEW, "Compiled firmware")
    base = args.backup_dir or Path(os.environ.get("LOCALAPPDATA", str(Path.home()))) / "PCMiniIPMI" / "FlashBackups"
    folder = base / datetime.now().strftime("%Y%m%d-%H%M%S-%f")
    folder.mkdir(parents=True, mode=0o700, exist_ok=False)
    print(f"PRIVATE backup folder (contains Wi-Fi, Matter and login secrets): {folder}", flush=True)
    command = [sys.executable, "-m", "esptool", "--chip", "esp32s3", "--port", args.port,
               "--baud", str(args.baud), "--after", "no-reset"]
    expected_mac = None

    def run(*parts, quiet=False):
        p = subprocess.run([*command, *parts], text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        if not quiet:
            print(p.stdout, end="", flush=True)
        if p.returncode:
            if quiet:
                print("\n".join(p.stdout.splitlines()[-8:]), flush=True)
            # If a MAC is present even on a failed command, reject a different device.
            if expected_mac and re.search(r"^MAC:", p.stdout, re.MULTILINE):
                if device_mac(p.stdout) != expected_mac:
                    raise DeviceMismatch("A different board is connected. Stop immediately.")
            raise RuntimeError(f"esptool {parts[0]} failed ({p.returncode})")
        if expected_mac and device_mac(p.stdout) != expected_mac:
            raise DeviceMismatch("A different board is connected. Stop immediately.")
        return p.stdout

    security = run("get-security-info")
    expected_mac = device_mac(security)
    if "Secure Boot: Disabled" not in security or "Flash Encryption: Disabled" not in security:
        raise RuntimeError("Cannot confirm unencrypted, non-secure-boot device. Refusing raw migration.")
    flash = run("flash-id")
    if not re.search(r"Detected flash size:\s*4\s*MB\b", flash, re.IGNORECASE):
        raise RuntimeError("Could not confirm 4 MB flash")
    original = folder / "original-4mb.bin"
    print(f"Reading backup at {args.baud} baud in {args.read_chunk // 1024} KiB chunks...", flush=True)
    backup = read_image(run, original, args.read_chunk, args.read_attempts)
    image = prepare_image(backup, merged)
    migrated = folder / "migrated-4mb.bin"
    migrated.write_bytes(image)
    (folder / "SHA256.txt").write_text(f"{digest(backup)}  {original.name}\n{digest(image)}  {migrated.name}\n")
    print(f"Verified original/new layouts. Backup SHA256: {digest(backup)}")
    print("Both OTA slots unchanged. New app0; previous app1 is discarded. Settings copied to new NVS.")
    print(f"Migration image: {migrated}")
    if not args.apply:
        print("PREPARED ONLY: no writes performed. Reset to resume old firmware. "
              "Rerun with --apply to perform migration, keeping the board disconnected from PC control wiring.")
        return
    if input("Keep this SAME board plugged in, and confirm by typing MIGRATE: ").strip() != "MIGRATE":
        print("Cancelled; no flash written.")
        return
    # Confirm the same serial device again just before the only destructive command.
    run("flash-id")
    print("WRITE STARTING: keep power and USB connected.", flush=True)
    run("write-flash", "--flash-mode", "keep", "--flash-freq", "keep", "--flash-size", "keep", "0x0", str(migrated))
    # Keep the ESP in the bootloader until the complete image is verified.
    with tempfile.TemporaryDirectory(dir=folder) as tmp:
        check = Path(tmp) / "readback.bin"
        print("Reading back and verifying the entire migrated flash...", flush=True)
        if digest(read_image(run, check, args.read_chunk, args.read_attempts)) != digest(image):
            raise RuntimeError("Readback mismatch! Do not boot; see rollback instructions.")
    print("Verified all 4 MiB. Manually reset the ESP32-S3 and test USB/web before reconnecting PC wiring.")
    print(f"Keep {original} privately for rollback. Never publish these files.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, RuntimeError, KeyboardInterrupt, EOFError) as exc:
        print(f"STOP: {exc}", file=sys.stderr)
        print("If writing had begun, keep the board disconnected and restore its own original-4mb.bin before use.", file=sys.stderr)
        sys.exit(1)

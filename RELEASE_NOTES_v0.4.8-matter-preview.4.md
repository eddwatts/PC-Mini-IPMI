# PC Mini IPMI v0.4.8-matter-preview.4 — dedicated NVS and local Matter QR

**Existing ESP32-S3 devices: do not click ordinary Upload or use browser OTA for the first installation of this release if you want to retain settings.** The physical partition table changes. Compile first, then follow the USB migration below. Fresh devices can use a normal full-flash install. Subsequent app-only OTA updates can use the same new layout. Do not publish or distribute an untested binary.

## 4 MiB flash layout

| Partition | Address | Size | Purpose |
|---|---:|---:|---|
| ipmi_hist | 0x9000 | 20 KiB | Dedicated power history NVS |
| otadata | 0xE000 | 8 KiB | OTA slot selection, unchanged |
| app0 | 0x10000 | 1,984 KiB | OTA application slot, unchanged |
| app1 | 0x200000 | 1,984 KiB | OTA application slot, unchanged |
| nvs | 0x3F0000 | 64 KiB | Wi-Fi, PHY, Matter, settings, lock/safety state |

The sketch's partitions.csv supersedes the board menu's no_fs CSV in
Arduino-ESP32 3.3.12. Firmware slot capacity remains 2,031,616 bytes
each. There is no additional spare flash beyond the partitions.
The former 64 KiB coredump partition is reused, so persistent flash
core dumps are unavailable. Serial diagnostics remain available.
Main NVS grows from 630 to 2,016 nominal entries (126 per 4 KiB page,
with a reserved page and entry overhead); the history partition has
630 nominal entries independently. Read NVS? for actual writable capacity.

Existing history is copied from the relocated main NVS into the history
partition, verified byte-for-byte, and then only the copied history keys
are removed from main NVS. Interrupted copies can resume; a conflict or
storage failure pauses logging rather than deleting the source. Explicit
Clear power history also removes leftover history from the old namespace
if migration was incomplete. 64 retained events and CSV export stay the
same. On an app-only update to a device with the original table, the
old shared-NVS behavior remains (no physical relocation). If the
dedicated partition exists but cannot initialise the firmware pauses
history rather than using main NVS.

NVS? reports HISTORY_NVS_STATS separately; Settings -> Persistent storage
shows both pools. No stored secret values are displayed.

## One-time migration of an existing 4 MB board (Windows PowerShell)

1. Download power history CSV and a configuration backup from Settings if
   desired. The migration's full-flash backup is required to keep Matter
   fabrics, Wi-Fi/login and other NVS keys. Keep the board on the bench,
   disconnected from motherboard power/reset/PSU trip wiring until tested.
   Keep a copy of your locally customized Config.h and Credentials.h.

2. From the extracted repo directory compile WITHOUT uploading. Use the
   same core, board settings and flash mode as your working build:

   ```powershell
   $build = Join-Path $env:TEMP "PCMiniIPMI-preview4"
   arduino-cli compile --fqbn "esp32:esp32:esp32s3:CDCOnBoot=cdc,USBMode=hwcdc,FlashSize=4M,FlashMode=dio,PartitionScheme=no_fs" --output-dir "$build" .\firmware\MiniIPMIMatter
   ```

   Confirm the compiler reports 2,031,616 bytes maximum and that the build
   succeeded. The output directory should contain MiniIPMIMatter.ino.merged.bin.
   Do not use a stale merged binary. The script verifies the partition table
   and image geometry but cannot certify that the application is the intended
   build or that it works. If your working FQBN differs, retain those options.

3. Close the serial monitor, identify your board's COM port (substitute for
   COM5), and run the migration tool with esptool 5.3.1:

   ```powershell
   py .\firmware\tools\migrate_nvs_layout.py --port COM5 --merged "$build\MiniIPMIMatter.ino.merged.bin" --apply
   ```

   It verifies flash size, disabled Secure Boot/flash encryption, exact
   original and new MD5-protected partition tables. It reads all 4 MiB of
   original flash to a timestamped private backup directory under
   LOCALAPPDATA/PCMiniIPMI/FlashBackups. It builds a full image with a copy
   of the old NVS at 0x3F0000 followed by erased space, a blank ipmi_hist,
   new app0 and fresh OTA metadata. Previous app1 contents are deliberately
   not retained. No flash write happens until you type MIGRATE. You may
   omit --apply for preparation only; it stays in the bootloader, reset
   manually to resume the old firmware. Never disconnect or swap boards
   during migration. If the USB connection fails, use BOOT/RESET to enter
   ROM download mode and recheck the COM port.

4. After writing, it reads back all 4 MiB and verifies SHA-256. Only then
   manually reset the ESP32. If any stage fails, do not connect its PC
   outputs; recover from the original backup as below. Keep both images
   PRIVATE; they contain credentials, private keys and device identities.
   Never copy them to GitHub or the web flasher.

5. Open serial monitor at 115200, send NVS?, WIFI?. Check version,
   HISTORY_PARTITION: ipmi_hist ready=yes write=yes, NVS_STATS total=2016,
   HISTORY_NVS_STATS total=630, same Wi-Fi/login, retained Matter devices
   and all safety/GPIO/lock settings. Test power history and clear action
   before reconnecting PC wiring. The history namespace may still have
   its single overhead entry in main NVS.

Rollback ONLY to the original backup from this very same device. Close the
serial monitor, disconnect PC control wiring, enter USB download mode,
substitute the actual backup path and COM port, and run:

```powershell
py -m esptool --chip esp32s3 --port COM5 --baud 460800 --after no-reset write-flash --flash-mode keep --flash-freq keep --flash-size keep 0x0 "C:\actual\private\backup\original-4mb.bin"
```

Wait for successful verification, reset manually, check old version and
saved state. This restores the whole old firmware/storage snapshot, not
just the program; changes made since backup are lost. Never restore another
device's backup. Do not simply flash an old stock-layout merged image.

## Local Matter QR

The authenticated Prepare pairing code endpoint now returns standard Matter
MT: payloads for Wi-Fi-only (on-network flag) and BLE-assisted (on-network
plus BLE flags). These include VID, PID, the full discriminator, and the
same private PIN encoded in the 11-digit manual code. The dashboard draws
a fixed version-2/M QR on a canvas locally; no external request, provider,
TLS client, additional ESP32 QR library or secret in a URL. Changing the
transport regenerates the QR. Keep the page open during the pairing
reboot; the image and manual fallback remain visible offline. Expiry
clears both. The Matter default-off, five-minute pairing window, 60-second
discovery grace and in-place HTTP restoration are unchanged.

The preview starts with the SDK's compile-time VID/PID. At live stack
startup it compares the SDK-generated QR payload with the locally encoded
one. An identity mismatch is logged without any PIN and the actual VID/PID
is saved for the next preview. If a board has non-default factory identity
or a different payload format, the first QR may not match: use the
existing manual pairing code instead. The independent manual-code check
remains authoritative, and is unchanged. The normal SDK QR URL is examined
as a string only, never fetched or logged by this added code.

## Validation and release gate

The compressed dashboard increases from 11,386 to 12,703 bytes (+1,317);
Settings from 15,471 to 15,563 bytes (+92). Both still stream from flash.
Portable tests verify exact QR matrices against independent reference
fixtures, payload fields and transport flags, source retention on history
copy failure, partition geometry/MD5 and full migration-image construction.
This archive contains sources, not binaries. Target link size, actual
on-device QR scan, USB migration, Wi-Fi and retained Matter credentials,
history migration and simultaneous HTTP/Matter operation must still be
verified on a board before publishing any binary. Existing full-flash
web-flasher installs with the stock layout require this migration to
preserve data; a fresh full-flash install uses the new layout without
migration. App-only OTA maintains whichever table is already installed.

All 56 portable tests (41 C++, 6 Python, 9 JavaScript) passed in the
development workspace. The Arduino ESP32 target compiler is not installed
in that workspace; link size and target hardware tests remain pending.

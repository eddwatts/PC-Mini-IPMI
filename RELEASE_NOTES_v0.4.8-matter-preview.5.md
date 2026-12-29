# PC Mini IPMI v0.4.8-matter-preview.5 — memory-aware build

Preview.4 was bench-tested by the project owner: 4 MiB flash, 2 MiB QSPI
PSRAM, 64 KiB main NVS, 20 KiB history NVS, working local Matter QR
commissioning and web restoration. With Matter paired it reported 130,592
bytes free internal heap, 59,664 minimum and 32,756 largest block.
Preview.5 keeps the same pairing state machine, browser OTA, six Matter
endpoints, identity and physical control/safety paths.

## Memory allocation changes

- Boot-time, task-context power history cache (64 records, approximately
  4,168 bytes) prefers explicitly allocated 8-bit-addressable PSRAM.
  If PSRAM is absent, disabled or exhausted, allocate the same object in
  internal RAM. If neither allocation can succeed, disable just optional
  history logging and return a clean HTTP 503 on history reads/clear;
  retain all saved records and allow normal controller operation.
- History storage/on-flash format, capacity, migration, CSV ordering,
  namespaces and erase confirmation stay unchanged.
- The two separate 64-record JSON/CSV export snapshots (8,192 bytes total)
  are no longer allocated. All history mutations and these synchronous
  HTTP handlers execute on the Arduino loop, so iterate its record cache
  in chronological sequence instead. This saves RAM on all boards.
- History and RAM event-list JSON use bounded 1,024-byte staging buffers
  that prefer PSRAM and fall back to internal RAM. If neither allocation
  succeeds, individual small rows are sent directly. The authenticated
  WebServer API payloads remain unchanged; response transfer is chunked.
  CSV continues streaming as previously.
- Leave the event ring and its locked snapshot, GPIO/relay/timer state,
  telemetry samples, task stacks, SPI/NVS input buffers, Wi-Fi and Matter
  SDK allocations where they were. Do not globally alter SDK allocation
  policy or put DMA/ISR/critical-section data in external RAM.
- The theoretical reduction in persistent internal app data is roughly
  12,360 bytes on PSRAM hardware, or 8,192 bytes without PSRAM, before
  pointer/allocator overhead and other build differences. Real heap
  savings and transport behaviour must be measured on hardware.

## Diagnostics

Send MEM? over USB serial, or WIFI? for the same metrics alongside Wi-Fi
and Matter status:

- MEM_INTERNAL: total / free / minimum free / largest allocatable block
- MEM_PSRAM: total / free / minimum free / largest allocatable block
  (all zero if PSRAM is unavailable)
- MEM_HISTORY: actual persistent history cache location (psram, internal
  or unavailable), bytes
- MEM_FIRMWARE: running image length, running app partition size, spare
  partition space; unknown image length is reported as zero rather than
  inventing a value. Image metadata is cached once per boot.

The existing [WEB] heap trace additionally includes PSRAM free, low-water
mark and largest block, including Matter commissioning/discovery traces.
Existing internal heap guards are unchanged and still use internal heap;
PSRAM is not treated as a substitute for these hardware/stack requirements.

The dashboard's Hardware & controller panel now displays both heap pools,
low-water marks, largest free blocks, power history cache allocation,
and actual running firmware / slot usage and percentage. These are included
in the existing authenticated /api/status and /api/matter responses.
No extra polling route or remote request. NVS? still reports both NVS pools.

## Build and upgrade

Use Arduino-ESP32 3.3.12. **Preview.4 -> preview.5 requires no partition
migration or erase** on the already migrated device. Use the app-only
MiniIPMIMatter.ino.bin with browser OTA (not the merged image).
Keep your local Config.h and Credentials.h customisations if applicable.

From the extracted source root, for the tested 4 MB / 2 MB QSPI board:

```powershell
$build = Join-Path $env:TEMP "PCMiniIPMI-preview5-PSRAM"
arduino-cli compile --fqbn "esp32:esp32:esp32s3:CDCOnBoot=cdc,USBMode=hwcdc,FlashSize=4M,FlashMode=dio,PartitionScheme=no_fs,PSRAM=enabled" --output-dir "$build" .\firmware\MiniIPMIMatter
```

For boards with no PSRAM, same source, separate output directory, replace
PSRAM=enabled with PSRAM=disabled. For supported OPI boards select their
correct PSRAM setting rather than assuming QSPI. Runtime fallback cannot
make an incorrectly configured board boot; compile for its actual hardware.
The old stock partition table remains supported for app-only upgrades;
use the preview.4 migration instructions for a storage-layout change,
or a clean full-flash installation if losing all previous state is intended.
The migration utility included here is the updated chunked-reader version.

## Validation and regression tests

1. Build with PSRAM=enabled, verify image size against 2,031,616 bytes; also
   compile PSRAM=disabled before producing a generic binary.
2. On the existing preview.4 board use app-only OTA. Do not re-pair unless
   testing factory-clean commissioning. Verify Wi-Fi/login, stored Matter
   fabric and all six endpoints, power history, CSV/clear and safety flags.
3. Run MEM? and WIFI? before and after loading dashboard, settings,
   history/CSV and event list. Expected MEM_HISTORY location=psram
   bytes=4168 (compiler-dependent object size). Check actual internal heap
   and PSRAM usage, including the low-water mark. If history is unavailable,
   verify the rest of the controller still works and saved data is untouched.
4. On a separate no-PSRAM board or matching no-PSRAM firmware, expect
   MEM_PSRAM values zero and MEM_HISTORY location=internal. Test history,
   retained Matter and new commissioning, HTTP and OTA exactly as before.
5. Recheck QR pairing, five-minute timeout, 60-second discovery grace,
   no-reboot HTTP restoration, and safety/default settings as in preview.4.

Source-only preview. No compiled binary included, published or claimed
hardware-tested. The host workspace lacks the target Arduino toolchain.

All 58 portable tests (43 C++, 6 Python, 9 JavaScript) passed in the
development workspace. Coverage includes external, internal and failed
allocation paths, chronological 64-record exports, bounded JSON and
metadata validation, legacy and new partition migration, NVS clear,
Matter lifecycle and local QR, GPIO/thermal guards and dashboard fallback
states. The compressed dashboard is 13,140 bytes (+437 versus preview.4).
Actual target flash and RAM usage are still pending.

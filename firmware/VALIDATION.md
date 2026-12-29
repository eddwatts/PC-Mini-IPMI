> **Historical v0.3.6 build validation.** The modern settings UI source has not been compiled for ESP32 hardware. See `RELEASE-NOTES-MODERN-SETTINGS.md` for current tests and limitations.

# Validation — ESP32-S3 Matter v0.3.6

Validated 2026-10-14 using Arduino-ESP32 **3.3.12**, arduino-cli **1.3.1** and esptool **5.3.1**.

## Build and images

FQBN: `esp32:esp32:esp32s3:CDCOnBoot=cdc,USBMode=hwcdc,FlashSize=4M,FlashMode=dio,PartitionScheme=no_fs`

- Compile/link succeeded with --warnings all and no compiler warnings.
- Program: **1,911,025 / 2,031,616 bytes (94%)**.
- Static RAM: **114,764 / 327,680 bytes (35%)**; 212,916 bytes before runtime allocations.
- App: **1,911,168 bytes**, ESP E9 magic, S3 chip ID 9, ABCD5432 descriptor; fits both OTA slots.
- Full image: **4,194,304 bytes**, DIO 80 MHz, 4 MB; native USB CDC; no required PSRAM.
- Merged bootloader, app and partition table verified byte-for-byte at their offsets.
  Partition table unchanged from v0.3.5. esptool verifies checksums and hashes.
- SHA256SUMS and matching v0.3.6 ELF included; no personal credentials embedded.

## External output checks

All **15 native C++ checks** passed with C++17, Wall/Wextra/Werror and ASan/UBSan.
All **5 JavaScript DOM/VM checks** passed under Node.

- Actual FeedbackOutputs.h tests show both active pixels receive the same logical
  frame and blink phase. Tests cover onboard-only, both, external-only with the
  configured onboard pin reused by an input, both disabled, zero brightness,
  independent scaling/order, repeated-colour caching and old-active-pin clearing.
- Actual pin decoder retains legacy 16-byte role/brightness/order settings and
  defaults external GPIO8 disabled. New 20-byte record round-trip, malformed old
  records, reserved pins, both GPIO banks, conflicts and limits are checked.
- Actual SettingsWeb.h in a native fixture checks old record load, thirteen-field
  GET/POST, auth/confirmation, duplicate/unknown/invalid fields, maintenance and
  cooldown gates, storage errors, clear-on-restart flag and deferred activation.
  The new external GPIO is not driven while the old boot configuration is active.
- Settings UI test checks external defaults, preset changes, conflicts, brightness
  validation and all thirteen fields in the confirmed save/restart request.
- Review of pinned esp32-hal-rgb-led.c confirms rgbLedWriteOrdered initialises RMT
  by GPIO, builds 24-bit RGB frames with selectable order and sends one pixel.
  Each active LED uses a separate GPIO/RMT channel. Hardware channel allocation,
  electrical signal timing and actual pixel behaviour have not been board-tested.
- Pixel writes stay in setup/loop; no RMT/GPIO work enters a Matter callback.
  PC output masks still cover only power/reset. Settings changes use the old
  pin map until reboot and clear only previously active LED data pins at reboot.

Previous shared-colour/indicator tests, name/credential migration and handlers,
rolling log, Matter reset, parsing, setup UI, power/Matter gates, HDD integration,
GPIO rules, dashboard disconnect and Wi-Fi startup-order regressions pass.

The new pin record is written only after an explicit successful settings save.
Older firmware cannot read it; use v0.3.6 or later once GPIO/LED settings are saved.
Network/name records remain unchanged. NVS APIs and RMT are compiled against the
SDK; native fixtures verify our logic rather than actual flash/radio/electronics.

## User-confirmed baseline / board checks

The user confirmed the original S3 Wi-Fi/dashboard, Scarab telemetry, onboard LED,
Alexa commissioning with three plugs and two temperature sensors, and later
status_light endpoint 6. The user now confirms Alexa button mapping through the
new request log and the dashboard colour dot. These confirmations do not verify
motherboard output electronics or the new external pixel.

Test v0.3.6 OTA retaining current name/login/pairing/GPIO settings; confirm external
output remains disabled on upgrade. With a properly wired single RGB pixel, test
GPIO8/selected GPIO, brightness/order, blink synchronisation, external-only mode,
and disabling/remapping clearing its last colour. Verify motherboard PLED sensing
still works when the ordinary case LED is replaced. Matter reset/name retention,
Alexa colour behaviour, extended heap/runtime, standby power, optocoupler readings
and electrical output/timing checks remain outstanding as applicable.

Both physical and Matter power-control enable flags stay false. No additional
Matter endpoint, automatic PC action or unauthenticated Hue route is introduced.
The external LED is an optional status output with its own 5 V/ground/DIN wiring;
it is not driven or powered by the motherboard PLED header.

Primary references:
- Pinned local Arduino-ESP32 3.3.12 cores/esp32/esp32-hal-rgb-led.c
- https://learn.adafruit.com/adafruit-neopixel-uberguide/powering-neopixels
- https://learn.adafruit.com/neopixel-levelshifter

## Preview.6 single-app migration
Portable tests passed, including exact layout/MD5, ESP image checksum and SHA, staging validation, unchanged NVS/power history addresses, memory diagnostics and dashboard USB selection. Companion web flasher mocked tests verify exact layout, no erase-all, app-before-table migration, cancellation, data preservation and refusal of secure/unknown layouts. The synthetic unit test is not a flashable firmware image. Arduino compilation, real USB migration, reboot and Alexa operation must still be tested on hardware.

## Preview.7 PCB and hardware-status validation
User confirmed preview.6's physical USB web update worked. Preview.7 uses the same
single app layout. Host tests exercise the fresh/legacy pin-record path with
mocked NVS, version-6 backups and legacy imports, conflicting/disabled case switch
GPIOs, safe output boot ordering, authenticated GPIO snapshots, UI live status and
stale/unknown values. Real Arduino compilation and physical preview.7 GPIO testing
are still required; status values represent sampled inputs or commanded outputs.

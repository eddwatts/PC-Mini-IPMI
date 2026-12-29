# PC Mini IPMI — v0.4.8-matter-preview.7

Preview.6's USB update was confirmed working by the user. Preview.7 keeps the exact
4 MiB single-factory-app partition layout (4,063,232-byte app; history at 0x9000;
64 KiB NVS at 0x3F0000). No new partition migration or Matter re-pairing is intended.

## PCB-specific defaults

Settings → Board & GPIO mapping now includes **PC Mini IPMI PCB — Rev M / N**,
plus the older Zero/Super Mini and Custom presets. Rev M and N have the same
documented GPIO assignments:

| Function | GPIO |
|---|---:|
| Power optocoupler output | 4 |
| Reset optocoupler output | 5 |
| Motherboard PLED input | 6 |
| HDD optocoupler input | 7 |
| External RGB status pixel | 8 |
| Case power LED output | 9 |
| PSU trip / interlock (fixed, reserved) | 10 |
| Case power switch input (active LOW) | 11 |
| Zero onboard RGB pixel | 21 |
| Default thermistor pins (independent settings, disabled by default) | 1 and 2 |

A genuinely new installation persists the Rev M/N preset before use. An existing
installation with no explicit pin settings keeps its prior generic defaults
(including case LED disabled). Older saved pin records decode without being
overwritten; their GPIO11 case switch behaviour is preserved, including automatic
disable if another saved signal already occupies GPIO11. Choose the PCB preset
explicitly on an upgraded board, then review the mapping and **Save & restart**.
The "Load selected preset GPIO defaults" button fills the form only; no pins
are changed until a successful save and reboot.

The switch input is now configurable; 0 disables it. The chosen input must
be an allowed GPIO unique from the outputs, optocouplers, LEDs and any enabled
thermistor. GPIO10 remains dedicated to PSU trip. Its actual mechanical
relay state is not sensed. Fresh PCB defaults do NOT arm remote power-control
or automatic thermal cutoff; their prior separate safety settings remain.
The physical case switch forwarding policy (debounce, held-through-boot
inhibit, lockout and lock/shutdown semantics) is unchanged. Rev N's DIRECT/GPIO
slide switch is not electrically sensed.

Pin settings record IPM4 retains the existing 20-byte size and adds the case
switch GPIO in the formerly reserved byte. New backups use JSON v6 (one new
pin field); v2–v5 backups remain readable. Older firmware cannot interpret
IPM4 or JSON v6; do not downgrade after saving new pin settings without a
deliberate configuration recovery plan. Export your old configuration before upgrading.
Wi-Fi, Matter, power history, and all other NVS partitions/records remain unchanged.

## Live hardware status

Open Dashboard → **Live hardware status**, or open `/#hardware-live`.
Settings has a direct link. The panel shows the actual saved GPIO numbers,
the raw input level, debounced held/pressed state and whether the physical
case button is being forwarded. It also shows motherboard PLED and HDD
instantaneous levels, recent HDD activity percentage/pulse count, power/reset
output latch levels, case LED latch, PSU-trip latch/requested state, last
commanded RGB channels and brightness for both pixels, and cached ADC
millivolts/temperature for both configured thermistors.

The authenticated read-only GET `/api/hardware` reads GPIO input and output
registers and existing sample caches. No GPIO writes, no extra ADC conversions,
no NVS writes and no added firmware timers. The browser polls approximately every
350 ms when expanded/visible, stops when closed or pairing/maintenance navigation
takes the interface offline, and clears unavailable/stale readings. Brief pulses
may occur between samples; output latches and RGB commands are not feedback from
the actual downstream LED, optocoupler, physical relay or motherboard. A DIRECT
mode button is not visible to the ESP32. Existing safety and telemetry behaviour
is not altered by the panel.

## Build & flash

From the Mini IPMI repository, in PowerShell:

```powershell
$stamp = Get-Date -Format "yyyyMMdd-HHmmss"
$buildPSRAM = "$env:TEMP\ipmi-preview7-psram-$stamp"
$buildNoPSRAM = "$env:TEMP\ipmi-preview7-nopsram-$stamp"
$fqbn = "esp32:esp32:esp32s3:CDCOnBoot=cdc,USBMode=hwcdc,FlashSize=4M,FlashMode=dio,PartitionScheme=huge_app"
arduino-cli compile --fqbn "$fqbn,PSRAM=enabled" --build-property upload.maximum_size=4063232 --build-path "$buildPSRAM" .\firmware\MiniIPMIMatter
if ($LASTEXITCODE -ne 0) { throw "PSRAM build failed" }
arduino-cli compile --fqbn "$fqbn,PSRAM=disabled" --build-property upload.maximum_size=4063232 --build-path "$buildNoPSRAM" .\firmware\MiniIPMIMatter
if ($LASTEXITCODE -ne 0) { throw "Non-PSRAM build failed" }
```

Use Arduino-ESP32 3.3.12; ensure Config.h contains no personal credentials.
Extract the preview.7 flasher overlay into the existing Web Flasher repo; preserve
Stats Display/EmojiPad changes and firmware directories. The new flasher compares
the manifest version with its catalog version instead of pinning it in JS.
Move the two existing IPMI variant directories to a temporary private backup
(not inside Git) before using the stage script. Stage both new builds before
committing. See the flasher README for complete commands. Your existing preview.6
device must use **Update** (application only). Never select Full flash for this test.

## Test checklist

1. Export the previous GPIO configuration. Close the serial sensor service and
   use the same safe bench procedure as preview.6; do not test connected outputs
   against a running/sensitive PC.
2. Web-update the PSRAM build and confirm serial WIFI?/MEM?/NVS?, existing
   history and the retained Matter fabric. On the existing device the old pin
   map must be unchanged until explicitly selecting/saving Rev M/N.
3. Select PCB Rev M/N and check all assignments. Save/restart; confirm GPIO9
   ordinary case LED, GPIO11 case switch and actual hardware status.
4. With appropriate safe isolated wiring, press/hold/release the switch, check
   raw/debounced/forwarding state, PLED and HDD, output latch, and PC Lock. Do not
   enable remote or thermal output operations just to test the display.
5. Switch to DIRECT with the PC off; firmware cannot see the mechanical selector.
   Test non-PSRAM separately and verify both builds' memory diagnostics.
6. Fresh setup on a spare board should preselect Rev M/N and retain the new
   preset after restart. Confirm an upgrade of an old custom mapping doesn't
   silently repurpose GPIO9 or GPIO11.

Host tests and mocked flasher tests are not physical validation. Source only;
no prebuilt binaries or GitHub deployment included.

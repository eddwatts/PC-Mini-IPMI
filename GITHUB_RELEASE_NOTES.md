> **Current preview.7 — PCB presets and live hardware diagnostics:** Rev M/N defaults on new installations only; existing GPIO assignments, Wi-Fi, Matter and history retained. The single-app USB update layout is unchanged. [Build, update and hardware test instructions](RELEASE_NOTES_v0.4.8-matter-preview.7.md).

# GitHub release draft — v0.4.7-preview.1

> **Historical preview.5:** Optional PSRAM allocation and memory/firmware diagnostics. Existing preview.4 devices retain the same layout and can update via app-only OTA. Select QSPI PSRAM only on appropriate hardware; boards without PSRAM use the same source with PSRAM disabled. [Build and test notes](RELEASE_NOTES_v0.4.8-matter-preview.5.md).

> **Preview.4 source testing:** See [partition migration, QR and validation](RELEASE_NOTES_v0.4.8-matter-preview.4.md). Do not publish a firmware binary until the target build and hardware migration are verified.

**PC Mini IPMI** — an ESP32-S3 PC front-panel controller with local web
management, optional Matter functionality and two independently monitored GPU
power-cable temperature probes.

## In this release candidate

- Firmware source v0.4.7 with the first-boot NVS unlock fix and read-only
  `THERMAL_DATA?` command for optional cable telemetry.
- Rev N 75 × 55 mm KiCad PCB, footprint library, layout image and an included
  KiCad 10.0.6 DRC report showing no reported violations or unconnected pads.
- DPDT case power-button selection between GPIO11-controlled and direct bypass.
- Documentation for safe first boot, the optocoupler inputs/outputs, GPIO10
  PSU-trip integration, optional NTC sensors and source builds.

## Validation status

**Developer preview / hardware not yet validated.** Relevant portable C++ and
Python tests have been run, but the complete ESP32 firmware has not been built
or flashed here. Rev N has not yet been manufactured and verified. Wi-Fi/Matter
remote power-output flags are disabled by default. Do not connect an untested
PCB to a live motherboard or PSU wiring.

## Before shipping hardware or binaries

- Build with Arduino-ESP32 3.3.12, 4 MB flash, custom single-app partition;
  verify the generated firmware remains under the selected application limit.
- Bench test new-ESP32 first boot, NVS lock persistence, short/long case-button
  presses, DIRECT bypass, LED sensing and both NTC sensors.
- Verify Rev N switch orientation and the actual F_PANEL pinout with a meter.
- Decide on and include the separate PCB/hardware licence; add a schematic.

**Optional companion:** https://github.com/eddwatts/PC-Stats-Display

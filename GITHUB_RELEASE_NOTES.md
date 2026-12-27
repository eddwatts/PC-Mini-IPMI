# GitHub release draft — v0.4.6-preview.1

**PC Mini IPMI** — an ESP32-S3 PC front-panel controller with local web
management, optional Matter functionality and two independently monitored GPU
power-cable temperature probes.

## In this release candidate

- Firmware source v0.4.6 with the first-boot NVS unlock fix and read-only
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

- Build with Arduino-ESP32 3.3.12, 4 MB flash, documented `no_fs` partition;
  verify the generated firmware remains under the selected application limit.
- Bench test new-ESP32 first boot, NVS lock persistence, short/long case-button
  presses, DIRECT bypass, LED sensing and both NTC sensors.
- Verify Rev N switch orientation and the actual F_PANEL pinout with a meter.
- Decide on and include the separate PCB/hardware licence; add a schematic.

**Optional companion:** https://github.com/eddwatts/PC-Stats-Display

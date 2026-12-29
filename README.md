> **Current preview.7 — PCB presets and live hardware diagnostics:** Rev M/N defaults on new installations only; existing GPIO assignments, Wi-Fi, Matter and history retained. The single-app USB update layout is unchanged. [Build, update and hardware test instructions](RELEASE_NOTES_v0.4.8-matter-preview.7.md).

# PC Mini IPMI

**ESP32-S3 PC power management, front-panel control and hardware monitoring.**  A small controller that operates separately from the host operating system, with a local web interface, Matter integration, PC power/reset optocouplers, motherboard LED sensing and optional thermal protection.

**Project:** [PC Mini IPMI](https://github.com/eddwatts/PC-Mini-IPMI)  
**Companion (optional):** [PC Stats Display](https://github.com/eddwatts/PC-Stats-Display)

![Rev N PCB layout](docs/images/rev-n-layout.png)

## What it does

- Provides physical power/reset control through isolated PC817 optocouplers, motherboard power and HDD activity sensing, and LED feedback.
- Supports a **GPIO11-controlled case power button** (including hold-forced-off handling) or **direct motherboard pass-through** using Rev N's on-board DPDT slide switch.
- Offers a Wi-Fi setup portal, password-protected local dashboard and Matter device integration. On-device controls and Wi-Fi work independently of Windows.
- Implements configurable PC Lock and an optional GPIO10 PSU-trip relay interface. Thermal sensing uses two NTC inputs; the PSU-trip interposer/relay is **not part of the PCB alone**.
- Optionally accepts host CPU/GPU telemetry from the shared Windows Rust sensor service; the controller does **not** need the service to operate its physical inputs.

## Hardware

The **Rev N** PCB is 75 × 55 mm, two-layer, intended for an **ESP32-S3 Zero** module, with two matching 2×4 front-panel headers (`JMB` and `JCASEFP`), PC817s, a keyed 3-pin PSU-trip output and four M3 mounting holes. The original KiCad project, local footprints, board README and included **KiCad 10.0.6 DRC report (0 reported violations; 0 unconnected)** are in [`hardware/RevN`](hardware/RevN/).

**Rev N has not yet been manufactured and physically validated.** KiCad DRC is necessary but is not a hardware safety certificate. There is **no full schematic** in the current source package; confirm the pinout, switch orientation, optocoupler output polarity and PSU-trip circuit against your actual motherboard before connecting it.

## Firmware

The Arduino sketch is in [`firmware/MiniIPMIMatter`](firmware/MiniIPMIMatter/). The source includes the **fresh-NVS first-boot fix** in `ThermalRuntime.h`, allowing a new board to start *unlocked* while retaining deliberate saved locks after reboot.

**Previous v0.4.8-matter-preview.5:** separate internal RAM and PSRAM diagnostics, PSRAM-preferred history/JSON buffers with safe internal-RAM fallback, and actual application-slot usage. Preview.4 to preview.5 used the former dual-slot OTA workflow. See [release notes and build options](RELEASE_NOTES_v0.4.8-matter-preview.5.md).

**New in v0.4.8-matter-preview.4:** main NVS moves to 64 KiB and power history gets its own 20 KiB partition, with the two OTA slots unchanged. Matter QR codes are drawn locally by the browser. **Existing devices: compile first, then use the one-time USB migration to keep credentials and settings; do not use ordinary Upload for the first migration.** See [migration and testing instructions](RELEASE_NOTES_v0.4.8-matter-preview.4.md).

**New in v0.4.8-matter-preview.3:** Matter is off on a fresh installation (and on an upgrade without a saved enable preference). Use the dashboard Matter integration panel to prepare a unique manual code and request a one-shot, five-minute pairing boot. Wi-Fi-only commissioning is preferred; BLE-assisted is a fallback. A successful pairing keeps Matter online for the 60-second discovery grace, then restores HTTP without a second restart, subject to Wi-Fi and heap headroom. Settings includes an on-demand NVS breakdown and confirmed clear-power-history action. See [release notes](RELEASE_NOTES_v0.4.8-matter-preview.3.md), [known-working preview.2](RELEASE_NOTES_v0.4.8-matter-preview.2.md) and [initial lifecycle notes](RELEASE_NOTES_v0.4.8-matter-preview.md).

**Important:** The source's remote power/Matter power-output feature flags are disabled by default for bench testing. The GPIO11 physical button path is separate; check the actual GPIO and configuration flags before connecting to a motherboard. Do not assume the web/Matter power buttons are ready merely because the board powers up.

See [firmware notes](docs/MINI_IPMI_FIRMWARE.md) and [getting started](docs/GETTING_STARTED.md). For the sketch build, use Arduino-ESP32 **3.3.12**, an ESP32-S3 Zero configuration with **4 MB flash**, and the documented partition/USB settings. The new factory application has twice the old slot capacity; measure actual use after each build.

## First installation (do this before connecting F_PANEL)

1. Assemble and visually inspect the PCB; verify front-panel pinout and isolation using a meter.
2. **Flash the ESP32 and test it over USB first.** Confirm that PC Lock is OFF, no emergency latch is set, and the GPIO10 output is inactive. Reflashing normally preserves NVS; a board previously locked may remain locked.
3. Verify standby USB power exists with the host PC switched off. A GPIO-controlled power button requires the ESP32 to remain powered in standby.
4. Confirm the DPDT slide switch's **actual contact mapping** with a continuity tester. In DIRECT mode the case switch must bypass the ESP32; in GPIO mode it must be isolated and connect only to GPIO11/GND.
5. Confirm a short button press and a long forced-off hold on the test motherboard, including the case where PC Lock blocks power-on but **must not block power-off** while the PC is already on.
6. Only then connect the motherboard and front-panel cabling. Power off and unplug the PC before changing wiring or slide-switch mode.

## Optional GPU-cable telemetry over USB (firmware 0.4.7 preview)

After the Windows service has verified Mini IPMI's USB identity, it may issue a
read-only `THERMAL_DATA?` command. Mini IPMI replies with the two NTC probe
readings in tenths of a degree Celsius, or `-1` when a sensor is unavailable.
This never changes protection thresholds, the thermal latch or PC Lock.
The shared Rust service can forward available temperatures to a compatible
PC Stats v0.6.1 screen for optional graphs and USB CSV logging.

## Companion software

Install the independent [PC Stats Sensor Service](https://github.com/eddwatts/PC-Stats-SensorService/releases), Windows service `PCStatsSensorService` (v0.3.10 or newer). The same service supports the optional [PC Stats Display](https://github.com/eddwatts/PC-Stats-Display) and EmojiPad without needing the full tray or Studio. It sends read-only PC telemetry; it does not send power/reset commands. See [shared service installation](SHARED-SENSOR-SERVICE.md) for legacy migration.

## Repository contents

- `firmware/` — ESP32 Arduino sources, tools and tests.
- `hardware/RevN/` — KiCad board, footprint library, board notes and DRC report.
- `docs/` — build, wiring, firmware and release notes.

## Status and warnings

**Development / hardware-review release.** This source is supplied for technical inspection and bench testing. The optional PSU-trip circuit must be designed so an ESP32 reboot, power loss or failed relay cannot create an unsafe condition. Never wire ESP32 GPIO directly to motherboard front-panel signalling in place of the intended isolation.

Original software code is released under [MIT](LICENSE), consistent with the related EmojiPad project. **Confirm and publish a separate hardware-licensing decision** before describing the PCB designs as openly licensed for reuse. Third-party components retain their own terms.

### Cable sensor safety update (0.4.7 preview)

A sensor fault after a last valid temperature at/above the configured warning threshold is elevated to critical; newly configured rise-warning defaults detect sustained trends rather than only sudden per-sample jumps. `THERMAL_DATA?` sends `-1` for unavailable and `-2` for faulty probes, allowing updated PC Stats displays to show red `FAULT` indicators. See [read-only cable telemetry](docs/USB_CABLE_TELEMETRY.md). Auto-shutdown is **disabled by default** and must only be armed after physical validation; existing stored thermal settings are preserved.

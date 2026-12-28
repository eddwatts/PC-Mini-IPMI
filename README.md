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

**Important:** The source's remote power/Matter power-output feature flags are disabled by default for bench testing. The GPIO11 physical button path is separate; check the actual GPIO and configuration flags before connecting to a motherboard. Do not assume the web/Matter power buttons are ready merely because the board powers up.

See [firmware notes](docs/MINI_IPMI_FIRMWARE.md) and [getting started](docs/GETTING_STARTED.md). For the sketch build, use Arduino-ESP32 **3.3.12**, an ESP32-S3 Zero configuration with **4 MB flash**, and the documented partition/USB settings. Firmware size is close to the app partition limit, so measure after changes.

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

The optional [PC Stats Display](https://github.com/eddwatts/PC-Stats-Display) project includes the shared `EmojiPadSensorService` Rust Windows service and a separate touchscreen display. The service can send PC telemetry to Mini IPMI without installing EmojiPad's tray or Studio. It does not send power/reset commands over the telemetry path.

## Repository contents

- `firmware/` — ESP32 Arduino sources, tools and tests.
- `hardware/RevN/` — KiCad board, footprint library, board notes and DRC report.
- `docs/` — build, wiring, firmware and release notes.

## Status and warnings

**Development / hardware-review release.** This source is supplied for technical inspection and bench testing. The optional PSU-trip circuit must be designed so an ESP32 reboot, power loss or failed relay cannot create an unsafe condition. Never wire ESP32 GPIO directly to motherboard front-panel signalling in place of the intended isolation.

Original software code is released under [MIT](LICENSE), consistent with the related EmojiPad project. **Confirm and publish a separate hardware-licensing decision** before describing the PCB designs as openly licensed for reuse. Third-party components retain their own terms.

### Cable sensor safety update (0.4.7 preview)

A sensor fault after a last valid temperature at/above the configured warning threshold is elevated to critical; newly configured rise-warning defaults detect sustained trends rather than only sudden per-sample jumps. `THERMAL_DATA?` sends `-1` for unavailable and `-2` for faulty probes, allowing updated PC Stats displays to show red `FAULT` indicators. See [read-only cable telemetry](docs/USB_CABLE_TELEMETRY.md). Auto-shutdown is **disabled by default** and must only be armed after physical validation; existing stored thermal settings are preserved.

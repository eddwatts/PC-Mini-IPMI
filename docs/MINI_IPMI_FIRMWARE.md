> **Current preview.7 — PCB presets and live hardware diagnostics:** Rev M/N defaults on new installations only; existing GPIO assignments, Wi-Fi, Matter and history retained. The single-app USB update layout is unchanged. [Build, update and hardware test instructions](../RELEASE_NOTES_v0.4.8-matter-preview.7.md).

# PC Mini IPMI firmware

> **Historical preview.5:** Optional PSRAM allocation and memory/firmware diagnostics. Existing preview.4 devices retain the same layout and can update via app-only OTA. Select QSPI PSRAM only on appropriate hardware; boards without PSRAM use the same source with PSRAM disabled. [Build and test notes](../RELEASE_NOTES_v0.4.8-matter-preview.5.md).

> **Historical preview.4 storage layout:** Existing stock-layout 4 MB devices must use the [one-time USB migration](../RELEASE_NOTES_v0.4.8-matter-preview.4.md) before ordinary upload to preserve settings, Wi-Fi and Matter. Fresh installs use the new sketch partition table; subsequent OTA on the migrated layout is unchanged.

## Purpose

An ESP32-S3 controller for a PC's front-panel interface. It can perform a motherboard power-button or reset-button operation even when Windows is frozen, and can observe motherboard PLED/HDD activity through dedicated optocouplers. The controller offers a password-protected local web UI, optional Wi-Fi Matter endpoints, sensor telemetry reception over USB and optional GPU connector temperature monitoring.

**Source baseline reviewed:** `0.4.6-cables-preview` (based on the first-boot-corrected v0.4.5 source; Arduino-ESP32 3.3.12). This is source-level firmware, not a hardware-certified release.

## Electrical GPIO map for Rev N

| ESP32 GPIO | Function | Notes |
| --- | --- | --- |
| 4 | POWER output | Active-HIGH drive to PC817; output is across motherboard PWR_SW |
| 5 | RESET output | Active-HIGH drive to PC817; output is across motherboard RESET |
| 6 | Motherboard PLED input | Optocoupler output, active LOW; state comes from motherboard, not Windows |
| 7 | HDD LED input | Optocoupler output, active LOW; activity indicator rather than actual disk bandwidth |
| 8 | External addressable RGB LED | Via series resistor on PCB; no level shifter fitted |
| 9 | Ordinary case PLED output | **Must be configured in settings** if used; not active by default |
| 10 | Optional PSU trip | Active HIGH, PCB includes 330 Ω series resistor; external relay logic must be checked |
| 11 | Physical CASE PWR input | Active LOW with internal pull-up; routed by Rev N's switch in GPIO mode through 1 kΩ series resistor |
| 1, 2 | NTC ADC channels | Dual optional thermistors for GPU cable/connector monitoring |
| 21 | ESP32-S3 Zero onboard RGB | Board-dependent; verify module |

GPIO roles are configurable in firmware for supported boards, but **Rev N's actual copper is fixed**. Don't change a role to an incompatible pin simply because the firmware permits it.

## PC power and lock behaviour

### Rev N hardware switch

- **GPIO:** case PWR button → GPIO11 + ESP32 GND; firmware forwards a held press through the optocoupler on GPIO4. If locked, a *new* press while the PC is off/unknown is blocked. An already authorised shutdown hold is not cancelled merely because PLED goes low during shutdown.
- **DIRECT:** case PWR button → motherboard PWR_SW contacts. The button is usable without firmware, but PC Lock cannot block a direct physical press.

The firmware's `CasePowerButton` logic debounces the input and uses motherboard PLED state to distinguish allowing a shutdown while locked from blocking power-on. It does not rely on host Windows telemetry for this safety decision.

### First-boot lock fix

On a completely fresh ESP32, opening the `ipmi-thermal` NVS namespace read-only failed if that namespace did not yet exist. This was incorrectly treated as a storage error and could assert PC Lock / GPIO10 PSU trip. The reviewed source changes the load to:

```cpp
if (!prefs.begin("ipmi-thermal", false)) {
    // Real storage-open failure: preserve the protective response.
    // See source implementation for complete handling.
}
```

Read-write mode allows a genuinely missing namespace to be created. New boards read an unlocked default. Existing manual locks and thermal latches in NVS **remain stored and are restored on reboot**; a real NVS error still takes the protective path. Reflashing normally leaves NVS intact.

### Hardware output defaults

The reviewed `Config.h` deliberately includes:

```cpp
constexpr bool ENABLE_POWER_CONTROL = false;
constexpr bool ENABLE_MATTER_POWER_CONTROL = false;
constexpr bool ENABLE_CASE_POWER_INPUT = true;
```

The GPIO11 **physical case-button forwarding path** is separate from web/Matter remote output enable flags. It is active when a compatible GPIO11 input is available. Web and Matter power/reset/force-off actions should only be enabled after safe power/PLED testing.

## Interface and functions

- **Web:** setup, authenticated dashboard, PC power history/CSV, settings, temperature thresholds, configurable status colours, GPIO mapping, USB firmware update link, configuration backups and recent event log.
- **Matter (off by default; dashboard-controlled, one-shot five-minute pairing):** PC power (on/off style endpoint), momentary RESET, momentary FORCE OFF, CPU/GPU temperature telemetry and a status indicator. Pairing and available endpoints depend on configured firmware features and controller compatibility.
- **USB serial:** passive device identification and a legacy Scarab-compatible telemetry interface for the shared Rust sensor service, as well as serial diagnostics/recovery commands.
- **Thermal:** two optional NTC channels, configurable sensor types (100K B3950 or Semitec 104GT-2), warnings and opt-in emergency response. Sensor presence checks exist; unconnected probes should not be treated as real temperature readings.
- **PC Lock:** persisted manual lock; optional trip output on GPIO10. The external PSU-trip/relay path is experimental. It is not fail-safe when the microcontroller loses power or resets.

## Building

Use the archive's `MiniIPMIMatter` Arduino sketch directory including all adjacent headers.

1. Install Arduino-ESP32 **3.3.12**.
2. Select **ESP32S3 Dev Module**, USB hardware CDC/JTAG, USB CDC on boot, 4 MB flash, DIO, **Huge APP** menu with the sketch's custom single-app partition table. Use the current build command in the preview.6 notes.
3. Confirm the board variant and flash settings, then compile `MiniIPMIMatter/MiniIPMIMatter.ino`.
4. Flash over native USB (BOOT/RESET recovery where necessary). Don't erase existing NVS just to update firmware unless a full reset is intended.
5. Check PC Lock, output states and the PLED input before connecting to the motherboard.

Example Arduino CLI settings from development:

```powershell
arduino-cli compile --fqbn "esp32:esp32:esp32s3:CDCOnBoot=cdc,USBMode=hwcdc,FlashSize=4M,FlashMode=dio,PartitionScheme=huge_app" --build-property upload.maximum_size=4063232 MiniIPMIMatter
```

**Firmware size is close to the dual-slot partition limit**, so verify program flash usage against the actual partition and your toolchain version on every build. Check that no credentials or private test logs are embedded in a public binary/source release.

## Reference documentation carried with the source

The source archive already contains `QUICKSTART.md`, `UPDATE.md`, `VALIDATION.md`, `PASSWORD-RECOVERY.md`, `RELEASE-NOTES-CASE-POWER-GPIO11.md`, `RELEASE-NOTES-PC-LOCK.md`, `RELEASE-NOTES-REV-M-FIRST-BOOT.md` and detailed feature release notes. Preserve those rather than deleting the historical technical notes during GitHub cleanup.

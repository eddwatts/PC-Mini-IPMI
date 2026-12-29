> **Current preview.7 — PCB presets and live hardware diagnostics:** Rev M/N defaults on new installations only; existing GPIO assignments, Wi-Fi, Matter and history retained. The single-app USB update layout is unchanged. [Build, update and hardware test instructions](../RELEASE_NOTES_v0.4.8-matter-preview.7.md).

> **Current v0.4.1 thermal enable/disable test source:** Open Settings > GPU connector protection to select Off/On and Disabled/B3950/104GT-2 independently for each probe. Older saved types remain configured until you change them. JSON v5 backups include the master switch. See RELEASE-NOTES-THERMAL-ENABLE.md. No precompiled ESP32 binary included.

> **Historical preview.5:** Optional PSRAM allocation and memory/firmware diagnostics. Existing preview.4 devices retain the same layout and can update via app-only OTA. Select QSPI PSRAM only on appropriate hardware; boards without PSRAM use the same source with PSRAM disabled. [Build and test notes](../RELEASE_NOTES_v0.4.8-matter-preview.5.md).

> **Historical preview.4 storage layout:** Existing stock-layout 4 MB devices must use the [one-time USB migration](../RELEASE_NOTES_v0.4.8-matter-preview.4.md) before ordinary upload to preserve settings, Wi-Fi and Matter. Fresh installs use the new sketch partition table; subsequent OTA on the migrated layout is unchanged.

> **Current v0.4.0 thermistor-selection source:** Compile and upload using the existing ESP32-S3 `no_fs` layout without erasing flash, then open Settings → GPU power connector protection and choose each sensor's type. Existing saved type values default to B3950. A new JSON v4 backup includes thermal settings. See RELEASE-NOTES-THERMISTOR-TYPES.md; the older v0.3.6 instructions below are historical and their referenced firmware files are **not** included with this source ZIP.

# Historical: Update to v0.3.6 — optional external case NeoPixel

Includes saved PC names, dashboard status dot, Matter pairing reset and the
32-entry rolling request log from previous releases.

## Install

1. Extract the ZIP. Open the controller dashboard and log in.
2. Under **Firmware update**, upload
   `firmware/pc-ipmi-s3-zero-v0.3.6-app.bin` and accept restart.
3. Keep the ESP32 powered until the page reloads. Check version **0.3.6**.
4. Open `/settings`; the new **External case status LED (optional)** section is
   disabled by default. Leave it disabled until a pixel is wired.

This app-only update preserves names, Wi-Fi/login, Matter pairing and existing
GPIO assignments. Old pin records are read with external output disabled. There
is no new Matter endpoint, so this feature does not require Alexa re-pairing.
The full **-usb.bin** is for initial flashing and resets stored configuration.

## Configure the optional light

| Setting | Default |
| --- | --- |
| External NeoPixel | Disabled |
| Data GPIO | 8, editable; must be exposed and unused |
| Brightness | 16, editable 0–64 |
| Colour order | GRB; RGB also supported |

It mirrors the shared status colours and the onboard LED's blinks. Brightness
and colour order can differ independently. The external LED works when onboard
feedback is disabled. Dashboard/Matter show the steady base colour as before.
Saving GPIO/LED settings restarts the controller; old active pixels are cleared
just before restart so disabling/remapping does not leave them latched on.

The settings API now expects all thirteen GPIO/LED fields; refresh the settings
page if an older cached form reports a field-count error. Save creates a new
20-byte pin record. Older firmware does not understand that record, so use v0.3.6
or later after saving these settings.

## Optional hardware

Use one RGB WS2812B/NeoPixel with separate supply, common ESP32 ground and DIN.
The motherboard PLED stays connected to the protected optocoupler input. The pixel
is not powered from the motherboard PLED header. See EXTERNAL-LED-WIRING.md for
5 V power, logic buffer and series data resistor guidance.

Changing the physical case light is optional; the new output is off in this
supplied build. Both power-control enable flags remain false. LED data cannot be
assigned to a PC-switch/input role or the configured onboard RGB pin.

## Status and checks

Green = fresh telemetry; amber = lit PLED without telemetry; blue = unlit PLED
without telemetry or Wi-Fi connecting; purple = uncertain PLED/pairing; red =
active/recent PC action; cyan = maintenance; white = setup. Physical connection/
pairing/setup indications blink. The webpage uses grey when unreachable.

The user confirmed Alexa button mapping through the log and the dashboard dot.
The external LED's wiring, colour order, RMT behaviour and migration on hardware
remain to be tested. See VALIDATION.md for software evidence.

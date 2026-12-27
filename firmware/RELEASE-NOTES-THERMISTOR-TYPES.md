# PC Mini IPMI v0.4.0-thermistor-select-test — mixed thermistor types

Experimental revision; this is **not** a certified GPU connector protection device.

## New settings

In **Settings → GPU power connector protection**, select the thermistor fitted on each channel:

| Setting | ID | R25 | Nominal beta (25/85 C) |
| --- | ---: | ---: | ---: |
| 100K NTC B3950 (default) | 0 | 100 kΩ | 3950 K |
| Semitec 104GT-2 | 1 | 100 kΩ | 4267 K |

Sensor A and Sensor B are independent. You can mix a standard B3950 and a 104GT-2, use two of either type, or install just one. **Sensor type is not auto-detected**; only presence is auto-detected. A sensor disconnected after successful detection still produces a sensor fault.

The 104GT-2 nominal beta follows Semitec's 104GT-2 datasheet. The simple beta equation is an approximation; verify readings against a trusted thermometer around the intended warning/cutoff temperatures before enabling emergency shutdown.

## Electrical wiring

No changes to the divider: **each ADC input requires a 100 kΩ pull-up to 3.3 V**; the two-wire NTC connects from ADC input to ESP32 ground. A 100 nF ADC-to-ground filter capacitor is recommended. Keep the pull-up fitted on an unused input so the firmware correctly reports 'not connected'. See RELEASE-NOTES-DUAL-NTC.md.

## Persistence and backwards compatibility

- Firmware retains the existing **12-byte `ipmi-thermal/settings` NVS record**, reusing two previously reserved zero bytes for the type IDs. A normal upload with the existing `no_fs` partition layout should retain Wi-Fi, Matter and configured settings. No erase or partition change.
- Existing v0.3.8/0.3.9 thermal records read as **B3950 + B3950**; only change the type of a channel after confirming its connected NTC.
- Configuration exports are now **JSON v4** and include all thermal settings, including both probe types. The importer still accepts v2/v3 backups; these preserve the destination controller's existing thermal settings.
- A v4 backup with automatic shutdown armed cannot enable it on a board where it was disabled; arm and test it through the thermal settings page first. This prevents accidentally activating hardware controls when transferring configurations between PCs.
- **Rolling back to an older firmware after saving 104GT-2 type selection:** older firmware interprets these two bytes as reserved and may reject the thermal record, reverting to default thermal settings. Check the thermal page and **leave automatic shutdown disabled** on any rollback until readings and GPIOs are re-verified.

## APIs and validation

- `GET /api/thermal` returns `sensor_type_a`, `sensor_type_b` as numeric IDs 0/1.
- `POST /api/thermal` now expects **exactly eight fields**: `gpio_a`, `gpio_b`, `sensor_type_a`, `sensor_type_b`, `warning_c`, `critical_c`, `rise_tenths`, `auto_shutdown`.
- The USB `THERMAL?` diagnostic prints the selected type beside the raw ADC millivolts and interpreted temperature.
- All editable web HTML/CSS/JS are regenerated into gzip headers using `python tools/embed_web_gzip.py`, and the embedded gzip arrays are verified byte-for-byte.
- Automatic emergency shutdown remains off by default. No new Matter endpoint or Scarab change.

## Tests

The firmware source includes native C++ tests for both conversion curves, independent channel selections, invalid type rejection, thermal settings persistence and restore compatibility; and browser tests for both selectors and JSON v4 backups. Full Arduino ESP32-S3/Matter compilation and physical measurements require the board toolchain and connected hardware.

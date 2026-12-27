# PC Mini IPMI - modern settings page (source update)

This source update builds on the uploaded combined PLED + Scarab telemetry brightness implementation.

## Changes made

- Replaced the entire `/settings` layout with a modern responsive dark interface, including navigation, grouping, clearer GPIO mapping and a clean save panel.
- Added an illustrative external NeoPixel preview with PC on/off tabs, separate 0-64 brightness sliders, current readings and colour glow.
- The preview obtains the existing controller `status_rgb` and `status_text` from `GET /api/status` about every six seconds. If status cannot be read, it uses a labelled green preview colour. It cannot simulate blink timing or exact physical brightness.
- The sliders change the browser preview immediately; **the hardware changes only after confirmed Save & restart**.
- Preserved the existing 14-field `/api/settings` payload, auth/confirmation checks, NVS pin/brightness record and the separate name-saving flow.
- Preserved power detection rule: external PC-off brightness applies only when PLED is confirmed off AND Scarab telemetry is not fresh. PLED on, PLED blinking/unknown and fresh Scarab telemetry keep normal brightness.
- No external CSS/fonts/JavaScript dependencies.

## Source/build clarification

The uploaded source ZIP is an **Arduino-ESP32 sketch** at `MiniIPMIMatter/MiniIPMIMatter.ino` using Arduino-ESP32 3.3.12. It is **not** an ESP-IDF / Espressif-IDE native project: there is no `CMakeLists.txt` or `idf_component.yml`. Running `idf.py build` in this ZIP will not work without converting/integrating it into the actual ESP-IDF project.

A previously verified command for this sketch layout (PowerShell in the folder containing `MiniIPMIMatter`) is:

```powershell
arduino-cli compile --fqbn "esp32:esp32:esp32s3:CDCOnBoot=cdc,USBMode=hwcdc,FlashSize=4M,FlashMode=dio,PartitionScheme=no_fs" --warnings all --output-dir build MiniIPMIMatter
```

**This redesign is source-only.** A firmware build for this changed version has not been completed here, nor has it been flashed or hardware-tested. Do not flash the previous v0.3.6 binaries and expect the new UI. Compiled firmware and debug ELF files from the earlier ZIP were intentionally excluded to avoid mistaking them for updated builds.

If you are now developing in the native Espressif-IDE project, merge `SettingsPage.h` into that corresponding source tree after checking its API/header conventions, or supply the native project for a proper integration.

## Checks completed

- All 5 JavaScript page tests passed (including new preview interaction, API colour, dual brightness and confirmed 14-field POST).
- All 15 native C++ logic/handler tests passed using g++ C++17 with `-Wall -Wextra -Werror`.
- HTML ID uniqueness and page structure checked.
- Browser screenshot rendering and full Arduino/ESP-IDF compile were **not** completed in this environment.

## Viewing the new interface

Open `settings-preview-modern.html` locally in a browser. This is a non-connected design preview with mock settings/status; confirmation dialogs for saving are disabled and it does not access any device. The actual firmware serves `SettingsPage.h` at `/settings`.

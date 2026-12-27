# PC Mini IPMI - configurable status colours

This update continues from `pc-mini-ipmi-modern-settings-source.zip` (the firmware source with the modern settings page and combined PLED + telemetry brightness detection).

## What is new

- Nine independently configurable RGB status colours, each with a dropdown and swatch in **Settings > Status colours**.
- Fifteen curated colours (not arbitrary colour values) offered to keep the UI simple and the embedded storage compact.
- Selecting a colour previews it in the external LED illustration; click **Save colours** to apply all nine selections.
- Original palette retained exactly as the defaults, including the original status blink patterns and precedence rules.
- Restore original colours button (preview first; press Save colours to persist).
- Firmware's unified `currentFeedback()` now resolves the selected colour before any outputs see it; changes reach the onboard pixel, external case pixel, authenticated `/api/status` response, dashboard status dot/text, and Matter status-light endpoint.
- No need for a reboot to save colours: preferences saved under separate `ipmi-colours` NVS namespace and applied immediately. A save during maintenance, relays/cooldown, pending Matter command or restart is refused (HTTP 409). GPIO assignments and device identity are unaffected.
- `/api/status` now provides `status_state` (0..8) in addition to the existing `status_text` and `status_rgb`. No existing keys were removed.
- Existing 14-field GPIO settings API, saved GPIO blob, power controls, and light brightness/colour order remain unchanged.
- Source includes a browser-only offline HTML preview; changes there are not sent to hardware and cannot be saved.

## Original status defaults

| Firmware state | Default colour | Pattern |
| --- | --- | --- |
| Updating / restarting | Cyan | Steady |
| Power/reset action active or recent | Red | Steady |
| Setup Wi-Fi active | White | Blink |
| Wi-Fi disconnected / connecting | Blue | Blink |
| Waiting for Matter pairing | Purple | Blink |
| Fresh Scarab telemetry | Green | Steady |
| PLED lit; telemetry missing | Orange | Steady |
| PLED unlit; telemetry missing | Blue | Steady |
| PLED uncertain; telemetry missing | Purple | Steady |

### APIs and storage

- `GET /api/colours`: `{states:[{id,name,colour}],palette:[{name,rgb}],defaults:[...]}`.
- `POST /api/colours`: exactly nine form-urlencoded fields `state_0`..`state_8`, each a valid palette ID 0..14, authenticated with `X-Mini-IPMI: 1` and `X-Confirm: YES` headers. Returns `{saved:true,applied:true}` on success.
- NVS blob: `StatusColours` = magic `IPC1` + nine palette IDs + 3 reserved bytes. An absent, invalid or incompatible blob uses original firmware colours without touching existing saved settings.
- Palette IDs are persistent format: append new options rather than reorder.
- No new Matter endpoint or ability to externally control power/reset.

## Test results and firmware build

- Native C++ tests: **17 passed** (including new palette defaults/validation and NVS/HTTP handler guard tests).
- Node.js page tests: **5 passed** (including nine dropdowns, colour swatches, save and restore behaviour).
- Not compiled for ESP32 and not flashed/hardware-tested; requires an ESP32-S3 firmware build using your actual toolchain. No new `.bin` is included.
- The supplied project is still **Arduino-ESP32 3.3.12 `.ino` source**, not a native ESP-IDF/Espressif-IDE CMake project. If your current primary project uses native ESP-IDF, merge the changes into its code structure first. See `BUILD-DUAL-BRIGHTNESS.md` for the legacy Arduino CLI command **only if building this source layout**.
- The changes add HTML/C++/NVS metadata, so check actual partition size and flash footprint before flashing a 4 MB unit (the previous 0.3.6 image was ~94% of its application slot).

# Gzip web-page optimisation (source only)

Based on the configuration-backup and power-history revision. No power control, Matter, Scarab telemetry, GPIO, NVS format, API paths, page markup or JavaScript behaviour was intentionally changed.

## Why

The previous sketch stored the three browser pages as uncompressed `const char[] PROGMEM` strings. On a 4 MB S3 using the `no_fs` dual-OTA partition scheme, the user reported **1,996,353 / 2,031,616 bytes** of sketch program usage (~98%). Flash headroom is tight, so gzip the static browser pages rather than removing functionality or changing partition boundaries.

| Browser page | Previous raw bytes | New gzip bytes | Saved asset bytes |
| --- | ---: | ---: | ---: |
| Dashboard | 21,827 | 7,592 | 14,235 |
| Settings | 41,814 | 11,911 | 29,903 |
| Setup | 4,598 | 2,005 | 2,593 |
| **Total** | **68,239** | **21,508** | **46,731** |

These are **embedded resource byte counts**, not measurements from a newly linked ESP32 firmware image. The final firmware saving may differ because of code generation, linking and alignment. RAM usage should not materially increase: pages are stored in flash and streamed directly to the HTTP client; the ESP32 does **not** decompress the HTML.

## Changes

- `web/Dashboard.html`, `web/SettingsPage.html`, and `web/SetupPage.html` are now the **editable originals**. Their HTML/CSS/JS content is byte-for-byte unchanged.
- `tools/embed_web_gzip.py` generates deterministic gzip arrays into the corresponding `MiniIPMIMatter/*.h` headers. The generated headers are **already included** so ordinary Arduino IDE or CLI builds require no Python.
- `MiniIPMIMatter/GzipWeb.h` sends the compressed resource using `Content-Encoding: gzip`, `Content-Type: text/html; charset=utf-8`, and the **four-argument** `WebServer::send_P` overload with `sizeof(...)`. This is necessary because gzip is binary and can contain NUL bytes.
- The existing authentication, setup Wi-Fi restriction and response security headers still run before page delivery; the API and uploads remain uncompressed and unchanged.
- Node page tests run against the editable `web/*.html` instead of searching for source HTML inside generated C++ headers.

## Editing and regenerating the web interface

Edit files under `web/`, **not** the generated `.h` headers. From the project root:

```powershell
py -3 tools\embed_web_gzip.py
py -3 tools\embed_web_gzip.py --check
```

Python 3 is needed **only when editing web pages**. The pre-generated headers compile as normal using the existing Arduino-ESP32 sketch workflow.

## Build and hardware checks

1. Compile the **new** `MiniIPMIMatter/MiniIPMIMatter.ino` with the *same* ESP32-S3 board, Arduino-ESP32 core, flash size, Matter options and OTA partition scheme you used for your previous working build. Do not change partitions just to gain space without a separate migration/recovery plan.
2. Compare the reported program size with **1,996,353 bytes**. The compression saves 46,731 *resource* bytes; the linker-level saving must be measured in the actual board build.
3. Open `/`, `/settings`, and (if possible) the restricted `/setup` route in a real browser. Confirm normal styling, JS controls, authentication and no console errors. In browser developer tools, the HTML responses should have `Content-Encoding: gzip` and `Content-Length` equal to the compressed resource size.
4. Test login failures and the setup Wi-Fi restriction, config backup/import, CSV download, firmware OTA and Matter control after flashing.
5. Check available OTA capacity and perform a rollback/recovery rehearsal on a non-critical PC before a public v1.0 release.

### Tests executed here

- Existing 6 Node DOM/VM tests: passed.
- Existing 20 native C++ tests: passed.
- Additional gzip integrity/regeneration test: passed, all three pages round-trip byte-for-byte.
- Additional gzip HTTP helper C++ test: passed, verifies headers, MIME type and explicit binary length.
- Generated resource headers native C++ syntax check: passed.

**Not completed here:** Arduino-ESP32 toolchain build/link, measured firmware size, on-device HTTP gzip handling, OTA flashing or electrical hardware tests. These still need your local ESP32-S3 build and testing.

## Further size review

The three embedded HTML pages were the largest simple, low-risk optimisation opportunity visible in the source. The Matter/Wi-Fi/BLE frameworks make up much of the remaining sketch, and removing or swapping libraries could affect pairing, flash partitions or recovery. No framework changes, feature removals, debug-log stripping or partition changes have been made. For precise additional opportunities, inspect your compiled ELF/map file and its largest sections/functions before applying further edits.

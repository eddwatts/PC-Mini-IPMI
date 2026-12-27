# Configuration backup + power history (source-only preview)

Based on the modern settings + nine configurable status colours source.

## New settings UI

- **Configuration backup and restore**: downloads a versioned JSON containing all 14 GPIO/LED settings, nine colour palette IDs, and the PC/Matter name. Excludes Wi-Fi password, SSID, HTTP login name/password, Matter pairing keys, and any other secrets. The existing controller network and web credentials remain unchanged on import. Restore validates the entire payload, requires authentication and headers (`X-Mini-IPMI: 1`, `X-Confirm: YES`), holds maintenance to avoid a concurrent action, stores three versioned NVS records and reboots. Attempts to roll back partial writes on flash error; if rollback fails it warns that records require inspection. Inspect GPIO assignments before restoring on a different board.
- **Uptime and power history**: shows controller uptime, observed PC session uptime and the newest 12 events. Download CSV for the latest 64 persisted events plus a live CURRENT_STATUS row. Records persist across ordinary restart, use single-slot NVS key writes, and record only boot, accepted power/reset actions, Scarab transitions (rate-limited), and confirmed PC on/off transitions. No periodic NVS uptime writes. The current 32-event RAM dashboard log is unchanged.
- UTC timestamps use Wi-Fi SNTP when available (UTC). Events logged before a time sync in the current boot can be backfilled in the CSV/API; older offline boots have blank UTC but include boot number and seconds-since-boot. The PC session measurement starts when the controller observes the PC as running, not necessarily at Windows boot, and resets when the controller reboots.
- PC_OFF requires a stable PLED-off and stale Scarab condition for at least 7 seconds, to avoid recording flashing standby PLED as an actual shutdown. PC_ON requires 1.2 seconds of confirmed PLED on or fresh Scarab telemetry. This event decision does NOT change the actual power-control policy or LED brightness behaviour.

## New authenticated endpoints

- `GET /api/config/export` — download `pc-mini-ipmi-config.json` (v1, non-secret settings only)
- `POST /api/config/import` — URL-encoded form with format/version, name, 14 pins, 9 colour choices; headers and confirmation required; reboot on success
- `GET /api/power-history` — live uptime and last 64 persisted events in JSON
- `GET /api/power-history.csv` — CSV attachment, including live status row

## Tests and constraints

C++ host tests exercise full import/export handlers (auth, duplicates, validation, busy lock, NVS rollback, credential retention), the persistent 64-record log, the history HTTP endpoint, PC session logic and CSV output. JavaScript/VM tests exercise the backup file/version validation and web controls. Run `tests/*` as described in the existing project. All existing component tests retained.

**Not compiled for ESP32-S3, not flashed, and not tested against actual NVS space/clock/hardware.** This source remains an Arduino `.ino` project using Arduino-ESP32 3.3.12 with Matter, not a native ESP-IDF project for `idf.py build`. The original validated v0.3.6 binary is unchanged. Since that binary used ~94% of its 4 MB partition slot, compile and check the new application size before attempting an OTA update; OTA requires the image to fit the existing 2 MB app partition.

Before a public release: verify flash free space and NVS capacity on the intended S3 board, GPIO safety on each variant, password/setup security, flash wear during repeated Scarab failures, watchdog/network recovery, long-run stability and USB/OTA recovery. Decide on licence, documentation, default-safe outputs, and formal board pinouts.

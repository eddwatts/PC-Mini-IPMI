# NVS-safe power history — v0.3.7-rc2 (source-only)

## Why this update is needed

On a real ESP32-S3-Zero, NVS reported 502 used / 128 free entries and the
password-reset write failed; Matter later failed to initialise its transport
(`5001105`) and the board rebooted. Removing the old event history recovered
160 NVS entries (342 used / 288 free), after which the password reset,
Scarab telemetry and Alexa/Matter worked again. This strongly implicates
NVS storage pressure, although a definite root cause of the CHIP crash was
not independently decoded.

## Changes

- The **64-event capacity stays the same**. Events are packed into eight
  `ipmi-history/h00..h07` NVS blobs, with eight 32-byte entries per blob.
  The previous scheme used 64 separate, 64-byte `e00..e63` blobs.
- Built-in detail strings are stored as compact IDs and restored in full
  for dashboard/CSV use. Unknown or custom detail strings are truncated to
  the first **9 characters** in persistent history; the live RAM event log
  and status messages are unchanged.
- When booting on a previous history format, each group is written to the new
  format **and read back/validated before** its eight legacy keys are deleted.
  Migration may take several NVS writes. An interruption mid-migration leaves
  old keys usable for groups that were not fully migrated. Do not downgrade
  to firmware that only understands the old format after migration.
- The new format stores a versioned header, FNV-1a checksum and validates
  record slot/kind/terminator. No Wi-Fi, Matter, pin, credential, or colour
  namespaces are cleared or modified during history migration.
- Each routine history write checks NVS free-entry statistics first, requiring
  **at least 192 free entries before writing**. After the worst-case write,
  at least approximately 176 entries remain. If the budget check or write
  fails, persistent history is disabled **for the remainder of that boot**,
  and the page reports it. Networking, control and password recovery are
  not deliberately blocked.
- A new read-only USB serial command `NVS?` at 115200 baud prints:
  `NVS_STATS: used=... free=... total=... namespaces=...`.
- The history settings-page status copy was updated and its gzip header
  rebuilt with `python3 tools/embed_web_gzip.py`. All other compressed pages
  are unchanged.

## Upgrade procedure

1. Keep the full-flash backup made during recovery in a secure location.
2. Compile and upload **without Erase All Flash**, using the same 4 MB
   `PartitionScheme=no_fs` configuration as before.
3. After boot, inspect `NVS?` from Arduino Serial Monitor (close Scarab
   first). Then close Serial Monitor before opening Scarab.
4. Verify `/api/power-history` and Settings -> Uptime & power history, then
   verify Scarab and Alexa. Retain the previous known-working firmware binary.
5. To verify migration on a device that still has old history, check that
   events survive a second reboot. This user's history was already cleared,
   so migration of full real-world history cannot be hardware-tested on it.

## Validation and limits

Native C++ and JavaScript regressions, NVS-budget, checksum, 64-record upgrade,
restart and rollover tests pass. The gzip generator check passes. **This
revision has not been compiled against the ESP32 3.3.12 Arduino/Matter
libraries, nor tested on the physical board.** If the sketch exceeds the
2,031,616-byte application partition, or hardware testing reveals an issue,
retain your current working firmware and report the build/serial output.

The reserve reduces history-induced NVS exhaustion; it is not a guarantee that
other components cannot exhaust NVS or that Matter cannot fail for unrelated
reasons. Matter commissioning data is not inspected or altered by this patch.

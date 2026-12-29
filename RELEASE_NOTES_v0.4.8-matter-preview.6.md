# PC Mini IPMI — v0.4.8-matter-preview.6 (USB-only firmware)

This source retains preview.5 memory diagnostics, PSRAM-preferred history and JSON buffers, the internal-memory fallback, Matter pairing QR and lifecycle fixes. The application update server and Arduino Update dependency are removed. The authenticated dashboard links to the external GitHub Pages USB flasher, choosing PSRAM/no-PSRAM based on detected memory. Merely opening the flasher does not restart the ESP32 or pass credentials.

## Flash map (4 MiB)

| Partition | Address | Size |
| --- | ---: | ---: |
| Bootloader / partition table | 0x000000 / 0x008000 | reserved |
| Power history | 0x009000 | 20 KiB (unchanged) |
| Reserved / former OTA selector | 0x00E000 | 8 KiB |
| Factory application | 0x010000 | 3,968 KiB / 4,063,232 bytes |
| Main NVS | 0x3F0000 | 64 KiB (unchanged) |

The factory application grows from 1,984 KiB to 3,968 KiB. No OTA or automatic rollback remains. A failed upload can leave the board unbootable until USB recovery.

## Compile in PowerShell

Use Arduino-ESP32 3.3.12 and the same Matter libraries as preview.5. Open the extracted repository root. The custom sketch CSV overrides the menu layout. The explicit upload maximum prevents the board menu from reporting the old app limit.

```powershell
$build = "$env:TEMP\pc-mini-ipmi-preview6-psram"
arduino-cli compile --fqbn "esp32:esp32:esp32s3:CDCOnBoot=cdc,USBMode=hwcdc,FlashSize=4M,FlashMode=dio,PartitionScheme=huge_app,PSRAM=enabled" --build-property upload.maximum_size=4063232 --build-path "$build" .\firmware\MiniIPMIMatter
```

For a 4 MB board without PSRAM, change the build path and use `PSRAM=disabled`. `PSRAM=enabled` selects QSPI on the ESP32-S3 Dev Module; use the correct option for the physical board. Inspect the output for compilation success. Do not publish incomplete files or a binary from the wrong variant. The staging utility checks the actual app image, version, table and merged binary.

## One-time conversion (preview.4/.5 only)

Make the PC safe, disconnect the controller's PC-control wiring where practical and close the sensor service and serial monitor. Flashing interrupts power-control, Matter and thermal monitoring. Keep USB connected. Never full-flash a configured board just to update.

- Existing custom 4 MB preview.4/.5 dual-OTA devices: use the companion web flasher **Migrate Mini IPMI** operation. It checks the exact on-device partition table, chip, flash size and security flags, reads and checks both data partitions, downloads a private JSON backup, asks for confirmation, then writes/verifies app first, table last. It re-reads both data regions before reboot. Web Serial implementation requires physical-device validation; CLI below is the conservative fallback.
- Existing earlier stock `no_fs` boards: this migration deliberately refuses the old NVS location. Use the historical preview.4 migration with **preview.4/.5 binaries**, or do a clean install and set up again.
- Already migrated preview.6 boards: choose **Update** only. Fresh boards: **Full flash**, which clears data.

For the Windows CLI fallback with esptool 5.3.1:

```powershell
py .\firmware\tools\migrate_single_app.py --port COM11 --build-dir "$build" --apply
```

Omit `--apply` for a read-only trial. The script verifies the chip/MAC, unencrypted security state, 4 MB flash and exact predecessor table. It reads only the table, history and NVS twice (each region no more than 64 KiB), archives privately under LOCALAPPDATA, and checks the backups again after verified writes. The script never requests chip erase. Type MIGRATE only after verifying safety and the private folder. RESET manually after success. No full firmware rollback file is created.

The backup contains Wi-Fi, web password, Matter secrets, and private history. Do not upload it to GitHub, share it or store it in the source tree.

## Web flasher publication

Extract the accompanying web flasher overlay into your local ESP32-Web-Flasher repository. It retains existing Stats Display and EmojiPad catalog entries and paths. No prebuilt binaries are included. Stage each *successfully compiled* board variant:

```powershell
py .\firmware\tools\stage_ipmi_single.py --build-dir "$build" --site-dir "C:\path\to\ESP32-Web-Flasher" --board s3-4m-psram2
```

For non-PSRAM, compile separately then stage with `--board s3-4m`. It creates per-board full, migration and update manifests with hashes and local image files; it refuses missing, inconsistent or incomplete builds and existing destination folders. Test on a spare board before publishing. Other project binaries remain unchanged. Only commit these verified public firmware files, never backup data.

## If interrupted

Keep the ESP32 disconnected from PC control wiring. If the USB flasher did not finish, enter bootloader manually (hold BOOT, tap RESET). Determine whether the original dual or new single table exists; retry the corresponding exact-layout operation. If the table itself is damaged, the ordinary safe updater will refuse. For recovery of this **known same board only**, use the exact preview.6 app and matching partitions binary with esptool, writing app first and table last, never erase flash. Confirm the original data partitions remain located at 0x9000 and 0x3F0000 before manual recovery. Do not write the full merged image or raw backups blindly. For a board with an intact single layout, use normal USB Update.

After reboot, check `WIFI?`, `MEM?`, and `NVS?` in serial; confirm the app capacity shows 4,063,232 bytes, expected PSRAM, existing 64 KiB NVS/power history, Wi-Fi, login and Matter fabric confirmed. Test all six Alexa devices, dashboard and history. A new boot history entry and ordinary NVS updates on startup are expected.

Host tests are not a substitute for an actual Arduino compile and hardware flash. This is source only; no device has been written or live GitHub Pages deployment performed.

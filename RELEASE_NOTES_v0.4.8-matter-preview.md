# PC Mini IPMI v0.4.8-matter-preview — source candidate

Based on v0.4.7-webfix-preview. The ESP32-S3 Zero has 4 MB flash and no
PSRAM; measured free heap in the prior unpaired build fell from 16,148 B
before a dashboard request to 3,988 B afterwards (minimum 1,752 B). This
revision avoids running the unrequested commissioning stack alongside HTTP.

## User experience

1. After a normal firmware update (same partitions, no whole-flash erase),
   an installation without a valid new Matter preference defaults OFF.
   Existing Wi-Fi, web credentials, GPIO, LEDs, locks, history and Matter
   fabric data are retained.
2. Under Dashboard → **Matter integration** (also linked from Settings),
   click **Prepare pairing code**. The browser shows a unique 11-digit code
   without starting Matter. Write it down or leave the page open.
3. **Wi-Fi only** is the default. Select **Bluetooth-assisted** only if the
   phone/hub cannot add an already-networked device. Start pairing within
   five minutes of preparing the code. Confirm the restart.
4. For that one boot, HTTP routes and listener are not started. Wi-Fi,
   USB telemetry and normal physical safety logic continue to run in the
   main loop. The five-minute deadline is measured from boot, including
   waiting for usable Wi-Fi IPv6. Remote Matter power commands remain
   blocked until a verified normal paired startup.
5. In the controller app use the displayed manual Matter pairing code.
   Wi-Fi-only uses local IPv6 and DNS-SD, so the ESP32 and phone/hub must be on
   the same usable LAN. No QR image or third-party QR service is required.
6. After the SDK's commissioning-complete event (or detection of an already
   committed fabric), save the enabled preference and reboot. A normal
   paired boot disables CHIPoBLE, waits for BLE memory release if reported
   (bounded to five seconds after stack start), and opens HTTP.
7. Timeout, failed stack/credential verification, or physical reset during
   the pairing boot returns to web-only operation. The timeout closes the
   commissioning window; if a thermal/power action is in progress, restart is
   deferred until safe rather than interrupting an output pulse or emergency
   cutoff. The pairing request has already been consumed before startup.
8. **Disable Matter (keep pairing)** stops the stack after restart without
   erasing the saved fabric. Starting pairing later restores committed
   fabrics automatically. **Remove all Matter pairings** is separately
   confirmed and clears the enable preference before the SDK reset; if
   Matter is currently disabled, restore it before removing fabrics.
9. **MATTER?** over USB reports the active pairing code/remaining time.
   **MATTER OFF** or **MATTER CANCEL** cancels/disables and restarts when
   safe. **WIFI?** shows mode, web state and free/minimum/largest heap.
   Never share a pairing code, HTTP Authorization header or password.

## Implementation

- Arduino-ESP32 **3.3.12** verified source interfaces: `Matter.selectNetwork(
  MATTER_NETWORK_WIFI, true)`, `setSetupPasscode`, `setSetupDiscriminator`,
  `waitForNetwork(0)`, `onEvent`, `onBLEMemoryReleased`, live
  `getManualPairingCode`. In this version the latter is only valid *after*
  `Matter.begin()`, so a small standard short-code encoder (including
  Verhoeff check digit) generates the preview. The stack's live code must
  equal the preview before the startup is accepted. The fixed factory test
  PIN is not used for generated credentials.
- A versioned single record in `ipmi-matter` holds the boot preference or
  one-shot PIN/discriminator. Preparing is RAM-only; a confirmed start
  persists the one-shot request. The boot clears it atomically before Matter
  starts. If that clear fails, do not start Matter. No record or invalid
  record means disabled; older installations need an explicit opt-in.
- Completion is confirmed through the SDK event or the CHIP-task probe for
  a committed fabric with the fail-safe disarmed, not merely a provisional
  fabric table entry. Loss of the last fabric disables and restarts.
- The existing compile-time `ENABLE_MATTER = true` now means **feature
  available**, not **automatically start**. Setting it false still removes
  access to Matter. Remote power flags are unchanged.
- A fresh Wi-Fi login is required before either transport is offered; older
  custom BLE-only Wi-Fi provisioning is deliberately no longer the default.
- On a web-only boot, the core's verified `btMemRelease(BT_MODE_BLE)`
  API attempts to return unused controller/host BLE memory until reboot.
  A separate pairing reboot can still use BLE. The serial log records
  whether release succeeded and the heap before/after.
- The web-fix's paced 512-byte nonblocking gzip transport is retained. The
  dashboard gains free heap and largest-block readings, private prepare/start
  endpoints and disable. Browser polling preserves the code while HTTP is
  intentionally unavailable; no external assets or QR service.
- Neither the PCB, partition scheme, existing NVS formats, thermal policy,
  default output enable flags nor endpoint topology has changed.

## Build / bench test

Use the same pinned Arduino-ESP32 core and the 4 MB no_fs two-slot layout.
From the firmware directory in Windows PowerShell:

```powershell
$fqbn = "esp32:esp32:esp32s3:CDCOnBoot=cdc,USBMode=hwcdc,FlashSize=4M,FlashMode=dio,PartitionScheme=no_fs"
$build = Join-Path $env:TEMP "PC-Mini-IPMI-MatterPreview"
arduino-cli compile --fqbn $fqbn --warnings all --output-dir $build MiniIPMIMatter
# After a successful compile, close Serial Monitor and use actual COM port:
arduino-cli upload -p COM5 --fqbn $fqbn --input-dir $build MiniIPMIMatter
```

- Keep the motherboard/PSU control wiring disconnected until bench-tested.
- First verify the existing Wi-Fi and web UI are normal with Matter OFF. Send
  WIFI?; compare heap and largest block against the previous 16,148/7,668 B
  baseline. Check that dashboard/settings transfers complete with ping intact.
- Prepare a code, wait for expiry, verify starting with an expired code fails.
  Prepare again and start Wi-Fi-only; verify HTTP port 80 is closed and USB
  still reports telemetry. Confirm Wi-Fi-only discovery and correct code.
- Test physical reset mid-pairing and full five-minute timeout separately;
  both should restore HTTP with Matter OFF. Test the Bluetooth-assisted
  fallback if the controller app requires it.
- Successfully pair and confirm that restarting restores the web dashboard
  and the six endpoints. Check actual heap after paired restart; performance
  has not been measured on this target. Verify Disable (retains fabric),
  re-enable/restore, and Remove pairings are distinct.
- Verify firmware size against the selected app partition and exercise
  repeat refreshes/OTA before making the Mini IPMI web-flasher binary public.

## Validation / limits

All 37 native C++ tests, all eight JavaScript browser tests, and the
portable Python asset/boot checks pass. Tests cover manual-code encoding/check digit, expiry, NVS one-shot
consumption, auth/confirmation, five-minute timeout and safety deferral,
paired boot, disabled state and reset/disable recovery, plus JS UI behavior
and gzip asset integrity. The exact pinned Arduino API and official
on-network example were inspected. An attempted Arduino CLI toolchain
installation was blocked by network DNS restrictions on package-index
downloads; a full ESP32 compile/link, image size and actual pairing with
Alexa/Google Home/Apple Home are not verified here. No binary is included.

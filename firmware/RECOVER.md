> **Current preview.7 — PCB presets and live hardware diagnostics:** Rev M/N defaults on new installations only; existing GPIO assignments, Wi-Fi, Matter and history retained. The single-app USB update layout is unchanged. [Build, update and hardware test instructions](../RELEASE_NOTES_v0.4.8-matter-preview.7.md).

# Recover the existing v0.3.1 board — update to v0.3.6

The reported post-setup reboot loop:

```
Failed to configure netif ... duplicate key
assert failed: esp_netif_create_default_wifi_sta
```

is consistent with v0.3.1 starting Matter before Arduino Wi-Fi. v0.3.2 creates
Arduino's station interface first, so Matter can use the existing interface.
The corrected build passes compile/link and a startup-order regression check;
the user confirmed the v0.3.2 recovery boots and works. v0.3.3 retains that fix.
For a working dashboard, use UPDATE.md rather than this app0 USB recovery procedure.

## Preserve the Wi-Fi/login settings you just saved

These steps are for the **original full-flash v0.3.1 installation**, using this
package's unchanged No FS / two-OTA-slot layout and booting app0. They write only
that application's flash range. **Do not erase all flash, and do not use the
full `-usb.bin` image for this recovery.**

1. Extract the ZIP and open a terminal in its **pc-mini-ipmi** folder.
2. Close Scarab, Serial Monitor and any other program using the COM port.
3. Hold the board's **BOOT** button, tap **RESET**, then release BOOT. This enters
   the ROM bootloader so the crashing application cannot interrupt the update.
4. Find the bootloader's COM port in Device Manager. It can differ from the running
   application port. Replace COM5 below with that actual port.
5. Install esptool if needed, then flash the **application-only** file:

```powershell
py -m pip install esptool==5.3.1
py -m esptool --chip esp32s3 --port COM5 --baud 460800 write-flash 0x10000 firmware/pc-ipmi-s3-zero-v0.3.6-app.bin
```

6. Wait for the data verification to finish. Tap RESET if it remains in bootloader
   mode. If transfer fails, repeat in bootloader mode with `--baud 115200`.
7. Open Serial Monitor on the running application port at **115200**, newline
   termination. Send **WIFI?**. Expected: version **0.3.6**, station ready **yes**,
   web login configured **yes**, and eventually your home-network IP. A brief
   connection wait is normal; another duplicate-interface assertion is not.
8. Reconnect your phone to your home Wi-Fi and open `http://BOARD-IP/`. Use the
   dashboard login chosen during setup. Allow browser local-network access if
   prompted. Close Serial Monitor and restart Scarab to inspect the readings.

The saved Wi-Fi/login, GPIO settings, setup key and Matter NVS are retained because
this command does not write the NVS, partition table or OTA metadata regions.
If Wi-Fi details need changing, send SETUP, wait for restart, then send SETUP?;
recovery setup requires the existing dashboard login.

The same `-app.bin` is suitable for future browser OTA with this flash layout.
A device already updated into **app1** cannot be recovered by blindly writing
app0 at 0x10000: its active partition must be checked first. Different firmware
layouts likewise require their own partition offsets. These instructions match
the initial v0.3.1 board described in this chat.

Power/reset outputs remain disabled. No motherboard wiring changes are required.

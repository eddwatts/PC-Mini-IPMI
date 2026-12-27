> **New in v0.4.1:** GPU connector protection has a master Off/On setting and each thermistor input offers Disabled / 100K B3950 / 104GT-2 B4267. Disabled probes do not report errors; configured but absent probes do. Automatic shutdown is not enabled by default. See RELEASE-NOTES-THERMAL-ENABLE.md.

> **Thermistor option (v0.4.0 test):** Under Settings → GPU power connector protection, choose **B3950** or **104GT-2 / B4267** separately for sensors A and B. Verify the fitted sensor type manually; presence detection does not identify the thermistor curve. See RELEASE-NOTES-THERMISTOR-TYPES.md. This source package does not include a precompiled binary.

**v0.3.8-ntc-test:** Optional GPU connector temperature sensors have been added. Fit external 100k pull-up resistors on BOTH ADC inputs for reliable automatic presence detection. Do not enable auto-shutdown until the optocouplers and PLED are independently tested. See RELEASE-NOTES-DUAL-NTC.md.

> **After flashing v0.3.7-rc2:** Send `NVS?` over USB serial at 115200 baud to inspect free NVS entries. Power history now protects a free-space reserve. See [RELEASE-NOTES-NVS-HISTORY.md](RELEASE-NOTES-NVS-HISTORY.md).

> **Dashboard password recovery:** If you are locked out, see [PASSWORD-RECOVERY.md](PASSWORD-RECOVERY.md). The USB serial reset replaces only the dashboard password; Wi-Fi, GPIO, Matter fabrics and history are preserved.

# PC Mini IPMI v0.3.6 — S3 Zero first flash

**Already running v0.3.2–v0.3.5? Use UPDATE.md for the dashboard update.**

**Already flashed v0.3.1 and stuck in a reboot loop after setup? Read RECOVER.md
first to update without resetting your saved settings.**

This package targets the **Waveshare ESP32-S3 Zero**, including the original
4 MB flash model. GPIO21 is its onboard WS2812 data pin. The binary uses DIO 80 MHz,
4 MB flash, two OTA application slots, native USB CDC and no required PSRAM.
Do not flash it onto the Pico, C6, or a non-S3 ESP32.

## 1. Flash the new board

Close Scarab and Serial Monitor. Use a USB **data** cable. Hold BOOT while connecting
the board, then release BOOT; alternatively hold BOOT and tap RESET. Find its COM
port in Windows Device Manager. Leave motherboard power/reset wiring disconnected.

The two files serve different purposes:

| File in firmware/ | Use |
| --- | --- |
| pc-ipmi-s3-zero-v0.3.6-usb.bin | Full initial flash, offset **0x0** |
| pc-ipmi-s3-zero-v0.3.6-app.bin | Application-only recovery (see RECOVER.md) or later browser OTA |

The full USB image writes the first 4 MB including blank configuration regions.
**It resets stored credentials, GPIO settings and Matter pairing on an already
configured board.** Use it for initial setup of the new board; use the OTA file
for routine updates when retaining setup/pairing. No separate erase command is
needed for the new board.

On Windows with Python installed, open a terminal in the extracted pc-mini-ipmi
folder and run:

```powershell
py -m pip install esptool==5.3.1
py -m esptool --chip esp32s3 --port COM5 --baud 460800 write-flash 0x0 firmware/pc-ipmi-s3-zero-v0.3.6-usb.bin
```

Replace COM5 with your board's actual port. If transfer fails, try `--baud 115200`.
On Linux/macOS use `python3` in place of `py` and the actual USB serial device path.
Wait for verification to finish, then tap RESET if it stays in bootloader mode.

## 2. Enter Wi-Fi and dashboard login

1. Open Serial Monitor on the controller's running USB port at **115200**, with
   **newline** termination. Its port can differ from the bootloader COM port.
2. Send **SETUP?**. Copy the printed setup Wi-Fi name, password and URL.
3. Connect your phone/PC to that protected Wi-Fi. Accept staying connected without
   internet. Open the printed URL, normally `http://192.168.4.1/setup`.
4. Choose the **PC / Matter device name** (for example Edd Gaming PC), enter your
   **2.4 GHz** Wi-Fi name/password and choose a dashboard login and
   password of at least **12 characters**. Click **Save & restart**.
5. Reconnect your phone/PC to your home Wi-Fi. Send **WIFI?** over USB to see the
   controller's new IP, or find it in the router. Open `http://BOARD-IP/` and log in.
6. Close Serial Monitor, reopen Scarab and check telemetry.

If it cannot join your Wi-Fi, close Scarab and send **SETUP** over USB. It restarts
into setup again; reopen Serial Monitor and send SETUP?. The page requires your
existing dashboard login for this recovery. Matter pairing is paused during setup.

## 3. GPIO and status light

Use **Hardware & controller → Configure PC name, GPIO pins & onboard RGB LED** (`/settings`).
Default power/reset/PLED/HDD pins are **4 / 5 / 6 / 7**; onboard RGB is **21**, **GRB**,
brightness **16**. Saving GPIO changes restarts the controller; settings persist.

The status legend is in UPDATE.md. The onboard LED and new Matter PC Status
light share one logical colour. Only the onboard LED blinks; Matter reports a
steady colour. Brightness 0 or feedback disabled turns off the onboard LED only.

For an optional case NeoPixel, enable its separate output in `/settings`; default
GPIO8, brightness16, GRB, disabled. Read EXTERNAL-LED-WIRING.md before connecting.

## 4. Matter and optocouplers

After network setup, use the dashboard **Matter pairing** button, or close Scarab
and send **MATTER?** over USB. Pair with your Matter-capable Echo/Alexa app. Power,
reset, force off, CPU/GPU temperature and PC Status RGB endpoints are included.
The first five endpoints worked in Alexa on v0.3.2; test the new light after updating.

**This binary keeps power/reset outputs disabled.** PLED/HDD sensing is enabled;
complete the protected optocoupler wiring and bench tests before enabling outputs
in a later custom source build. See README.md for wiring and the two control flags.

Build and software tests passed. The user confirmed USB telemetry, Wi-Fi/dashboard,
Matter pairing and the onboard LED on v0.3.2. The new endpoint, browser OTA, standby
power and physical GPIO timing remain to be tested.

References: [Waveshare Zero documentation](https://docs.waveshare.com/ESP32-S3-Zero),
[Espressif esptool installation](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/installation.html),
[Espressif flash commands](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/esptool/basic-commands.html).

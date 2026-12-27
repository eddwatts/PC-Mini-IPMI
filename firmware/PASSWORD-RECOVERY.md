# Recover a forgotten dashboard password over USB (no flash erase)

This recovery feature is part of the PC Mini IPMI firmware source in this release. **Older installed firmware does not contain it.** If you are already locked out, first compile and upload this revision over USB, using the SAME ESP32-S3 board/flash/partition settings you used before. **Do not select Erase All Flash, change partition schemes, or use a first-install merged image.** Normal application upload preserves NVS, so the saved Wi-Fi, Matter credentials, and GPIO settings should remain. Keep a backup of the existing flash if unsure about your upload process.

1. Power the ESP32 and connect its native USB port to a computer. Windows needs to be running for Scarab to close and a serial monitor to connect; alternatively use a separate computer.
2. Exit Scarab completely (also stop any service or background process using the COM port).
3. Open Arduino IDE Serial Monitor, PuTTY or another serial terminal on the ESP32's application COM port, **115200 baud**, and set line ending to **Newline** (or Both NL & CR).
4. Send `PASSWORD?` to see a reminder of the commands.
5. Send `PASSWORD RESET`. The ESP32 returns a one-time `PASSWORD CONFIRM XXXXXXXX` command.
6. Send the exact `PASSWORD CONFIRM XXXXXXXX` within 60 seconds. It is valid **once**, and a wrong confirmation cancels it.
7. The ESP32 responds with `PASSWORD_RESET_OK`, your current username and a **new 20-character temporary password**. Save it immediately in your password manager. The old password is not printed or recoverable through this feature.
8. Close the serial monitor, restart Scarab, and sign into your existing dashboard using the new password. No factory reset or Matter re-pairing is required.

If you change your mind, send `PASSWORD CANCEL`. If a request expires, send `PASSWORD RESET` to start again. If storage is corrupt or unavailable, the command returns an error and won't deliberately wipe your data. The password reset does **not** put the device into Wi-Fi setup mode or reboot it.

## Scope and security

- Only the dashboard password in the saved `ipmi-network/settings` NVS record changes; **Wi-Fi SSID/password, dashboard username, device name, GPIO and LED settings, Matter fabrics and power history remain unchanged**. The legacy network record layout is accepted and migrated to the named record format if necessary.
- The temporary password appears **once, in clear text, over USB serial**. Don't share terminal logs or screenshots containing it. There is no remote HTTP password-recovery endpoint.
- **USB access is not a security boundary against malware on a PC.** Software with permission to open the ESP32's COM port can issue these commands. The confirmation is intended to stop accidents, not defeat a hostile local process. If a public release needs an additional physical-presence guarantee, require holding the board's BOOT button to authorise a reset.
- A password reset does not erase user settings, rotate Matter keys, or reset the device. It also does not recover or display the original password.

## If this is the first time installing the recovery feature

With your current flash layout (ESP32-S3-Zero 4 MB, `PartitionScheme=no_fs`, Arduino-ESP32 3.3.12), use the sketch's normal USB **Upload** from Arduino IDE, with erase-all disabled and the same board options as the previous successful upload. Existing NVS is preserved by an ordinary application upload, provided no erase or partition-layout change is performed. Note that an image flashed to a different OTA partition manually needs the correct partition offset; don't blindly write `0x10000` on a device running the other OTA slot.

Check `WIFI?` afterwards. This source reports firmware version `0.3.7-rc1`; verify the existing device name/IP and Matter pairing remain intact. Then proceed with the serial commands above.

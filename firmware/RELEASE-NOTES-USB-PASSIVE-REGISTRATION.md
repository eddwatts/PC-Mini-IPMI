# Mini IPMI USB connection: passive discovery and registry registration

- Still uses the ESP32-S3's **hardware USB Serial/JTAG** controller (`303A:1001`). No HID, TinyUSB or USB descriptor changes.
- When the USB CDC host opens the port (DTR asserted), the ESP32 sends `MINI_IPMI_HELLO|PROTO:1|ID:<12 hex>|V:<firmware>|N:<name>` at approximately one-second intervals, stopping on valid incoming CPU telemetry.
- Old `MINI_IPMI?` and `WHO_ARE_YOU?` commands are retained for compatibility with existing troubleshooting tools and Scarab, but the **new service does not send them during discovery**.
- On first service launch, the Windows worker only tries USB `303A:1001` candidates with resolvable physical hardware serials and **does not write anything to them** before receiving a valid HELLO.
- A successful HELLO leads to the USB hardware serial being saved under `HKLM\SOFTWARE\EmojiPadSensorService\MiniIPMI` (`UsbSerialNumber`). Subsequent starts and reconnects select that physical chip exclusively, independent of the COM number.
- To attach a replacement device, clear that registry value while the service is stopped. It will not silently enrol a second device when the registered board is unavailable.
- A Windows service running as LocalSystem can save the registration; an interactive run needs admin permission. If registration fails, telemetry will not start.
- No changes to Matter, NVS, protection, or compressed web assets. Existing `.ino` boot upload options unchanged.

*Not yet tested on hardware. Compile both the Arduino firmware and .NET worker locally, and verify DTR/HELLO timing and parent USB serial discovery.*

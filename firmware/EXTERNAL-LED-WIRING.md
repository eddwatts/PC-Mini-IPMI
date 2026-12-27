# Optional RGB case status LED

This output can drive a single RGB WS2812B/NeoPixel in place of the case's ordinary
power LED. The firmware is ready; a physical pixel/wiring test is still required.
A standard two-wire case LED cannot receive this data signal.

## Connections

Keep the motherboard's **PLED → resistor → optocoupler** sensing circuit connected
to the ESP32 as before. Remove the original case LED from that PLED header.
The new RGB pixel is powered separately from the controller's suitable 5 V supply.
Do not connect its VDD or DIN to the motherboard PLED+/PLED− pins.

| Connection | Destination |
| --- | --- |
| Controller's documented USB/VBUS 5 V supply | Pixel VDD / 5 V and level-shifter VCC |
| ESP32 GND | Pixel GND and level-shifter GND |
| Selected ESP32 data GPIO (default GPIO8) | 74AHCT125 input A |
| 74AHCT125 output Y | 330 Ω series resistor, then pixel DIN |
| 74AHCT125 channel /OE | GND to enable that buffer |
| Pixel DOUT, if present | Leave unconnected for one pixel |

Check the exact buffer package/pinout; the table gives signal names, not IC pin
numbers. Use an appropriate 3.3-to-5 V logic buffer such as 74AHCT125 for a 5 V
pixel. Avoid relying on the ESP32's 3.3 V output meeting an unspecified 5 V LED's
input threshold. If your module already includes compatible input level shifting,
follow its manufacturer's wiring instead.

Place the 330 Ω resistor near DIN. Give the LED/buffer local supply decoupling
according to their datasheets; Adafruit also recommends a supply reservoir
capacitor of 500–1000 µF for NeoPixel installations, with correct polarity and a
voltage rating above the supply. Connect common ground before applying power/data
and keep the short case data run close to its ground wire.

Use the same supply arrangement that keeps the controller powered when the PC is
off, if standby feedback is wanted. A switched USB rail turns off both devices;
PC USB standby availability depends on its motherboard/BIOS configuration.
Verify the board exposes the chosen GPIO and documented 5 V supply before wiring.
This is one pixel, not a strip power output from an ESP32 GPIO.

## Configure in firmware

1. Open `/settings` -> **Power / status LEDs**.
2. Select the onboard data GPIO and the optional external case LED GPIO (default GPIO8), with GRB/RGB ordering for each.
3. Set the **shared PC-on brightness** and **shared PC-off brightness** (0–64). Defaults are 16 and 2.
4. Save and restart. GPIO outputs run without enable switches, even if no external LED is attached.
5. Once the motherboard wiring is complete, confirm both LEDs follow the same status colour and blink patterns, and both dim when PLED is confirmed off with stale Scarab telemetry.
6. If a specific pixel has red and green reversed, change only its colour ordering.

The new case light shows controller status, including standby/setup/pairing; it
does not simply duplicate the motherboard's power-LED electrical signal. Colours
never trigger PC power/reset actions. Only one 24-bit RGB pixel is addressed;
RGBW and analogue LEDs require a different driver.

Primary hardware guidance:
- https://learn.adafruit.com/adafruit-neopixel-uberguide/powering-neopixels
- https://learn.adafruit.com/neopixel-levelshifter

## Shared onboard and external brightness

The onboard WS2812 and the external case NeoPixel use the same two 0–64 settings:
**PC on** (default 16) and **PC off** (default 2). The onboard and external pins and
colour ordering remain independent; LED enable/disable flags from old NVS records
are ignored. Both data outputs are driven even if a pixel is not installed. A
brightness of 0 sends an off frame to both pixels.

PC-off brightness requires a stable motherboard PLED OFF reading and stale
Scarab telemetry. Fresh telemetry overrides a PLED-off reading; PLED on,
blinking, transitioning, or unknown also selects PC-on brightness. A Matter
Identify effect temporarily uses the PC-on setting on both LEDs, then restores
the normal state. Existing status colours and blink patterns remain unchanged.

On upgrading the firmware, the previous external on/off brightness pair is
used for both LEDs; there is no settings erase. With PLED sensing not yet
wired, brightness will generally stay at the PC-on level.

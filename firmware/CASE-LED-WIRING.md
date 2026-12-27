# Two-wire motherboard power LED mirroring and GPU FAULT Morse

This feature adds **one optional, independently driven, ordinary single-colour case power LED**. It is in addition to the onboard RGB LED and the optional external RGB WS2812. It works with the existing optocoupler sensing of motherboard **PLED** and does **not** need a second input circuit.

- Normal: mirror the *raw PLED optical input* on/off, including motherboard sleep blink.
- Once the GPU thermal shutdown latch is set **and PLED confirms the PC is off**: flash `GPU FAULT` Morse in sync with the RGB LEDs. The case LED can only flash in its own physical colour; a blue or white LED cannot be changed to red by firmware.
- GPIO default is **unassigned (0)** so upgrading won't unexpectedly drive a connected GPIO. The user may assign **GPIO9** in Settings > Power / status LEDs if free. This GPIO is checked against NTC ADC, power/reset, PLED/HDD and RGB GPIO assignments.
- The new case LED output is *active HIGH* and should operate a transistor driver. It does not electrically reproduce motherboard PLED voltage. The MCU must remain powered during PC-off standby to show fault Morse.

## Safe example NPN driver (verify your components and LED polarity)

```
ESP32 3V3 -- [680 ohm to 1k current limiting resistor] -- case LED anode (+)
case LED cathode (-) -- NPN collector (2N2222 / suitable equivalent)
NPN emitter -- ESP32 GND
ESP32 GPIO9 -- [4.7k resistor] -- NPN base
NPN base -- [100k pull-down] -- ESP32 GND
```

**Do not connect the original case LED to motherboard PLED at the same time.** Keep the motherboard PLED input connected only through the existing properly current-limited, isolated optocoupler. Do not join motherboard PLED to GPIO9 or the ESP32 3.3 V supply. Confirm case LED forward voltage/current, brightness, transistor pinout, current-limiting resistor and GPIO availability before wiring. Other LED arrangements require other drivers.

The 680-1000 ohm example targets a modest current for typical ~2 V red indicator LEDs from 3.3 V. White/blue indicator LEDs with forward voltage close to 3.3 V may be dim or not illuminate reliably using 3.3 V; use a correctly rated suitable supply and driver if necessary. Always include current limiting. A driver fault can affect the indication but **must never** be relied on as primary GPU thermal safety protection.

## Software testing

1. Flash v0.3.9-case-pled-test without full erase, retaining the no_fs OTA partition layout.
2. In Settings > Power / status LEDs choose `Case power LED output GPIO` = GPIO9 (only if GPIO9 is available and wired to the *driver*, not directly to PLED). Unwired boards leave `Not connected`.
3. With a test indicator/driver, confirm normal power on = LED lit, power off = LED dark, and motherboard sleep blink repeats.
4. Using simulated thermal alarm inputs rather than heating a PSU cable, confirm normal red warning persists during emergency reset and forced power-off; when PLED reports stable OFF, the 2-wire LED flashes `GPU FAULT` in phase with both RGB LEDs.
5. Acknowledge lockout after verifying the safe conditions; normal PLED mirroring resumes.

Important: After saving a nonzero case output GPIO, **older firmware may reject the updated pin-settings record** because the previously reserved byte is now used. It won't erase NVS, but the old firmware may use default GPIO assignments until the new version is installed again. Keep a firmware+flash backup and check pin assignments before any rollback.

This is a source-only experimental change, not tested on actual hardware. The firmware must be compiled with the Arduino-ESP32 / Matter toolchain and bench-verified.

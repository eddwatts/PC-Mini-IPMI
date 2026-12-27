# Release notes: unified status LED settings

## Changes

- One **Power / status LEDs** card replaces the separate onboard and case LED configuration cards.
- Independent onboard GPIO and colour order; independent case GPIO and colour order.
- Two *shared* brightness values: PC on (0–64, default 16) and PC off (0–64, default 2).
- Both pixels now use the same scaled RGB status colour and blink phase. Both update when brightness changes without waiting for a colour change.
- Both outputs transmit frames regardless of the legacy LED-enable flags; an unwired GPIO8 is harmless when it is not connected to anything else. A value of 0 makes both pixels dark.
- PLED + fresh-Scarab power-state decision retained. A Matter Identify request uses shared PC-on brightness temporarily.
- Existing 20-byte settings record remains readable; the obsolete flags and legacy onboard brightness byte are ignored. GPIO conflicts are now checked regardless of old enable settings.
- The settings API exposes **11 fields**, removing the three obsolete fields from the previous 14-field API. Configuration backup format is **version 2**, with the same 11 fields. No previously exported backups need migrating, per project owner.
- HTML/CSS/JS remains embedded via deterministic gzip. `python3 tools/embed_web_gzip.py` regenerates the headers.

## Hardware cautions

- No motherboard PLED hardware is connected yet; a blue onboard LED while PC is off does not prove PLED sensing is working. Without confirmed PLED OFF, both pixels use PC-on brightness.
- The external data pin is driven even when no external pixel is connected. **Do not connect it to any other signal**. Choose a different configured GPIO if needed.
- Power/reset outputs remain governed by the existing physical-control safety configuration; no changes to their timing or activation were made.

## Validation

- Native C++ and JS tests exercise shared-brightness, update/Identify behaviour, revised settings API and backup shape.
- Three gzip page assets regenerated and verified byte-for-byte.
- The updated source has not been compiled or hardware-tested on the ESP32-S3 here. Compare firmware size after compiling on the project machine before flashing.

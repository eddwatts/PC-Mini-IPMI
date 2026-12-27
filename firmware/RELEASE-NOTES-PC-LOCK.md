# Rev L PC lock — firmware v0.4.4-pc-lock-test

## Change

- Manual **Lock PC** toggle added to the authenticated local dashboard, under Power control.
- `manualLock` in existing `ipmi-thermal` NVS namespace persists independently of the existing `latched` GPU thermal flag. No existing NVS record is migrated or reset.
- GPIO10 (Rev L JTRIP) is HIGH if manual lock OR thermal alarm OR an unreadable NVS namespace requires protective hold. Normally LOW. Boot now preloads the GPIO output latch before enabling the output; this fixes an Arduino-ESP32 3.x restart bug where a persisted lock was reported in status but not asserted in hardware.
- Confirmed `POST /api/pc-lock/on` and `POST /api/pc-lock/off` endpoints. The firmware saves NVS before driving the output; failed writes do not change manual lock.
- Lock engagement requires stable PLED OFF and stale Windows telemetry, with no current power action/maintenance. The switch is disabled when the PC is ON/transitioning. Lock release does not bypass thermal protection.
- Power-on/reset requests from web and Matter are rejected during manual lock. Matter queue is gated. Thermal manual clear now respects manual lock.
- Status JSON includes `pc_lock`, `psu_trip`, `psu_trip_gpio`, `psu_trip_storage_failed` for independent diagnosis.
- Hardware trip remains **experimental**: GPIO10 is a 3.3V logic output only, not a relay driver or relay presence sensor.

## Boot GPIO correction (December 10, 2026)

- Old sequence `applyPsuTrip(); pinMode(10, OUTPUT);` did not drive the pin on Arduino-ESP32 3.x, leaving a persisted lock deasserted after reboot.
- `initialisePsuTripOutput()` writes the GPIO10 output set/clear register first, enables the pad output, then reapplies the requested state through `digitalWrite`. The normal runtime event path is unchanged.
- This fixes the firmware-created mismatch after the NVS state is read. It **cannot** prevent the relay deenergising while the ESP32 is resetting or loses standby power; a hardware fail-secure design would be needed for that.

## Build and verification

- 32 native C++ and 7 browser JavaScript regression tests pass, including new web switch and lock API cases.
- `python tools/embed_web_gzip.py --check` passes; the compressed dashboard is regenerated.
- Full Arduino/ESP-IDF compile and physical PS_ON#/relay testing were NOT possible in the test environment. This is modified firmware **source**, not a flash-ready binary.

## Before hardware use

1. Verify GPIO10 to the correct transistor/optoisolated relay driver, not directly to a bare coil. Check actual relay contact logic and the meaning of the motherboard PS_ON# net.
2. Ensure the ESP32 and relay receive 5V standby when the PC is off; confirm relay response at cold boot and after ESP32 reset.
3. Test the lock while fully shut down, not sleeping. Confirm manual unlock, PC start and PC reset blocking.
4. Independently test a latched thermal alarm together with the manual lock, including alarm acknowledgement.
5. Do not use this for a safety-rated lockout. The Rev L 10k pull-down and non-latching relay **release** on reset or controller power loss, independent of saved software state.

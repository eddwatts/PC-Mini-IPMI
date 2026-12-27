# PC Mini IPMI v0.3.8-ntc-test — dual GPU connector thermistors

**Experimental source revision. Do not use as a certified overtemperature protection device.**

## What is included

- Two optional **100K NTC Beta 3950** sensors on ESP32-S3 **ADC1**.
- Defaults: **GPIO1 (A)**, **GPIO2 (B)**, editable in a new GPU connector protection section.
- Auto-detection: after three consecutive valid readings a probe becomes active. A consistently open circuit on a never-detected channel is shown as **Not connected**, so a single thermistor is fine.
- If a previously active sensor disconnects, it enters **Sensor fault** and flashes the status LEDs purple/pink instead of silently disappearing. A short appearing on a previously working sensor is treated as critical because it is indistinguishable from extreme overheating at the ADC input.
- Two temperatures, rise rates and ADC millivolts are published on the local dashboard and `THERMAL?` serial command. No extra Matter endpoint or Scarab change.
- Warning when any active sensor exceeds the warning threshold or rises too quickly. Critical alarm after two high samples (500ms nominal interval). Both NeoPixel outputs use full PC-on brightness for alarms, and amber/red/magenta flashes outrank Matter Identify.
- Critical alarm may **optionally** start an experimental shutdown: 300ms RESET pulse, then immediately hold POWER for 6000ms, then check PLED (the same hardware power detection used by normal controls). A latched emergency disables on/reset commands via both web and Matter until cleared.
- Persistent NVS thermal latch written only when an emergency occurs, plus one versioned settings record. The regular 64-event history remains in the NVS-safe chunked layout from v0.3.7-rc2. No temperature samples are written to NVS.
- Separate `/api/thermal` GET/POST, `/api/thermal/clear` POST, and a new web settings panel. HTML/CSS/JS are embedded as verified gzip resources.

## Critical hardware requirement: independent pull-up for EACH ADC pin

The detection logic relies on an open NTC giving a stable near-3.3V reading.

**For each channel (including an unused channel):**

```text
                         100k (1% fixed resistor)
ESP32 3.3V -----------------/\/\/\/\-----+---- ADC1 GPIO1 (A) or GPIO2 (B)
                                            |
                                            +--- 100nF capacitor --- GND (optional recommended)
                                            |
                                      100k NTC 3950 (if fitted)
                                            |
ESP32 GND ----------------------------------+-------------------- GND
```

- Connect a small **electrically insulated thermistor** against insulated cable sheathing at the GPU end, without deforming the connector or interfering with full insertion, locking or manufacturer bend-clearance guidance.
- 100k pull-up must remain installed even when the NTC is absent. **An entirely unwired ESP32 ADC GPIO is floating and cannot be reliably auto-detected.**
- Never allow the 3.3V sensor wiring or exposed components to touch the GPU 12V contacts. Attach to insulated surfaces only.
- The 100nF capacitor is optional but helpful for ADC stability. Avoid routing near fan motors or switching power supplies.
- GPIO1 and GPIO2 must be physically accessible, unused and not assigned to the motherboard optocouplers or WS2812 outputs. The firmware validates conflicts and disables thermal sampling on a conflicting saved setup instead of reconfiguring that pin.

## Detection, thresholds and action

- Nominal ADC sampling interval: 500ms. Each channel takes the median of five calibrated ADC millivolt samples.
- Probe presence requires three valid consecutive samples. A connected probe that opens/shorts for three samples is reported as faulty (short after a previously active reading triggers an emergency alarm immediately).
- Default warning: **55C** or rise of **2.0C/s**; default critical: **70C**, two consecutive samples; these are **examples**, not safety-certified temperatures. Tune for actual fitted sensor position and measured load.
- `auto_shutdown` is **disabled by default** and cannot be enabled in the UI unless `ENABLE_POWER_CONTROL` and `ENABLE_PLED` are compiled on, a thermistor is active and the settings are verified.
- This controller controls the *front-panel button contacts*, **not the PSU electrical disconnect**. A reset may interrupt workload but may not reduce GPU current immediately, especially during BIOS initialization; the 6-second power hold may not shut down some motherboards. PLED verification is important.
- Automatic power-off requires *stable PLED ON*. If PLED is unavailable or uncertain, no blind pulse is issued. The dashboard and LEDs show the alarm; there is no guarantee that a hot connector is electrically isolated.
- Clear a latched event from settings only when PLED is reliably off and the active sensors are cool and healthy. Latch state is stored in NVS; an NVS write failure is surfaced on the status endpoint.

## Read-only testing first

1. **Keep a verified full-flash backup** and your known-working firmware. Compile with the same ESP32-S3 4MB / `no_fs` partition layout and USB CDC on boot; no full-flash erase.
2. Wire **both 100k pull-ups** to two free ADC1 GPIOs, one or two NTCs and optional 100nF capacitors. Test the circuit *away from the GPU*; verify the 3.3V input never exceeds the ESP32 GPIO voltage rating.
3. With `ENABLE_POWER_CONTROL=false`, confirm `THERMAL?` reports stable temperatures and **not_connected** for the unused channel. Warming the probe slightly by hand should increase its reading.
4. Change thresholds only after confirming the readings and physical mounting. Test the amber/red LED warnings with temporary low thresholds, without any power connections.
5. Only after optocoupler, RESET, POWER and PLED have been independently proven on the motherboard should `ENABLE_POWER_CONTROL` and auto-shutdown be enabled. Test RESET→POWER sequencing under controlled conditions, with files saved and without a valuable GPU under load.
6. Reboot and confirm Matter, Scarab, password recovery, NVS health and LED settings still work.

## Limitations of external probe protection

A temperature sensor between insulated power cables **does not measure internal contact temperatures**; a damaged pin can locally overheat before the sensor reaches a threshold. Even if the GPU resets, electrical power may remain connected for several seconds. The device must not be the only protection against an improperly seated or overloaded 12V-2x6 connector.

## Build / validation

- Built from the `pc-mini-ipmi-nvs-safe-history-source.zip` source revision.
- Standalone C++ policy tests and existing host tests were run; gzip page bytes are verified against editable HTML.
- **A complete ESP32 Arduino/Matter toolchain compile and physical-board test were not performed in this environment.** Do not enable automatic shutdown until you have compiled and validated this test build on your hardware.

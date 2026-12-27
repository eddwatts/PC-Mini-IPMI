# PC Mini IPMI — GitHub release checklist

## Hardware and electrical tests

- [x] Rev N native KiCad project, local footprint library and KiCad 10.0.6 DRC report included; reported 0 violations and 0 unconnected pads.
- [ ] Produce and independently review a circuit schematic (not in current Rev N source archive).
- [ ] Confirm real DPDT switch orientation, case/header pinout and fully switched pair isolation with a meter.
- [ ] Test physical fit of a case plug, 2×4/2×5 extension cable and the PSU-trip 3-way keyed connector.
- [ ] Test fresh flash with PC Lock off, GPIO10 inactive and GPIO11 case button functioning while the controller is powered by standby USB.
- [ ] Verify power-on, reset, PLED sensing, HDD sensing, normal shutdown, long-press forced-off, PC Locked off, and DIRECT fallback.
- [ ] Check thermistor ADC readings and external GPIO10 relay/interposer at reset, brownout, sleep and loss of USB power.
- [ ] Do not ship Gerbers as validated until assembled Rev N is electrically tested on a sacrificial or properly protected bench setup.

## Software and documentation

- [x] Latest source contains first-boot NVS namespace fix and GPIO11 case-button regression tests.
- [ ] Verify a real ESP32-S3 build with Arduino-ESP32 3.3.12 and exact flash/USB/partition settings; record sketch size.
- [ ] Confirm web and Matter remote power-output flags only enabled after bench testing.
- [ ] Confirm Wi-Fi credential setup, dashboard security, USB recovery and firmware updating on physical hardware.
- [ ] Scrub all personal credentials and local development artefacts before the initial GitHub push.
- [ ] Select and publish a **hardware-design licence**. The repository's existing MIT licence is for original software only.
- [ ] Add assembled-board photos, pin-1 markings, verified BOM and installation photographs.

Optional Windows host telemetry comes from the separate [PC Stats Display](https://github.com/eddwatts/PC-Stats-Display) repository; it is not needed for the controller's local power functions.

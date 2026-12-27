# Matter Identify LED feedback (source revision, not v1.0)

Based on the gzip-optimised working source with **normal Matter BLE commissioning enabled** (not the experimental on-network-only/BLE-disabled build). This is an application-only code change; no new Matter endpoint or front-panel GPIO mapping.

## Behaviour

- Registers the Arduino-ESP32 3.3.12 Matter `onIdentify(bool)` callback on the existing PC Power, CPU temperature, GPU temperature and PC Status endpoints, plus optional Reset/Force Off when exposed.
- When a Matter controller sends Identify (or TriggerEffect) to an endpoint supporting the Identify cluster, the **enabled** local RGB status outputs flash **white on / off every 250 ms**, in sync.
- One-shot TriggerEffect requests restore normal output after **5 seconds**; IdentifyTime sessions stop on the callback's STOP event, with a **60-second failsafe** if a STOP callback never arrives.
- Both LEDs use the same configured **PC-on brightness while identifying**, even when the computer is off; when Identify ends the shared PC-off brightness resumes automatically. A zero PC-on setting keeps both pixels dark.
- Power/reset action, firmware-update/restart, Wi-Fi connection problems and initial setup indications take priority over Identify. Identify never blocks or triggers actual power/reset control.
- Matter's read-only PC Status endpoint and `/api/status` continue reporting actual status rather than the temporary local Identify animation.
- The Matter callback **only stores an atomic timeout**. GPIO / WS2812 RMT operations remain in the main controller loop, away from the CHIP task.

The web UI, HTTP APIs, NVS schema, settings, saved Matter pairings and partition layout are unchanged. The existing firmware version field has not been promoted to v1.0 before physical validation.

## Build / test

The bundle contains source **only** (not a compiled or hardware-validated binary). Compile the sketch using the same **ESP32-S3** settings and Arduino-ESP32 **3.3.12** that produced your last working gzip build:

`esp32:esp32:esp32s3:CDCOnBoot=cdc,USBMode=hwcdc,FlashSize=4M,FlashMode=dio,PartitionScheme=no_fs`

Check that the compile fits in the **2,031,616 byte** app partition. The previous gzip build was **1,949,765 bytes**, with **81,851 bytes** spare. The additional Identify code has **not yet been measured** in a real Arduino-ESP32 link.

Tests executed in the development container:

- 23 native C++ tests: passed, including updated physical RGB output tests and new Identify policy/callback tests.
- 6 JavaScript tests: passed.
- Gzip asset integrity/regeneration checks: passed, page assets unchanged.

Hardware acceptance checks:

1. Pair the controller as usual; confirm existing power/sensors/status endpoints remain in the smart-home system.
2. Trigger an Identify action from a Matter controller **that exposes the Identify command**. Not all Alexa/Google app views offer that button; a Matter test controller or Home Assistant tool may be needed.
3. Confirm both LEDs flash white/off together, with no relay operation; try when PC is both running and off.
4. Verify normal status and external PC-off brightness resume after Identify stops or a one-shot TriggerEffect times out.
5. While identifying, simulate a higher-priority power/reset operation and confirm its status light wins.
6. Reboot and test Wi-Fi reconnect/Matter reconnect and OTA updates.

The callback API and Identify request metadata have been checked against the **Arduino-ESP32 3.3.12** `MatterEndPoint.h` and `MatterEndPoint.cpp` upstream source. Real smart-home controller support and runtime behaviour are unverified until tested on hardware.

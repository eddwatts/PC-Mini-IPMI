# Mini IPMI — installation and first start

**Do not connect a newly programmed controller to a motherboard until you have bench-tested its front-panel and protection outputs.** This document covers the Mini IPMI controller only. The optional screen is documented separately in [PC Stats Display](https://github.com/eddwatts/PC-Stats-Display).

1. Check that you have an ESP32-S3 Zero compatible with the included firmware and that the Rev N board, its optocouplers, DPDT switch and connectors are assembled correctly.
2. Inspect the bare PCB and verify continuity, direction of the PC817 phototransistor outputs, appropriate component values and clearances. The KiCad DRC report is not a functional test.
3. Flash `firmware/MiniIPMIMatter` over USB using the Arduino-ESP32 version and partition settings described in the firmware documentation. A fresh device starts unlocked with the first-boot NVS fix. Reflashing a previously configured device normally **preserves saved locks**.
4. With no motherboard attached, verify the controller status reports `pc_lock=false` and `psu_trip=false` and that GPIO10 is inactive. Check expected behaviour if a stored lock exists.
5. Test GPIO11 case-button sensing; the firmware must permit shutdown/long-hold forced shutdown when the PC was already ON, including while PC Lock is enabled. Keep remote power features disabled until separately bench-tested.
6. Check the real motherboard F_PANEL pin order against the Rev N hardware documentation, then test the DPDT switch's continuity in both modes. In GPIO mode both wires must go only to the ESP32-side input; in DIRECT mode they must go to the motherboard front-panel connection.
7. Confirm the board's USB receives 5 V while the host PC is off (BIOS ErP/USB standby may disable this). No standby power means GPIO-controlled case power will not work.
8. With AC disconnected, connect the correct F_PANEL harness and cable plugs. Test PC start, normal shutdown, force-off hold, locked power-on blocking, and DIRECT bypass before adding GPIO10 PSU-trip hardware.

The controller offers a setup AP on first run for Wi-Fi and dashboard credentials. Use the firmware's `QUICKSTART.md` for the current provisioning commands, password requirements and recovery procedure. Do not expose the web dashboard directly to the internet; prefer trusted LAN or VPN access.

Other useful material: [Rev N hardware guide](REV_N_HARDWARE.md), [Mini IPMI firmware](MINI_IPMI_FIRMWARE.md), [release checklist](RELEASE_CHECKLIST.md).

# Rev N hardware release notes

The included `hardware/RevN` is the user-provided **Rev N** KiCad 10 design, not the earlier Rev M cuttable-link prototype. It has a **DPDT slide mode switch** (GPIO/direct), additional GPIO10/GPIO11 series protection, analog filtering and mounting holes. The shipped firmware has GPIO11 case-button handling and fresh-NVS unlocked-first-boot correction.

- Board: 75 × 55 mm, two copper layers, four M3 mounting holes.
- Two 2×4 headers allow a case-side molded F_PANEL plug and an appropriate female–female motherboard cable.
- GPIO mode requires flashed firmware and USB standby power; direct mode works with the MCU unpowered.
- The `JTRIP` connector is keyed; **never** plug it directly into an ATX PSU motherboard power connector. A separate safe, correctly-rated relay/interposer circuit is required.
- The included KiCad DRC report says **0 violations, 0 unconnected**, but the design has not yet been manufactured or electrically safety-tested.
- There is no schematic in this hardware archive. A schematic, pinout verification and physical bring-up remain necessary before recommending this PCB as a finished consumer-ready device.

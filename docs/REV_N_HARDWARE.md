# PC Mini IPMI carrier PCB — Rev N

**Board:** 75 × 55 mm, two-layer, through-hole, KiCad 10.0.6. Designed for an ESP32-S3 Zero carrier and standard PC front-panel cables. The supplied `DRC.rpt` dated 24 December 2026 reports **0 violations, 0 unconnected pads, 0 footprint errors**. Some checks are explicitly ignored; consult the original report.

> **Development status:** The Rev N design has been reviewed at PCB/netlist level but has **not yet been manufactured and bench-tested**. The provided package has a KiCad PCB and local footprints, but **no separate circuit schematic**. Do not rely on DRC alone to establish electrical safety or correctness.

![Rev N PCB preview](images/rev-n-layout.png)

## Hardware features

- **Two 2×4 front-panel headers**: `JMB` connects to motherboard F_PANEL with a suitable female-to-female harness; `JCASEFP` accepts the case's front-panel wiring, whether separate plugs or a compatible moulded housing.
- **Four PC817 optocouplers**: POWER and RESET outputs, motherboard power LED sense, and HDD LED sense. The motherboard signals are not connected directly to ESP32 GPIOs.
- **DPDT slide switch SW1:** selects GPIO11-intercepted physical case power button or direct motherboard pass-through. This replaces the older Rev M cuttable solder bridges.
- **Two optional GPU connector NTC channels:** ADC input networks with pull-ups, 10 kΩ series protection and 100 nF ADC-side filters. NTCs themselves are external.
- **GPIO10 trip connector:** keyed three-way JST-XH connector (`5V`, `GND`, `IO10`) with 330 Ω series resistor. Use only with an appropriately designed and tested external trip circuit.
- **Addressable RGB/status connectors**, optional 100 µF reservoir capacitor for the external LED, and case PLED drive.
- **Four M3 mounting holes:** 68 × 48 mm centre-to-centre, inset 3.5 mm from the edges. Do not let metal hardware touch live copper.

## Front-panel connector assumptions

The development motherboard used this 2×4 assignment; **verify it against your exact motherboard manual, since it is not a universal F_PANEL standard**.

| Pin | Signal | Pin | Signal |
| --- | --- | --- | --- |
| 1 | HDD LED + | 2 | Power LED + |
| 3 | HDD LED − | 4 | Power LED − |
| 5 | RESET − | 6 | POWER + |
| 7 | RESET + | 8 | POWER − |

A single extra-column 2×5 housing may physically overhang a 2×4 header on some cables, but **fit and orientation must be tested** before installation; there is no guarantee that every moulded housing leaves the necessary clearance. Mark pin 1 and cable direction visibly. The board's sensing LEDs and case LED drive use active circuits; never assume every pin is a straight electrical pass-through just because the headers have a similar shape.

## GPIO versus DIRECT power switch

`SW1` switches both case power-button wires together:

| Setting | Case power-button path | Main trade-off |
| --- | --- | --- |
| **GPIO** | Case PWR → GPIO11/GND → ESP32 firmware → GPIO4 PC817 → motherboard PWR_SW | Full PC Lock behaviour; requires the controller running and powered from standby USB |
| **DIRECT** | Case PWR → motherboard PWR_SW | Works with ESP32 off/dead; physical button bypasses PC Lock |

**Before connecting to the motherboard:** use continuity mode to establish the actual slide orientation, verify the switch disconnects both wires from the unused path, confirm the optocoupler outputs remain parallel with the motherboard PWR_SW contacts and test for shorts to ESP32 ground. The physical switch legend alone is not enough to establish what is connected.

### Power-on with the PC off

In GPIO mode the ESP32 **must already be powered** when the computer is off. Check the real internal USB port, the motherboard standby power configuration and BIOS ErP settings. If the controller loses standby power, the case's physical power button will not be forwarded. A pre-flashed and verified Mini IPMI firmware is therefore required before installing the PCB in GPIO mode.

### PC Lock and shutdown behaviour

The reviewed firmware blocks a new press while the PC is locked and off/unknown. It must still permit a shutdown and held force-off action if PLED confirmed the PC was on at the beginning of the press. This behaviour must be tested using the actual PLED polarity and PC power transitions.

## Rev N changes versus Rev M

| Change | Part/reference |
| --- | --- |
| Replace cuttable links with serviceable mode switch | `SW1` DPDT, C&K `JS202011CQN` footprint |
| Add 10 kΩ series protection between thermistor connector and ADC | `R15`, `R16` |
| Add 1 kΩ series protection to case button/GPIO11 | `R18` |
| Add 330 Ω to optional GPIO10 trip drive | `R17` |
| Use keyed 3-way trip connection | `JTRIP`, JST `B3B-XH-A` |
| Optional external RGB power reservoir | `C3`, 100 µF, at least 10 V, 6.3 mm diameter / 2.5 mm pitch |
| Add 4× M3 mounting holes | `H1`–`H4` |

All four PC817s, both 2×4 F_PANEL headers, the ESP32 footprint, PCB outline and cut-out remain at their Rev M positions according to the supplied Rev N notes.

## Assembly and bench validation

1. Inspect the bare board for correct hole/drill size, board outline/cutout, solder-mask clearance, SW1 fit and 2×4 housing interference. The supplied DRC ignores footprint courtyard checks.
2. Fit resistors and small passives first; verify values. Fit PC817s and the ESP32 socket/module with correct orientation.
3. Fit all headers, connectors and switch. Keep the external RGB capacitor optional; if fitted, observe polarity. `C3` sits on USB VBUS: larger capacitance increases inrush.
4. Power over USB without connecting to a motherboard. Flash firmware containing the first-boot lock fix, check GPIO10 LOW (unless a deliberate old lock is stored), and inspect GPIO11 press detection.
5. Simulate case-button and motherboard inputs safely; confirm expected drive polarity/current and that pressing/holding the case switch forwards through GPIO4 only in GPIO mode.
6. With AC power disconnected, check your motherboard F_PANEL pinout, physical cable orientation and full electrical isolation by meter. Check the optocoupler output polarity: PC817 outputs are transistor collector/emitter paths, not polarity-agnostic contacts.
7. Test PLED/HDD optocouplers with expected current and voltage; verify status and case PLED GPIO9 assignment.
8. Try an entire normal start/shutdown, locked start refusal, long-held force shutdown, DIRECT bypass and controller unplugged while in DIRECT mode.
9. Only after verifying those functions should you connect optional GPU thermistors, GPIO10 trip hardware and external addressable LEDs.

## Important limitations

- **Not a server-grade BMC.** A controller crash or loss of standby power can make GPIO mode unable to start the PC. DIRECT provides the hardware recovery path.
- **GPIO10 trip is not fail-safe during reset/power loss**; the external relay needs independent electrical design and physical testing.
- **Optocouplers do not necessarily create whole-system galvanic isolation** when the ESP32 and PC already share USB ground.
- The external addressable RGB pixel uses an ESP32 3.3 V data level through a series resistor, without an onboard logic level shifter; some 5 V WS2812 variants/cable lengths may need conditioning.
- Case LED brightness may depend on LED colour/type; the Rev N notes warn blue/white LEDs may be dim when powered from the 3.3 V case indicator stage.
- Some HDD activity drivers may need resistor-value adjustment. Rev N notes suggest checking `R11` behaviour before changing it.
- The current project has no separate circuit schematic; producing and reviewing one would be valuable before a broad public hardware release.

## Files to publish in `hardware/RevN/`

Keep the complete KiCad project together: `.kicad_pcb`, `.kicad_pro`, `fp-lib-table`, `MiniIPMI.pretty/`, `DRC.rpt` and original `README.md`. Include exported Gerbers only after the actual PCB has been reviewed, electrically verified and deliberately approved for manufacture. Add high-resolution photos of the built board and real front-panel cable installation when available.

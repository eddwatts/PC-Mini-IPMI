# PC Mini IPMI Rev N

75 x 55 mm, 2 layer. KiCad 10.0.6 DRC: **0 violations, 0 unconnected** (`DRC.rpt`). Netlist checked pin by pin against the intended circuit (33 nets, 107 pins). All through-hole. Not built or bench-tested; there is no schematic.

## Changes from Rev M
| Change | Parts |
|---|---|
| Cut links SJ1/SJ2 replaced by a DPDT slide switch | SW1 |
| 10K between each thermistor connector and its ADC pin; pull-up stays on the connector side, 100nF moves to the ADC side, so readings are unaffected | R15, R16 |
| 1K between the case button and GPIO11 | R18 |
| 330R between GPIO10 and the trip connector | R17 |
| Trip connector is now keyed 3-way JST-XH, same order: 5V, GND, IO10 | JTRIP |
| Reservoir capacitor for the external RGB pixel (optional) | C3 |
| Four M3 holes, 68 x 48 mm pattern, 3.5 mm in from each edge, no copper under the heads | H1-H4 |

Moved: JAX, JBX, JRGB, JTRIP, C1, C2, R2, R9, R13, R14. Not moved: outline, cut-out, U1, both F_PANEL headers, all optocouplers. GPIO assignments are the same as Rev M.

## New parts to buy
| Ref | Part |
|---|---|
| SW1 | C&K JS202011CQN, DPDT slide, straight pins |
| JTRIP | JST B3B-XH-A |
| C3 (optional) | 100uF 10V or higher, 6.3 mm can, 2.5 mm pitch, stripe towards the screen-printed half |
| R15, R16 | 10K |
| R17 | 330R |
| R18 | 1K |

- **R17 is 330R** because relay inputs often need a few mA. It still limits a 5V slip onto IO10 to about 4 mA.
- **C3 is optional.** Leave it empty if the pixel is happy without it. If fitted, stay around 100uF: it sits on USB VBUS, and a bigger one mostly adds inrush.
- **No level shifter.** GPIO8 drives the pixel directly through R9 (330R), as bench-tested with one WS2812B. That is below the usual 5V WS2812B logic threshold, so if a different LED or a longer lead ever flickers, put a 1N4148 in series with that pixel's 5V wire.

## SW1
- **DIRECT**: case button wired straight to the motherboard. Works with the ESP32 dead or missing. PC Lock cannot block it.
- **GPIO**: case button goes to GPIO11 and the ESP32 forwards it. Needs running firmware and standby USB power.

Before connecting the motherboard, check with a meter that the slider end matches the DIRECT/GPIO labels. They assume the usual arrangement, where the slider joins the centre pin to the pin at the same end. Change position with the PC off.

## Firmware
The pin map is unchanged. **The supplied v0.4.6 source already contains the first-boot NVS fix** in `loadThermalSettings()` (`ThermalRuntime.h`):

    if(!prefs.begin("ipmi-thermal",false)){   // opens/creates namespace

Check this remains intact if using older firmware. A first-time board should start unlocked; existing NVS locks are intentionally restored. Verify with USB before connecting the case power button.

## Before ordering
1. With the PC off, check the USB header still has 5V (BIOS ErP setting).
2. Try the ESP32's Wi-Fi inside the closed case.
3. Check the motherboard F_PANEL pinout against JMB (1 HDD+, 3 HDD-, 5 RST-, 7 RST+, 2 PLED+, 4 PLED-, 6 PWR+, 8 PWR-). The optocoupler outputs are polarity-sensitive, unlike a plain button.
4. Print the board 1:1 and try the real cable housings and SW1.

## Bring-up
- Preview.7: select the PC Mini IPMI PCB Rev M/N preset in Settings, giving the case power LED GPIO9 and case switch input GPIO11. New installations use this preset; upgrades retain earlier assignments until confirmed and saved. Open the live hardware status panel for read-only GPIO diagnostics. A blue or white case LED will probably be dim through R10 at 3.3V.
- Check HDD sensing with the case LED plugged in. If it misses activity, try R11 = 470R.
- The thermal trip is a backup only: the relay drops out whenever the ESP32 resets.

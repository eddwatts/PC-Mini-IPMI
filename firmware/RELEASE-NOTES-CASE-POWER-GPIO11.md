# Rev L physical case POWER button interception (GPIO11)

- **Source base:** `PC_Mini_IPMI_RevL_PC_LOCK_GPIO10_BOOTFIX_SOURCE.zip` (0.4.4-pc-lock-test).
- The existing manual PC Lock and thermal/storage trip states (`psuTripRequested()`) block **powering on** from the case button when the motherboard's optically sensed PLED is OFF/unknown. When PLED confirms **ON**, the physical button **always remains eligible for normal/long-press power-off even while PC Lock is active**. No additional lockout state or NVS changes. GPIO10 is unchanged.
- For a new press while locked, `Transition`, `Blinking` (sleep), and `Unknown` PLED readings are conservatively treated as NOT confirmed ON; this prevents accidental startup but can temporarily prevent a shutdown attempt until the PLED settles. If PLED sensing fails, the daemon cannot conclusively distinguish startup from shutdown.
- A shutdown hold is classified **once when it begins**. If the PLED goes OFF during a 6-second shutdown hold, or a lock state changes mid-hold, firmware preserves the output until button release. Firmware maintenance and an active thermal-shutdown sequence still cancel the hold.
- GPIO11 is configured `INPUT_PULLUP`. Move the isolated **case POWER switch only** away from CASE PWR, to GPIO11 and ESP32 GND. GPIO11 must never connect to the motherboard power header. The motherboard stays connected to MB PWR and the existing optocoupler.
- 10k external pull-up to ESP32 3.3V is optional; internal pull-up is enabled. Never put a resistor from GPIO11 to ground in this active-low arrangement.
- `ENABLE_CASE_POWER_INPUT` in `Config.h` is true for this trial; disable if not using the input. If the new feature is enabled but the case switch is not rewired, the existing direct case connection still works, while GPIO11 reads HIGH.
- GPIO11 is blocked if any saved switch/sensing/RGB mapping conflicts; firmware records an event. New GPIO settings using 11 are refused while the feature is enabled.
- 30ms debounce. A physical press that starts while locked, during maintenance or during a timed relay action is ignored **until released and pressed again**. Unlocking while the button is held will not forward it.
- When unlocked, the button drives the existing POWER optocoupler for the **entire duration of the physical hold**, including a 6-second forced-off hold. Normal remote power/reset timing is unchanged. Web/Matter actions are rejected as busy while a case hold is forwarded.
- Engaging the lock while an OFF-state power-on hold is forwarded cancels that hold. Engaging the lock during a PC-ON shutdown hold does **not** cancel the hold. Maintenance and hardware emergency power actions still take priority; the timer interrupt remains the release authority for timed remote actions.
- The JSON status now reports `case_power_input`, `case_power_pressed`, and `case_power_forwarding`. Logs report physical forwarding/release; no extra web UI or NVS keys.
- During restart/OTA, outputs are switched off and the held button is not rearmed until released. **When ESP32 is unpowered, booting or hung, the rerouted case switch will not operate**; the watchdog cannot recover every failure. Keep a temporary 2-pin bypass or test harness for recovery.

## Bench acceptance tests before motherboard connection

1. Confirm GPIO11 is free in the saved pin settings and is not tied to the front-panel header; use an electrically isolated case-button contact.
2. With `ENABLE_CASE_POWER_INPUT=true`, verify GPIO11 HIGH at rest, LOW on press; the status API reflects `case_power_pressed`.
3. With lock OFF, observe POWER optocoupler output closing only while button held. Holding >=6 seconds must maintain closure until release.
4. Lock ON + PLED stably OFF: press/release causes no POWER closure. Lock OFF *while holding* must not energise the output. Release and press again must work.
5. Lock ON + PLED stably ON: pressing closes the output; release opens it, and a 6-second hold stays active even if the PLED goes OFF partway through. Lock status must not suppress a shutdown press.
6. While locked, temporarily unavailable/transitioning PLED must NOT enable a new press; verify a stable PLED ON is required.
7. During a timed web/Matter pulse, a physical press must not interfere; during a forwarded physical press, remote requests must return busy.
8. Check maintenance/reboot/thermal handover and boot with physical button held; outputs default OFF.
9. Only then wire MB PWR. Leave GPIO10/PS_ON# wiring out of this bench test.

## Firmware size

The release is source-only. No matching Arduino-ESP32 3.3.12 Matter toolchain was available in the build environment, so flash/RAM growth **has not been measured**.
Build using the same board/partition configuration as your current binary (4MB flash; `PartitionScheme=no_fs`) and compare both builds' `Sketch uses ... bytes` summaries.

**Important GPIO10 distinction:** This modification changes ONLY the GPIO11 physical-button forwarding decision. It does not change the existing GPIO10 PSU `PS_ON#` lockout. If GPIO10 is wired to a relay that removes PSU power, a locked machine may already be electrically off; this button logic cannot bypass that hardware interruption.

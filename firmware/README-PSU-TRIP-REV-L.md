# Mini IPMI Rev L — GPU thermal trip output

ESP32-S3 GPIO10 is hardwired to JTRIP pin 3 on the 75x55 Rev L carrier PCB. JTRIP pin 1 is USB 5V; pin 2 is GND; pin 3 is **3.3V GPIO10**.

**Behaviour:** with neither a saved manual lock nor a thermal lockout (and healthy NVS), the output is LOW. Upon an enabled emergency thermal shutdown, GPIO10 goes HIGH as the thermal latch is recorded, before the RESET pulse, and stays HIGH during the six-second power-button hold and subsequent lockout. After reboot, a saved lockout reasserts HIGH; a successfully saved, safely confirmed alarm clearance returns it LOW only if no manual lock remains. GPIO10 cannot be reassigned to another normal control or enabled thermistor input.

**Default protection remains OFF.** Do not enable automatic shutdown until PLED sensing, optocouplers, thermal calibration and any future relay module are bench verified.

**Not a failsafe hardware latch:** GPIO10 drops/tri-states during reset or loss of 3.3V; the passive 10k resistor pulls it LOW. A non-latching relay using NC contacts then reconnects the PSU's PS_ON# when de-energised. If 5V USB stops on shutdown the relay will immediately reconnect; test power sequencing independently and use a latching/fail-safe scheme if continuous disconnection is required. Never connect the output directly to 5V or a bare relay coil.

This is source for an Arduino-ESP32 3.3.12 compile with `CDCOnBoot=cdc,USBMode=hwcdc,FlashSize=4M,FlashMode=dio,PartitionScheme=no_fs`. The full firmware toolchain and physical relay weren't tested here. 32 C++ and 7 JavaScript source tests pass in the local stubbed environment (no physical relay or full ESP32 toolchain available in this revision).

## Manual PC lock (web dashboard)

The local dashboard now has a *Lock PC* switch. Both the manual lock (`manualLock`)
and automatic GPU thermal lockout (`latched`) are saved independently in the
`ipmi-thermal` NVS namespace. GPIO10 goes HIGH whenever either is active;
releasing the manual lock **does not** clear a thermal alarm. On ESP32 reboot the
saved states are restored and GPIO10 is asserted before Wi-Fi or Matter starts.

The manual lock is OFF by default and requires HTTP authentication, the
`X-Mini-IPMI: 1` anti-CSRF header, and an explicit `X-Confirm: YES`. Locking is
refused while PLED is not stably OFF, fresh Windows telemetry is present, or a
power operation is active; shut Windows down fully first, not sleep. A stored
manual lock blocks normal and Matter power-on/reset requests. Unlock may be
requested while a thermal alarm remains, but GPIO10 **stays HIGH** until the
thermal alarm is separately cleared with its existing safety checks.

Routes: `POST /api/pc-lock/on` and `/api/pc-lock/off`, no form arguments.
`GET /api/status` exposes `pc_lock`, `psu_trip`, `psu_trip_gpio`, and
`psu_trip_storage_failed`. NVS writes happen only on state changes. If NVS
cannot be opened on boot, the output is asserted (software fail-closed).

**Electrical limitation remains:** with the Rev L pull-down and an ordinary
non-latching relay, GPIO10 drops during reset or when ESP32/USB 5V power is
lost. The PC can then become startable despite a saved lock, until firmware
boots and reasserts GPIO10. A proper hardware latching/fail-secure solution
is needed if the lock must remain physically effective during power loss or
reset. The software does not detect whether the external relay is connected,
and this is not an anti-tamper security mechanism. Verify active-HIGH driver,
relay contact selection, standby power and PS_ON# interaction on the bench.

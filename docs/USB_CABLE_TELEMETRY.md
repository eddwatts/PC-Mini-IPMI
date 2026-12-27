# Read-only GPU cable temperatures (v0.4.6 preview)

The Windows service first verifies the Mini IPMI USB-CDC identity (`PROTO:1`)
and then sends `THERMAL_DATA?` approximately every two seconds. The device
returns `MINI_IPMI_CABLES|V:1|A:NNN|B:NNN` using **tenths of a °C**. A missing,
disabled, faulted or not-yet-stable probe returns `-1`. This read-only command
cannot change PC Lock, thresholds, the thermal latch, GPU shutdown, or GPIO.

The sensor service caches a response for at most six seconds and offers it to
PC Stats displays that advertise the optional `X/1` HID extension. The display
can graph cable A/B and export CSV. This remains completely optional: Mini IPMI
operates without the display or sensor service, and PC Stats operates without
Mini IPMI.

**Hardware-testing note:** This firmware is close to its flash partition limit.
Compile and measure the sketch before flashing. The new USB command is designed
to be low-cost, but its final binary size is not verified here.

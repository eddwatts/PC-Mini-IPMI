# Preview scope — December 2026

This archive is source for the PC Mini IPMI ESP32-S3 controller, including Rev N
PCB files. The only changes in this increment are the **read-only**
`THERMAL_DATA?` USB response, probe-value formatter test, firmware version
and documentation. Safety settings, PC Lock, GPIO10 output logic, the PCB and
main six-reading host-input protocol were not changed by this increment.

The previous Rev N design's included KiCad DRC reflects the PCB in this ZIP.
It says nothing about the correctness of the new firmware.

Firmware must be compiled with Arduino-ESP32 3.3.12 and checked against its
~2MB app partition size. Bench test before connecting front-panel/PSU wires.

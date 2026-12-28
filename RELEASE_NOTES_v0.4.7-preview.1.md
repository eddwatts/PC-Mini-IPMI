# PC Mini IPMI v0.4.7-preview.1

- Hot-probe loss: an active sensor that last measured at/above the configured warning threshold and then fails three consecutive readings raises a critical emergency state, respecting the separate auto-shutdown enable switch.
- New installations default to a 0.3 °C/s rise warning measured using 5-second and 30-second trends. Old NVS settings are unchanged; change the persisted rise threshold from 20 to 3 (tenths °C/s) to opt into the sensitivity.
- Read-only `THERMAL_DATA?` differentiates missing (`-1`) and fault (`-2`). No PCB routing change; Rev N still requires hardware validation.
- Portable C++ safety tests pass. Full ESP32 compile/flash size and physical cutoff sequence are **unverified**.

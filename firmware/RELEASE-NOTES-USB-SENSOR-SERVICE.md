# Mini IPMI + EmojiPad Sensor Service bridge (experimental)

- Added an application-level `MINI_IPMI?` USB identity query, returning
  `MINI_IPMI_OK|PROTO:1|ID:...|V:...|N:...`. The stable hardware ID is the
  ESP32's eFuse MAC address.
- Kept `WHO_ARE_YOU?` and the ten-field Scarab-compatible telemetry packet
  unchanged. A PC can use the new bridge without breaking older Scarab clients.
- Renamed user-facing "Scarab" telemetry wording to generic PC/USB telemetry.
- Regenerated the gzip-compressed dashboard and settings headers.
- Bundled an opt-in/out Windows service bridge under `EmojiPadSensorService/`.
  It uses the service's existing local named pipe, not an additional hardware
  polling engine.
- No change to GPIO, thermistor thresholds, thermal shutoff, Matter endpoints,
  persistent NVS records, network settings, password handling or power actions.

**Important:** Hardware USB Serial/JTAG (the project's `USBMode=hwcdc`) has
hardwired descriptors. `MINI_IPMI?` is a serial identity query, not a new USB
product string. Windows filters USB VID/PID 303A:1001 before opening candidates.

This package has native C++/Node tests but has not been built with Arduino-ESP32
or .NET on Windows. The former Scarab program and new bridge must not access
COM11 (or whatever port is assigned) simultaneously.

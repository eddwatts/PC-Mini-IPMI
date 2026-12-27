# PC Mini IPMI v0.3.8-morse-test — GPU thermal shutdown Morse indicator

This change builds on the experimental dual-thermistor firmware and leaves
both sensor inputs, thresholds, GPIOs, shutdown sequence, Matter endpoints,
Scarab protocol and NVS structure unchanged.

## What the power/status LEDs do

- **Before a shutdown / while the PC is on:** an active GPU connector critical
  alarm uses the existing urgent red warning blink. The optional automatic
  cutoff still pulses RESET for 300ms, then immediately holds POWER for 6s.
- **After automatic thermal shutdown is latched and PLED confirms OFF:** the
  onboard ESP32-S3 RGB pixel and the external case-power NeoPixel flash red
  in internationally standard Morse for **GPU FAULT**:

  `--. .--. ..- / ..-. .- ..- .-.. -`

  A dot is 180ms, a dash is 540ms, element gap 180ms, letter gap 540ms,
  word gap 1260ms. The entire pattern takes 16.56 seconds, then repeats.
- **Brightness:** the red flashes use the shared **PC ON** brightness, not the
  dim standby level; the off portions are black. Both pixels retain their
  independent GPIO assignment and RGB/GRB byte ordering.
- **Persistent fault:** the previously implemented thermal shutdown latch is
  stored in NVS, so the warning resumes following an ESP32 reboot once the
  PC-off state is confirmed. No extra NVS keys or recurring writes are added.
- **Priority:** a latched critical alarm takes precedence over Matter Identify,
  normal power/status colours and Scarab telemetry. The web dashboard now
  names the Morse indication when the GPU thermal lockout is active.
- **After acknowledgement:** the Morse pattern ends when the thermal latch is
  cleared safely through Settings (PLED confirmed off; connected probes healthy
  and cooled sufficiently). Normal LEDs then resume.

## Limitations and testing

- Morse activates for a persisted GPU thermal lockout **when PLED is confirmed
  off**. While the board cannot confirm OFF, it continues the original urgent
  red critical warning rather than claiming the PC has shut down.
- The thermal cutoff remains disabled by default. Do not deliberately overheat
  a GPU connector to test this effect: bench-test with an insulated probe and
  unloaded/isolated motherboard control wiring, after proving PLED and relays.
- As before, the front-panel power button is not a hard PSU disconnect.
  External thermistors can lag a local hot contact; this is supplementary
  protection, not a certified device or proof the GPU is safe.

## Validation

28 host C++ tests (including Morse unit timing and two-LED integration),
6 JavaScript tests and gzip integrity checks for Dashboard, Settings and
Setup completed successfully. A full Arduino ESP32-S3 / Matter compile and
hardware validation have **not** been performed in this environment. Check
available sketch flash capacity before uploading.

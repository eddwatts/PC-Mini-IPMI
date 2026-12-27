# v0.3.9-case-pled-test — ordinary single-colour PLED mirroring + GPU Morse

- Adds `case_pled_out` in web GPIO settings. Default `0` (unwired); suggested GPIO9. Checks conflicts with all control/sensing pins and both NTC ADCs.
- Reads existing GPIO6 optocoupler PLED input and reproduces its raw on/off/blink on new active-HIGH, transistor-driven 2-wire LED output.
- On persisted thermal shutdown latch + confirmed PLED OFF, emits the same `GPU FAULT` Morse timing as both RGB LEDs. Normal PLED echo resumes on acknowledgement.
- Keeps 20-byte GPIO NVS record size by reusing a formerly reserved byte; Wi-Fi and Matter records unaffected. Normal upload should not erase them. Old-firmware rollback after saving a nonzero case LED pin may reject the pin record and fall back to defaults; see wiring notes.
- Updates settings API (12 fields) and credential-free backups (version 3); accepts older version 2 imports with the new LED unassigned. Rebuilds gzip assets.
- LED colour is the colour of the physical two-wire LED, not programmable red.
- Does not modify the existing thermal cutoff behaviour, add Matter endpoints, or change LED/NTC sample rates.
- Unverified ESP32-S3 hardware timing, driver electronics and Arduino toolchain compile.

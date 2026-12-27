# USB serial password recovery

Adds `PASSWORD?`, `PASSWORD RESET`, `PASSWORD CONFIRM <code>` and `PASSWORD CANCEL` to the native USB serial command dispatcher. A reset prints a generated 20-character temporary password once after an 8-character confirmation challenge (60-second expiry). It updates only the saved web password within the existing NVS network record; no settings erase and no Matter reset. The existing web API requires the current login, so recovery is deliberately USB-only. No HTML, CSS or JavaScript changed; the existing gzip assets were left intact.

Software validation: see `tests/password_recovery_test.cpp` for challenge expiry, wraparound, single-use, and preservation of unrelated record fields. Hardware/SDK compilation, NVS failure handling and serial reset must still be tested on the board. USB COM access is sufficient to request a reset; the challenge is an accident-prevention measure, not protection against local malware.

Test build identifier: `0.3.7-rc1` in `Config.h` (prior to the planned v1.0 release).

# PC Mini IPMI Rev M: first-boot unlocked default

## Confirmed issue

The Rev L GPIO11 test firmware loaded its `ipmi-thermal` NVS namespace with
`Preferences.begin("ipmi-thermal", true)`. On a newly erased ESP32, an NVS
READONLY open fails if the namespace is absent, causing
`psuTripStorageFailed=true`, `psuTripRequested()==true`, GPIO10 HIGH, and
blocking the physical case power input when the PC is off.

## Change

The NVS namespace is now opened **read-write** when loading the state.
Arduino Preferences creates a missing namespace in this mode without clearing
existing keys. Fresh new boards therefore read `manualLock=false` and
`latched=false`; `psuTripRequested()` is false and GPIO10 LOW. Existing saved
manual/thermal locks remain persisted and are restored on every restart.
A genuine failure to open the namespace still asserts the safety lock.

This is intentionally only a one-line behavior change plus a comment and
firmware version label: 0.4.5-revm-boot-test. No NVS key format changed.

## Validation

- `python3 tests/first_boot_pc_lock_test.py`: new namespace, restart,
  persisted manual/thermal locks, older namespace without keys, and failed NVS.
- `python3 tests/psu_trip_boot_sequence_test.py`: state load precedes GPIO10
  configuration, and output latch is primed before output enable.
- `python3 tests/psu_trip_boot_model_test.py`: GPIO10 output model.
- `g++` native tests can be run separately.

This is source code only. Compile with the correct ESP32-S3 board/core and
flash by USB **before** connecting Rev M in GPIO-controlled power mode.
ESP32 physical startup/standby, actual relay polarity and motherboard
PLED-dependent case-button behavior still require bench tests.

The fix does not erase a previously saved PC Lock, including if the board is
reflashed without erasing NVS. To test genuine first boot, use a spare board
or clear NVS intentionally; do not wipe NVS on a working production board.

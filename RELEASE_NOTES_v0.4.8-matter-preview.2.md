# PC Mini IPMI v0.4.8-matter-preview.2 — Alexa discovery/diagnostic preview

This is based on the previously bench-compiled v0.4.8-matter-preview. Alexa
displayed GS014 after the web interface returned; some devices appeared later
but were unusable. Our immediate restart after committed commissioning is a
plausible explanation, not a confirmed interpretation of GS014.

## Changes

- After verified commissioning completion (or retained fabric detection),
  persist the enabled preference, keep Matter running and HTTP disabled for
  a **60-second discovery grace period**. This is in addition to the existing
  five-minute commissioning timeout. It continues even if the original
  five-minute deadline passes during the grace period.
- Restart only when the existing thermal, hold, power-action and cooldown
  guards allow it. If the last fabric is removed before the restart, clear
  the preference and follow web-only recovery instead.
- Dashboard waits up to seven minutes after its initial ten-second delay,
  retaining the pairing code and displaying the grace-period explanation.
- USB logs include timestamped public SDK events, secure session creation,
  fail-safe expiry, successful fabric commit, retained-fabric check, BLE
  memory release, heap readings, discovery countdown and normal boot.
- ESP-IDF/CHIP SDK text through the ESP logging callback is captured during
  Matter commissioning/settling and the first minute of a normal paired
  stack startup. Selected Matter-related SDK tags request debug verbosity;
  the original sink and tag levels are restored thereafter. A fixed 1,536 B
  buffer reserves space for public event messages, drops entries if the host
  falls behind, and reports overflow. SDK lines may be truncated. This is
  a best-effort trace of logs present in the compiled SDK, not an exhaustive
  decrypted packet capture. No application-side pairing PIN is included in
  the new trace, but SDK messages may contain setup information/identifiers.
- Temporary compile-time `ENABLE_MATTER_SERIAL_TRACE` defaults to true for
  this diagnostic preview. Set false for non-diagnostic builds.
- No changes to board, remote power enable flags, Matter endpoint topology,
  stored formats, web-only default or flashing partition scheme.

## Test this build

1. Compile and upload as before, retaining the 4 MB no_fs partition layout,
   Arduino-ESP32 3.3.12 and Wi-Fi/NVS configuration. Use a different build
   output directory or replace the previous output so it cannot be mistaken
   for this firmware. Confirm version `0.4.8-matter-preview.2`.
2. Use the dashboard's **Remove all Matter pairings** while Matter is active
   to remove the previous incomplete test fabric; remove the stale Alexa
   devices if they are present. Do not erase the whole ESP32 flash. If Matter
   is disabled with a retained fabric, restore Matter first. Existing
   non-Matter settings should remain.
3. Open USB serial (115200 baud), enable timestamps, and start capturing.
   Keep the Serial Monitor open when testing; USB may disconnect/reconnect
   during restart. Start pairing in Wi-Fi-only mode and enter the newly
   generated code in Alexa. Do not share the pairing code or password.
4. Expected sequence: commissioning session / secure session; fabric commit
   and CommissioningComplete (the exact callback order depends on the SDK);
   confirmation and 60-second countdown with HTTP offline; normal paired
   restart; HTTP restored. Check if Alexa now completes discovery.
5. If Alexa errors again, record where the error lands in the countdown and
   capture the logs from the pairing boot through the second boot. In
   particular look for fail-safe expiry, fabric removal, session errors, IP
   changes, heap depletion or trace overflow. Send WIFI? after the web
   interface returns. If Alexa shows devices but controls fail, verify
   whether it reports device unresponsive versus a refused command. This
   source retains the prior default-disabled power output flags; do not enable
   them until the bench rig and safety configuration have been checked.
6. If SDK text is sparse, an Arduino build with `CoreDebugLevel=debug` can
   expose additional Arduino core log statements, but may exceed the flash
   partition. It does not rebuild all precompiled ESP-Matter/CHIP libraries.
   Start with the usual build and check the application's trace first.

## Verification

Native C++ and JS/Python portable tests exercise the new timer across the
five-minute deadline and millis rollover, safe restart, unexpected fabric
loss, buffer overflow/reserved capacity, public event labels, SDK log sink
restoration and browser wait period. Pinned 3.3.12 event enum names verified
against Matter.h. The logging sink test uses a mocked ESP-IDF log API.
The exact ESP32 compile/link, flash size, USB trace throughput and Alexa
interoperability still need bench validation. No binary is included; do not
publish the web-flasher firmware until a real build and successful pairing
test are complete.

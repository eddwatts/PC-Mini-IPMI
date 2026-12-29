# PC Mini IPMI v0.4.8-matter-preview.3 — in-place Matter + NVS maintenance

The user bench-tested preview.2 on the 4 MB ESP32-S3 Zero: Wi-Fi-only
commissioning succeeded without GS014, all six Alexa endpoints (including
the temperature sensors) appeared and worked, and the dashboard returned.
The measured heap was approximately 94 KB during the discovery grace,
84 KB in ready paired mode, with a 30,708-byte largest block. Its NVS
reported 481 used / 149 free / 630 total entries and 14 namespaces, with
a prior PHY calibration write error 0x1105 (NVS insufficient space).
Keep preview.2 available as the known-working fallback.

## Pairing: no second restart

- The initial confirmed reboot into the Matter-only pairing boot is unchanged.
  Matter remains disabled by default; a private pairing code is prepared
  before startup, and the five-minute timeout still returns to web-only mode.
- After the fabric is confirmed, persist the enabled preference, and keep
  the successful 60-second discovery grace. After the grace, restore the
  HTTP listener/routes on the same running Matter stack. No second
  ESP.restart(), relay cancellation, HDD sampling stop, session reset or
  re-creation of endpoints. Remote control flags and safety checks remain
  unchanged. Pairing boot state is switched to normal enabled mode in RAM.
- The new in-place path waits for Wi-Fi and at least 32 KiB free heap plus
  a 12 KiB largest block before opening HTTP. These are conservative preview
  thresholds, not a guarantee against later allocation pressure. It logs
  the deferral every ten seconds; if headroom never returns, reset manually
  into the persisted paired mode or send MATTER OFF over USB to return to
  web-only operation. A timeout, failed startup, explicit disable/reset or
  loss of the last fabric can still trigger safe recovery reboot.
- Serial trace continues for one full minute following HTTP restoration,
  including the in-place path. It remains best-effort SDK text; its fixed
  1.5 KB trace buffer and the original compile-time trace flag are retained.

## NVS diagnostics

- USB command NVS? retains used/free/total/namespaces and adds the actual
  available and reserved counts. It lists each nonempty namespace sorted by
  occupied entries (including the namespace's own entry), plus ipmi-history
  even if empty. Key counts are separate from physical entry counts since
  long strings and blobs use several entries.
- In Settings → Persistent storage (NVS), click Read NVS breakdown. This
  makes an authenticated, read-only request to GET /api/nvs; it does not
  add a background poll. Neither report reads stored values or exposes key names, passwords,
  pairing codes, cryptographic keys or fabric data.
- The bounded snapshot can report up to 32 namespaces. Empty namespaces
  other than history are not enumerated by the NVS API and are represented
  by the other/empty entry count. Concurrent CHIP storage changes can
  cause minor differences between aggregate and namespace figures.
- Power history writes/migration now budget against the SDK's available_entries
  rather than free_entries (which includes reserved space). The existing
  176-entry non-history reserve plus 16 entries of write headroom is now
  genuinely writable space, which can pause logging earlier than before.

## Clear power history

- Settings → Uptime & power history → Download CSV first if desired, then
  Clear power history and confirm. The POST /api/power-history/clear handler
  requires dashboard authentication, mutation header, explicit confirmation,
  no extra arguments and an idle control/maintenance state.
- Erase only the ipmi-history namespace's keys (old and compact records),
  not the full NVS partition. Only on a successful erase/commit is the
  in-memory history cleared. The current observed PC session, controller
  uptime, safety/config records, Wi-Fi credentials and Matter pairing are
  unaffected; no restart is required. History starts collecting future
  events again if the corrected NVS space budget permits. On erase failure
  logging is paused and the operator can retry; no unrelated namespaces
  are manipulated.
- The Settings page reloads the history and NVS breakdown after this action.
  Clearing saved history does not reset the live PC session.

## Suggested bench test

1. Compile/upload with the same ESP32-S3 4 MB no_fs layout and Arduino-ESP32
   3.3.12 core, preserving NVS. Confirm firmware version preview.3.
   Review local Config.h power-control flags before flashing if customised.
2. Test the existing retained Alexa pairing and all endpoints; take an
   NVS? reading before deleting anything. Open Settings → Persistent storage,
   compare the namespace breakdown against USB. Export history if desired.
3. Clear only power history; check NVS? again, verify Alexa still operates,
   the dashboard still works, GPIO/thermal/manual-lock settings and live
   uptime stay as before. The UI should explain if history writing remains
   paused under the new reserve.
4. For a fresh commissioning test, explicitly remove all Matter pairings
   and stale Alexa devices, then start new Wi-Fi-only pairing. The initial
   reboot still occurs. Look for "fabric confirmed", discovery countdown,
   and "HTTP restored in place; Matter sessions preserved; no reboot".
   No second ESP-ROM banner should follow success. Test all six endpoints,
   refresh dashboard/settings and monitor WIFI? heap/minimum/largest.
5. Test timeout, reset during unconfirmed pairing, and Matter disable
   independently if possible. Do not publish a web-flasher binary until
   compile/partition-size check and actual hardware validation pass.

## Validation

All 53 portable tests (40 C++, 5 Python, 8 JavaScript) passed. They cover in-place completion, low heap and Wi-Fi deferral,
retained fabrics and failure recovery, trace lifetime, NVS actual entry
accounting and privacy, history write reserve, namespace-scoped clear and
failure, browser confirmation and gzip integrity. The ESP-IDF 5.5 NVS
header signatures and available_entries member were verified against
upstream source; native tests use mock NVS/Arduino APIs.

No new binary is supplied. The exact ESP32 compile/link size, in-place
HTTP startup with real Alexa subscriptions and NVS clear on actual flash
must still be verified by the user. The existing partition layout is
unchanged.

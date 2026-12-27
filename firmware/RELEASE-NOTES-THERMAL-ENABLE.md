# PC Mini IPMI v0.4.1-thermal-enable-test - per-sensor Disabled and master switch

Experimental source release; the full ESP32-S3/Matter firmware has **not** been compiled or physically tested in this environment. Do not rely on the thermal cutoff as a certified safety protection device.

## Controls

Under **Settings > GPU power connector protection**:

- **GPU connector monitoring:** Off (default for a new installation) or On. When Off, the firmware skips both ADC readings and suppresses new temperature/fault alarms and automatic shutdown. An **already latched emergency lockout is NOT cleared or bypassed**.
- **Sensor A / Sensor B type:** Disabled (new-installation default), 100K NTC B3950 or Semitec 104GT-2 (B4267). Either sensor can be disabled independently.
- **Emergency response:** Off by default; RESET pulse then 6-second POWER hold remains an explicitly enabled experimental option. To arm it, monitoring must be enabled and at least one configured probe must be actively reading.

The master switch and per-probe choices are independent. With monitoring On and both probes Disabled, the dashboard shows **No sensors configured** without a fault; emergency cutoff cannot be armed. With monitoring On and a channel set to B3950 or 104GT-2, that probe is **expected to be fitted**: an open/shorted/invalid signal becomes a fault after a small number of samples, even if it never produced a valid sample after boot. A configured probe disconnected after working also reports a fault. Disabled channels are never sampled.

The dashboard distinguishes **Monitoring off**, **Disabled** (channel), **Checking sensor**, **Sensor fault**, **Active** and **No sensors configured**. Warnings have lower priority than the persisted thermal emergency lockout, which keeps power-on gated and the fault Morse indication active until manually cleared under the existing cool/off verification rules.

## NVS and backup compatibility

The `ipmi-thermal/settings` record remains **12 bytes**. Its previous `autoShutdown` byte is now interpreted as two flags: bit 0 = automatic shutdown armed, bit 1 = monitoring disabled. Previously stored 0/1 values continue to mean monitoring enabled and preserve the old automatic-shutdown setting. The two sensor-type bytes now accept `0=B3950`, `1=104GT-2`, `2=Disabled`. No partition modification or NVS erase is required.

**Important upgrade behaviour:** existing stored probes in the older format remain configured; an unwired channel can therefore report **Sensor fault** until you explicitly set its type to **Disabled**, or turn off monitoring. This is intentional: previously configured protection should not silently stop guarding an input.

Backup export format is **JSON v5** with `protection_enabled` in addition to the previous eight thermal fields. Import supports v2/v3 (thermal unchanged), v4 (monitoring enabled by legacy convention) and v5. As before, an imported backup cannot silently arm emergency shutdown on a controller where it was not already armed.

If you revert to older firmware after saving a Disabled sensor type, it may reject the thermal settings record and fall back to defaults. Verify all thermal settings and leave emergency shutdown disabled after rollback.

## Testing

- 30 native C++ tests passed; 7 Node/JavaScript browser tests passed.
- Tests cover new-install defaults, old 0/1 NVS flags, master-off behaviour, A-only/B-only configurations, both sensors disabled, configured but missing probes, disconnect and short faults, thermal shutdown guards, API persistence, v5 backup roundtrip and v2/v3/v4 import compatibility.
- Gzip web assets regenerated with `tools/embed_web_gzip.py`. All 3 compressed arrays were checked byte-for-byte against their HTML sources.
- Full Arduino `esp32:esp32:esp32s3` compile, hardware ADC measurements, LED signals and motherboard shutdown behaviour require testing on the real board. Use the existing `FlashSize=4M,PartitionScheme=no_fs` layout; **never erase flash** when preserving NVS and Matter pairing.

## Electrical note

Fit the pull-up resistor for any **enabled** probe. An unused input can be set to Disabled; with monitoring switched Off, the ADC inputs are left unused. Never insert bare thermistors into live GPU connector contacts, and do not assume an external temperature sensor can detect a localised connector hotspot in time to prevent damage.

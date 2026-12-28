# Mini IPMI v0.4.7 preview — read-only cable temperatures and faults

The Windows sensor service verifies the Mini IPMI USB CDC identity and requests `THERMAL_DATA?` every sample interval (1 second in the latest EcoQoS service default). Response:

```
MINI_IPMI_CABLES|V:1|A:530|B:330
MINI_IPMI_CABLES|V:1|A:-2|B:330
```

**Values are tenths of °C**. `-1` means absent/disabled/not yet stable; `-2` means a configured sensor fault, including an open circuit. Version-1 USB framing is unchanged; the newer service maps faults into an optional E7 fault bit (byte 8). Displays with older firmware ignore the fault extension, so they must also be upgraded to show `A FAULT` in red.

The controller checks both probes every 500 milliseconds independently of USB and Windows. After a sensor that was active at or above the configured warning temperature fails for three readings (~1.5 seconds), the controller marks it critical. This *only requests a shutdown* when the user has explicitly enabled/armed automatic thermal cutoff and the safety relay/PLED conditions are met. The external PSU-trip relay, wiring and cutoff actions still require hardware validation.

New firmware defaults to 0.3 °C/s sustained rise warning and measures trends over 5-second and 30-second windows (no auto-shutdown from rise alone). **Existing NVS rise thresholds are preserved**; an old 2 °C/s setting needs an explicit change (`rise_tenths=3`) to receive the new sensitivity. The NVS settings record remains 12 bytes, compatible with older firmware.

A/B temperature imbalance is a *screen-only advisory alert*, not part of the controller shutdown logic. Physical thermistors are not a certified overcurrent or connector-fire protection system. Exercise the fault and shutdown paths on a bench before installation.

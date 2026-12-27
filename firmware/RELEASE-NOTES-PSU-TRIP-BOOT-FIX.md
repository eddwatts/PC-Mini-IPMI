# Rev L GPIO10 persisted-trip startup fix

**Problem:** On Arduino-ESP32 3.x, `digitalWrite(GPIO10, HIGH)` does not work until `pinMode(GPIO10, OUTPUT)` has registered GPIO ownership. The previous startup order read the saved lock/thermal latch from NVS correctly but did not assert the physical output, so status could report `psu_trip:true` while the relay remained released.

**Fix:** After loading NVS, prime `GPIO_OUT_W1TS_REG` (trip asserted) or `GPIO_OUT_W1TC_REG` (not asserted), call `pinMode(10, OUTPUT)`, then `applyPsuTrip()` to make the final logical level explicit. The register writes only affect GPIO10; the PC POWER/RESET pin output masks are unchanged. No NVS schema/UI changes.

**Limitation:** The existing 10k pulldown and energise-to-lock relay make reset/power-loss fail-open until the ESP32 restores the output; software cannot maintain a lock across the reset interval. Do not present this as a safety-rated thermal interlock. Verify on Rev L hardware before relying on the behaviour.

**Verification:** Source-order regression checks and native project regression tests only. Full ESP32 Arduino compilation and electrical verification must be performed on the actual target.

# Five-gauge dashboard update (visual only)

The dashboard now has five top gauges:

1. CPU temperature (Scarab)
2. GPU temperature (Scarab)
3. GPU cable temperature (ESP32 thermistor monitoring)
4. CPU utilisation (Scarab)
5. GPU utilisation (Scarab)

The cable gauge sits beside GPU temperature. Its main value is the **highest valid active reading** from sensors A and B; a compact A/B line below the arc displays both probe temperatures when connected. With one probe it identifies the unused channel. The gauge follows thermal warning and critical alarm colouring and shows **Off**, **N/A**, or **FAULT** when appropriate. Cable readings remain available when Scarab is disconnected. The existing detailed thermal-monitoring section is retained.

Layout is five columns on large screens, three on medium screens and two on smaller devices. The feature uses the existing `/api/status` JSON fields and does not change firmware runtime logic, sensor detection, auto-shutdown, GPIO, Matter endpoints, settings or NVS data.

The dashboard source is `web/Dashboard.html`, and `MiniIPMIMatter/Dashboard.h` is regenerated gzip data. Regenerate all three bundled gzip headers with `python tools/embed_web_gzip.py`. The five-gauge standalone preview uses simulated data only and does not send power commands.

Validation: all seven JavaScript test scripts pass; `tests/gzip_assets_test.py` confirms all embedded pages round-trip byte-for-byte; desktop dashboard rendered in Chromium. Full Arduino/Matter compilation and hardware testing remain to be done.

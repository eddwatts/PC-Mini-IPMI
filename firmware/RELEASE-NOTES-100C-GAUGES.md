# 100°C top temperature gauge scales

The CPU temperature, GPU temperature and GPU cable temperature gauges in the five-gauge dashboard all now show **0-100°C** instead of using a 0-120°C scale for CPU/GPU. The two utilization gauges remain 0-100%.

This is a dashboard-only change (`web/Dashboard.html` and its generated gzip header `MiniIPMIMatter/Dashboard.h`). The GPU cable warning/shutdown thresholds, sensor conversion and monitoring, Matter, GPIO, NVS and all firmware control logic are unchanged. The CPU/GPU ten-minute historical sparkline retains its previous 120°C plot scaling, since this revision changes top gauges only.

The preview files are updated to the same five-gauge layout. Run `python tools/embed_web_gzip.py` after editing the HTML; then run the gzip and browser tests.

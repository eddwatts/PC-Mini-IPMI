# PC Mini IPMI v0.4.7-webfix-preview (diagnostic source)

Based on the uploaded v0.4.7-preview.1 repository, with no new firmware binary.

## Reported fault

On the 4 MB, no-PSRAM ESP32-S3 Zero, an authenticated request to the
dashboard returned HTTP 200 with Content-Encoding: gzip and a 9,984-byte
Content-Length, but timed out with zero body bytes received. Pings stopped
while USB HELLO messages continued. Idle Wi-Fi and unauthenticated HTTP
were functioning. The settings page also loaded incompletely.

The dashboard is a static, precompressed 9,984-byte flash asset; no
settings are read in its serving handler. The existing code passed the
whole asset to WebServer::send_P. The precise on-device cause (TCP/Wi-Fi
buffers, heap pressure, driver behaviour, etc.) has not been established.

## Changes

- Keep all dashboard, settings and setup HTML/CSS/JS and gzip bytes unchanged.
- Keep the same HTTP status, MIME, security/authentication and Content-Length,
  including the setup-AP-only restrictions.
- Send page bodies using the same accepted TCP connection with a 512-byte
  RAM buffer, nonblocking socket sends and a 4 ms pause between attempts.
- Respect the actual number of bytes accepted, retry transient buffer
  pressure, and close a failed/truncated connection. Cap the body retry
  loop at two seconds (assuming the network stack itself remains responsive).
  Header transmission is still via Arduino WebServer.
- Log free/minimum/largest heap, accepted bytes, transient retry count,
  last errno and elapsed time for each gzip page. "queued" means the socket
  accepted bytes, not that the browser received them.
- Add authenticated GET /api/health (returns OK) and heap diagnostics to WIFI?.
- Use GzipFile for reproducible gzip header OS byte across Python versions.
- Do not change Matter, settings/NVS records, pin maps, power control,
  thermal policy, OTA partition layout or firmware defaults.

## Build and validate

Use the same Arduino-ESP32 3.3.12 and 4 MB no_fs settings as before.
From the repository's firmware directory (Windows PowerShell):

```powershell
$fqbn = "esp32:esp32:esp32s3:CDCOnBoot=cdc,USBMode=hwcdc,FlashSize=4M,FlashMode=dio,PartitionScheme=no_fs"
$build = Join-Path $env:TEMP "PC-Mini-IPMI-WebFix"
arduino-cli compile --fqbn $fqbn --warnings all --output-dir $build MiniIPMIMatter
# Only after a successful compile; close serial monitor, replace COM5 as needed.
arduino-cli upload -p COM5 --fqbn $fqbn --input-dir $build MiniIPMIMatter
```

Test on a disconnected/bench ESP32-S3 Zero first. Do not erase the entire flash
or alter partitions if existing Wi-Fi and configuration should be retained.
This build does not intentionally migrate stored settings.

On USB serial at 115200, check that the HELLO identifies itself as
0.4.7-webfix-preview. Send WIFI? for IP and heap figures. Start a continuous
ping, then run (replace the address and username as necessary):

```powershell
curl.exe --fail --max-time 10 -u admin http://192.168.1.197/api/health
curl.exe --fail --max-time 10 -u admin http://192.168.1.197/ -o dashboard.gz
curl.exe --fail --max-time 10 -u admin http://192.168.1.197/settings -o settings.gz
(Get-Item .\dashboard.gz).Length
(Get-Item .\settings.gz).Length
```

Curl prompts separately for the password. Without --compressed, the expected
body sizes are 9984 and 14739 bytes (setup asset 2005 bytes). A successful
body queue is only an intermediate diagnostic; verify exact received sizes,
normal browser loading, complete settings, sustained pings, setup mode,
Matter and a repeat refresh test. Share the new [WEB] lines if it still
fails; do not share an Authorization header or password. A working ping and
health response but a stalled body points to transmission, not settings
retrieval. If body writes still hang, use the logs and consider a separate
build with ENABLE_MATTER set false in Config.h as a controlled comparison.

## Validation status

All 35 native C++ tests (including transfer/timeout checks and mocked actual socket wrapper),
gzip integrity/guard checks, portable firmware suite and seven JS page tests
have passed. Arduino-ESP32 3.3.12 is not installed in the execution environment:
the target compile/link, firmware size, on-device Wi-Fi and electrical safety
have not been verified. This is a source-only diagnostic candidate, not a
validated public firmware release.

> **Current preview.7 — PCB presets and live hardware diagnostics:** Rev M/N defaults on new installations only; existing GPIO assignments, Wi-Fi, Matter and history retained. The single-app USB update layout is unchanged. [Build, update and hardware test instructions](../RELEASE_NOTES_v0.4.8-matter-preview.7.md).

# Windows sensor service bridge (experimental v0.4.2)

> **Historical preview.5:** Optional PSRAM allocation and memory/firmware diagnostics. Existing preview.4 devices retain the same layout and can update via app-only OTA. Select QSPI PSRAM only on appropriate hardware; boards without PSRAM use the same source with PSRAM disabled. [Build and test notes](../RELEASE_NOTES_v0.4.8-matter-preview.5.md).

> **Historical preview.4 storage layout:** Existing stock-layout 4 MB devices must use the [one-time USB migration](../RELEASE_NOTES_v0.4.8-matter-preview.4.md) before ordinary upload to preserve settings, Wi-Fi and Matter. Fresh installs use the new sketch partition table; subsequent OTA on the migrated layout is unchanged.

This source adds `MINI_IPMI?` identity detection for the companion Windows
EmojiPad Sensor Service bridge. USB descriptor mode remains unchanged;
`WHO_ARE_YOU?` and the Scarab-compatible telemetry format are retained.
See [RELEASE-NOTES-USB-SENSOR-SERVICE.md](RELEASE-NOTES-USB-SENSOR-SERVICE.md)
and `EmojiPadSensorService/README-MINI-IPMI.md` in the combined package.

---

# GPU connector monitoring master switch and optional inputs (v0.4.1 test)

Both thermistor dropdowns now include **Disabled**, and a master **GPU connector monitoring** Off/On selector controls all sensing and warnings. A configured but missing sensor is a fault; a Disabled sensor is ignored. Default new installations have monitoring and both channels disabled. Existing configured sensors remain configured until explicitly changed. JSON backups are now v5 and the source retains the same 12-byte NVS record. See [RELEASE-NOTES-THERMAL-ENABLE.md](RELEASE-NOTES-THERMAL-ENABLE.md).

---

# Thermistor sensor-type selection (v0.4.0 test)

The GPU connector protection section now lets **Sensor A** and **Sensor B** independently choose **100K NTC B3950** or **Semitec 104GT-2 (B4267)**. Both use the existing 100K pull-up wiring; unconnected sensors are still detected automatically. The types, thresholds and GPIOs are included in new JSON v4 backups, while older backups remain importable. No NVS erase is required, and emergency shutdown remains disabled by default. See [RELEASE-NOTES-THERMISTOR-TYPES.md](RELEASE-NOTES-THERMISTOR-TYPES.md).

# GPU thermal shutdown Morse code (experimental v0.3.8-morse-test)

When the GPU thermal shutdown latch is active **and PLED confirms the PC is off**, both RGB LEDs flash **GPU FAULT** in red Morse code at the configured PC-on brightness until manually acknowledged. Normal emergency flashing remains active during the reset-then-power-hold action. No new NVS writes or Matter endpoints are needed. See [RELEASE-NOTES-GPU-FAULT-MORSE.md](RELEASE-NOTES-GPU-FAULT-MORSE.md). The cutoff remains disabled by default.

---

# Dual NTC GPU connector temperature monitoring (experimental v0.3.8)

This source package adds two optional 100K B3950 NTC inputs, automatic probe presence detection, LED warnings and an opt-in experimental RESET-then-FORCE-OFF sequence. **Auto shutdown is OFF by default.** Read [RELEASE-NOTES-DUAL-NTC.md](RELEASE-NOTES-DUAL-NTC.md) for full wiring, safety limitations and validation steps.

---

> **NVS reliability fix (v0.3.7-rc2 source):** 64 power-history events now use eight compact NVS chunks rather than 64 separate keys, with free-space protection for Matter/password settings, automatic legacy-history migration, and USB serial `NVS?` diagnostics. Gzip assets regenerated. See [RELEASE-NOTES-NVS-HISTORY.md](RELEASE-NOTES-NVS-HISTORY.md).

> **Forgot the web password?** New USB-only recovery: flash this revision without erasing NVS, then send `PASSWORD RESET` and the returned one-time `PASSWORD CONFIRM` command over native USB serial. See [PASSWORD-RECOVERY.md](PASSWORD-RECOVERY.md).

> **Current LED design:** Both physical WS2812 outputs always run and share one PC-on/off brightness pair. Configure the GPIOs and colour ordering separately under **Power / status LEDs**. Older enable/brightness fields are retained only for reading NVS records. See [RELEASE-NOTES-SHARED-LEDS.md](RELEASE-NOTES-SHARED-LEDS.md) for the current API and behaviour.

> **Matter Identify added (source only):** An Identify request from a compatible Matter controller temporarily flashes both status LEDs white/off, then restores normal colours and brightness. See [RELEASE-NOTES-MATTER-IDENTIFY.md](RELEASE-NOTES-MATTER-IDENTIFY.md) for behaviour, safety priority and testing.

> **Matter commissioning preview:** See [v0.4.8 release notes](../RELEASE_NOTES_v0.4.8-matter-preview.md) for default-off startup, private manual codes, Wi-Fi-only pairing, the five-minute window and recovery.

> **Web transfer diagnostic preview:** The static gzip pages now use small paced nonblocking TCP writes with a bounded body retry loop and serial heap/transfer counters. See [webfix preview release notes](../RELEASE_NOTES_v0.4.7-webfix-preview.md). This is source-only and requires ESP32 build and bench validation.

> **New firmware-size optimisation:** The dashboard, settings and setup pages are now gzip-compressed in flash (46,731 fewer embedded asset bytes). Editable originals live under `web/`; see [RELEASE-NOTES-GZIP-OPTIMISATION.md](RELEASE-NOTES-GZIP-OPTIMISATION.md). Generated Arduino headers are included, so Python is not required just to compile. This revision is **not** hardware-compiled here.

> **Newest source additions:** see [RELEASE-NOTES-CONFIG-HISTORY.md](RELEASE-NOTES-CONFIG-HISTORY.md) for JSON settings backup/import, persisted PC power history and CSV export.

> **Status-colour update:** The latest modern settings page now includes nine independently configurable status colours, applied across both LEDs, the status API/dashboard and Matter; see `RELEASE-NOTES-STATUS-COLOURS.md`. This is source-only, not a compiled ESP32 binary.

> **New source-only web UI update:** See [RELEASE-NOTES-MODERN-SETTINGS.md](RELEASE-NOTES-MODERN-SETTINGS.md). The original v0.3.6 compiled binaries are not included or replaced; use the sketch build workflow, not native `idf.py`, for this package.

# PC Mini IPMI — ESP32-S3 Matter firmware v0.3.6

This is the ESP32-S3 version, using Matter over Wi-Fi instead of Hue emulation.
It retains Scarab USB telemetry, the local dashboard, PLED/HDD inputs and front-panel
power controls. Original Pico firmware remains a separate build: do not flash a
Pico binary on an ESP32 or reuse its physical pin numbers.

**Already running v0.3.2–v0.3.5? Read UPDATE.md and install the application image through the dashboard.**

## What is exposed through Matter

| Logical device | Matter model | Behaviour |
| --- | --- | --- |
| Gaming PC / PC Power | On/off plug | ON requests a short power-button press when PLED is stable off; OFF requests a short press when stable on |
| PC Reset | On/off plug used as a momentary control | ON presses reset for 300 ms; OFF does nothing |
| PC Force Off | On/off plug used as a momentary control | ON holds power for 6 seconds; OFF does nothing |
| CPU temperature | Temperature sensor | Scarab CPU temperature in Celsius |
| GPU temperature | Temperature sensor | Scarab GPU temperature in Celsius |
| PC Status | RGB colour light, information only | Reports the shared status colour; controller commands are rejected |

Reset and force-off require stable PLED ON. All controls share the 30-second
cooldown. Repeated recovery commands during a pulse/cooldown are rejected.
Recovery controls report OFF again after the output pulse; an OFF command does
not cancel an accepted six-second hold. A command delayed in the local queue
for more than two seconds is discarded rather than executed later.

Power reports the last stable PLED on/off reading, independent of Scarab. The
first unwired pull-up reading is OFF. Settling/blinking/unknown PLED blocks new
commands. Off and sleep cannot always be distinguished by the motherboard LED.
Turning ON a PC already sensed ON does not press its button again.

Both temperature sensors start with a nullable/unavailable measurement. Missing
sensors or telemetry older than ten seconds publish Matter null, rather than a
fabricated zero or old temperature. Alexa may take time to refresh or display
unavailability. CPU/GPU utilisation, RAM/VRAM, network rates and HDD LED duty
cycle remain in the web dashboard; they have no dedicated Alexa endpoints here.

**All physical outputs ship disabled:** `ENABLE_POWER_CONTROL = false` and
`ENABLE_MATTER_POWER_CONTROL = false`. Matter pairing and sensors can be tested
before the optocouplers arrive. PLED and HDD sensing are enabled by default.

## Recovery from the v0.3.1 post-setup boot loop

Start with **RECOVER.md** if the existing board repeatedly reports
`assert failed: esp_netif_create_default_wifi_sta` after saving its Wi-Fi setup.
v0.3.1 started Matter first; Arduino Wi-Fi then attempted to create a second
`WIFI_STA_DEF` interface. v0.3.2 initialises Arduino station mode before creating
Matter endpoints/starting Matter, and begins the configured Wi-Fi connection
before Matter startup. Current builds require the independent Wi-Fi setup;
Matter is deferred until the requested station connection has usable IPv6.
If Arduino station initialisation fails, Matter stays deferred and setup is tried
instead. Normal startup does not wait indefinitely for Wi-Fi connectivity.

The provided **application-only** image can recover this initial v0.3.1/app0
installation over USB at **0x10000**, retaining NVS, setup details and partitions.
The full first-flash image at 0x0 resets them. Avoid erase-all and full-flash images
when preserving the setup you just entered. Recovery on other layouts or a board
running an OTA app1 slot needs its actual active partition identified first.

## Ready-made images and first-boot setup

Start with the current preview.6 notes and **QUICKSTART.md**. This source bundle contains no prebuilt binaries. Compile and stage the verified full-flash and application-only images with the supplied tools. Default RGB is GPIO21, GRB, low brightness 16/255.

After the first flash, the controller starts a WPA2-protected setup access point
and blinks white. Close Scarab, open Serial Monitor at 115200, select newline, and
send **SETUP?**. It prints the setup SSID, random 16-character password and URL.
Connect to that Wi-Fi, open the URL and enter 2.4 GHz Wi-Fi plus your new dashboard
login and PC name. The firmware checks lengths, rejects malformed/duplicate fields, saves one
versioned NVS credential blob and restarts. Your home Wi-Fi password may be empty
for an open network, otherwise use 8–63 characters. The dashboard password needs
12–96 printable characters. The setup password stays the same over reboots while
its stored key survives; full erase generates a new one.

Matter is disabled on the following boot unless it was previously enabled and
paired. It remains separate from the USB Scarab protocol. Use the dashboard
Matter integration panel to prepare a code and start a one-shot pairing boot.

**Changing Wi-Fi later:** close Scarab and send **SETUP** over USB. This reserves
maintenance, holds outputs off and restarts into setup mode. Reopen Serial Monitor
and send SETUP? again. The web form now requires the existing dashboard login;
setup Wi-Fi alone cannot replace a configured login. Recovery mode persists until
the form is saved successfully. Matter remains paused during setup, protecting
this connection from station/commissioning mode changes. Wrong Wi-Fi credentials
do not silently erase your settings or open a public access point.

Setup routes accept clients only through the controller's setup Wi-Fi interface.
Saving also requires the app request header and explicit restart confirmation.
Network/login secrets are stored in ordinary NVS; flash encryption is not enabled.
Only SETUP? deliberately prints the setup-network key; WIFI? does not print secrets.
There is no automatic captive-portal redirect: enter the printed URL manually.
If you forget the existing dashboard password, a full erase/reflash resets it and
also deletes GPIO settings and Matter pairing. Use this only when resetting the
controller is intended.

## Build from source and first USB upload

Target: **ESP32-S3**, with at least **4 MB flash**. The C6 has not been targeted or
compiled in this package. No PSRAM is required by the build; actual runtime
memory during pairing still needs testing on your board.

1. Add Espressif's board index in Arduino IDE Preferences:

   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`

2. Install **esp32 by Espressif Systems 3.3.12**, the version used for validation.
   Matter is included; do not install a third-party Hue library.
3. Open **MiniIPMIMatter/MiniIPMIMatter.ino** and retain its header files.
4. Select **ESP32S3 Dev Module**. Use **USB Mode: Hardware CDC and JTAG** and
   **USB CDC On Boot: Enabled**. Connect the board's native USB/data port for
   Scarab; a separate UART/USB bridge port may be present on your board.
5. Select **Flash Mode: DIO 80MHz**, **Flash Size: 4MB** and **Partition Scheme: Huge APP**.
   The sketch-specific partitions.csv defines the real 3,968 KiB factory app;
   use the explicit upload.maximum_size override in the current release notes.
   The initial layout change is a USB migration, not an app-only upload.
6. Leave **PSRAM: Disabled** for the first build. If enabled later, match QSPI/OPI
   to the exact module. Incorrect PSRAM or flash-mode settings can prevent boot.
7. Leave the credential placeholders for first-boot web setup, or set valid Wi-Fi
   and web credentials in Config.h to bypass it in a custom build. Saved NVS
   credentials take precedence. Leave both control-enable flags false while testing.
8. For a configured board, follow the exact-layout migration or single-app update in the current notes. A fresh board may be full-flashed. Never erase a configured board to update. If needed, hold BOOT and tap RESET to enter bootloader.

The initial GPIO assignments are 4/5/6/7, with the S3 Zero RGB preset. Once the
dashboard is reachable, use **Hardware & controller → Configure PC name, GPIO pins & onboard
RGB LED**, or open `/settings`, to match your board. Check that the exact board
exposes your chosen GPIOs and does not use them for another peripheral before wiring.
Do not select the old Pico board or reuse its BOOTSEL process.

## Wi-Fi and Matter pairing

Since v0.4.8-matter-preview the controller does not start Matter automatically
on fresh boards or upgrades without a saved enable preference. The normal web
interface and physical/USB features are independent of Matter.

1. Complete the protected Wi-Fi and dashboard login setup. Connect the
   phone/controller and Mini IPMI to the same LAN, with local IPv6 and mDNS.
2. Open the dashboard **Matter integration** panel (linked from Settings).
   Press **Prepare pairing code** and keep the 11-digit code visible. A new
   code is generated from a random valid setup PIN and discriminator; the
   preview expires after five minutes, or is replaced by another preparation.
3. Select **Wi-Fi only (recommended)** and click **Start pairing**. The
   authenticated request stores a one-time boot record. The ESP32 restarts
   with no HTTP listener, waits for Wi-Fi/IPv6 and starts the Matter stack
   with CHIPoBLE disabled. Use the displayed manual code in your Matter
   controller's on-network add-device flow.
4. If the controller app requires Bluetooth discovery, retry with
   **Bluetooth-assisted (fallback)**. The actual transport is selected
   before any Matter endpoint is created.
5. Success saves the enabled preference and restarts into ordinary paired
   operation using Wi-Fi only. The web server is opened after the retained
   fabric is confirmed and BLE-release notification (or a short bounded wait).
   On timeout or a physical reset during pairing, the consumed request is
   gone and the controller returns to web-only mode. Use USB **MATTER OFF**
   to cancel or disable without clearing saved fabric credentials.
6. Existing fabrics can be restored by starting pairing again after
   disabling; if they are already committed a second commissioning is not
   needed. To pair new controllers after an explicit reset, prepare a fresh
   code.
7. **WIFI?** reports current heap and whether Matter/HTTP are running.
   **MATTER?** reports the active one-shot pairing code and time remaining
   over USB at 115200; do not share the code. The normal dashboard also
   shows free heap and the largest available block.
8. Inspect /api/matter after pairing for actual endpoint IDs. With recovery
   exposed, creation order is power, reset, force off, CPU temperature,
   GPU temperature, then PC Status. Rename labels in Alexa if necessary.

No separate dashboard mDNS responder is created. Use the IP from WIFI? or
your router. Wi-Fi must be independently configured even if you choose
Bluetooth-assisted Matter pairing. Wi-Fi-only support is verified against
the Arduino-ESP32 3.3.12 source API, but actual phone/hub interoperability
and RAM performance require bench testing.

This is a development Matter device using the core's development attestation
credentials, not a certified product. The user confirmed v0.3.2 commissioning, three plug endpoints and both temperature
sensors in Alexa. The new sixth RGB endpoint and its reporting need board testing. If Alexa rejects development credentials,
record the exact error; a compiled firmware is not proof of commissioning support.
Changing the endpoint topology (for example EXPOSE_MATTER_RECOVERY) can require
removing/re-pairing the device. No cloud skill or port forwarding is implemented.

## Saved PC / Matter name

Set **PC / Matter device name** on the first-boot setup page before commissioning.
For an existing controller, open **Hardware & controller → Configure PC name,
GPIO pins & onboard RGB LED**, or `/settings`. The name form has its own **Save
name & restart** button, so naming does not resave GPIO assignments.

Names allow 1–32 UTF-8 bytes, including accents and curly apostrophes. Empty names,
leading/trailing spaces, controls and malformed UTF-8 are rejected. The name is
supplied to Matter Basic Information NodeLabel before Matter starts and used for
the dashboard heading, browser title and `/api/status` device field. The default
is Gaming PC (or MATTER_DEVICE_NAME in a custom source build).

For two PCs, choose different names such as Edd Gaming PC and Office PC before
pairing each controller. Matter carries the overall name; Alexa decides how to
use it. Its group/container name may use this value, but individual plug/sensor
labels can remain generic. A controller already paired in Alexa may keep its old
name until manually renamed or removed and paired again. Saving a firmware name
restarts the ESP32 but does not automatically remove any Matter pairing.

The validated name is saved with Wi-Fi/login in one versioned NVS blob. Existing
232-byte network records from v0.3.2–v0.3.4 load with the default name and retain
credentials. A save writes the new 272-byte named record. GPIO records, setup key
and recovery-mode marker are independent and retained. Matter-only reset retains
this application record and therefore the configured name. The new record format
is not understood by older firmware; downgrading after a name/setup save requires
network setup again. Ordinary later updates retain it.

Name saves require the existing dashboard login and confirmed app request, refuse
setup/busy/OTA/cooldown/queued-action states, and retain the active name until
restart. A failed storage write releases maintenance and resumes HDD sampling.
Compiled/BLE-only configurations need independent Wi-Fi/login details before
using this save path. There is no automatic uniqueness check across your LAN.
The Scarab USB protocol identity and network hostname are unchanged.

## Dashboard status LED

The **ESP32-S3 controller** card has a small coloured dot immediately left of
Online. It consumes the exact same status_rgb array as the shared physical/Matter
status policy. A hover tooltip and accessible label give status_text. Web and
Matter indicators are steady; physical startup/connection/pairing blinks remain.

When the page cannot reach the ESP32, the dot turns **grey** and says current
status is unknown. Invalid or missing RGB also falls back to grey. It does not
pretend to know the hidden board's current colour while unreachable. During
blocking uploads or a paused browser, the page may retain its last reading until
it can refresh. Physical LED brightness affects only the pixels, not the dashboard indicator.

## Reset Matter pairing

Under **Matter integration**, choose **Remove all Matter pairings** and confirm. This removes
**all** Matter controller/fabric pairings and restarts the ESP32. It is distinct
from the PC reset plug/button and never pulses a PC output. The existing
ipmi-network (Wi-Fi, dashboard login, setup key) and ipmi-pins records remain.
The SDK resets its radio credentials; normal startup reloads ours and reconnects.
Compiled credential overrides are also supported. Independent Wi-Fi and the
web login are required. Matter will be disabled on the following boot.

The authenticated POST requires X-Mini-IPMI:1 and X-Confirm:YES. It refuses while
an action, cooldown, queued command, OTA or restart is in progress. Maintenance is
reserved atomically, outputs held LOW and HDD sampling paused. The response is
sent before a one-second delayed CHIP-task call to the SDK's decommission method.
If scheduling fails, the existing pairing remains and HDD sampling resumes;
the saved Matter preference has already been disabled for the next boot.
Do not use full erase/reflash to perform this routine pairing reset.

Remove the stale parent Gaming PC device in Alexa before resetting, then use the
new dashboard pairing details to add it again. Existing Alexa names, groups and
routines may need reassignment. All six endpoints are rebuilt in the same order.
This reset remains to be physically tested; software guards and S3 compile pass.

## Rolling request log

**Recent events** keeps the latest **32 entries** in RAM with seconds since boot;
new entries replace the oldest. It refreshes about once per second while open.
The firmware uses a short critical section for both writers and copied snapshots,
so web reads and Matter callbacks cannot produce a partially written entry.

Accepted Web/Matter PC requests show their programmed button duration. Web
refusals show their reason. Matter logs queue admission or refusal, execution,
no-change requests, and ignored recovery OFF commands. Reasons include locked
outputs, busy/cooldown/maintenance, stale state and uncertain PLED. Internal
Matter attribute publication does not generate command entries. A logged accepted
request is not confirmation that the PC responded; check the PLED separately.
The physical case button cannot be distinguished from other PC activity because
there is no separate case-button input wired to this controller.

Wi-Fi, telemetry transitions, PLED changes, Matter pairing state, pairing reset
requests and OTA events are also recorded. The log clears on every controller
restart, including pairing reset; the new boot reports whether Matter pairing is
restored or ready. Log history is not written to flash and contains no passwords
or pairing codes. Authenticated `/api/events` returns oldest-to-newest; the page
displays newest first. No clear-log or logging configuration is required.

## GPIO configuration and onboard WS2812 feedback

The authenticated `/settings` page sets power/reset outputs, PLED/HDD inputs,
the onboard and external RGB data GPIOs and GRB/RGB colour ordering, and two
shared brightness settings (PC-on and PC-off, each 0–64). Both LED outputs run
regardless of the old enabled flags. Values
are ESP32 GPIO numbers, not physical header positions. Use the same login as the
dashboard. Wi-Fi/login use the first-boot setup page or optional Config.h overrides.

| Preset | Initial power/reset/PLED/HDD GPIOs | RGB default |
| --- | --- | --- |
| Waveshare ESP32-S3 Zero | 4 / 5 / 6 / 7 | 21, documented by Waveshare |
| ESP32-S3 Super Mini — verify variant | 4 / 5 / 6 / 7 | 48, provisional; verify your exact board |
| Custom ESP32-S3 | 4 / 5 / 6 / 7 | 21, editable |

Selecting a preset resets the four roles and RGB pin to those defaults. The two
named presets offer a conservative common header subset: GPIO1, 2 and 4–18.
Custom also permits GPIO21, 38–42, 47 and 48. This is a firmware allowlist, not a
promise that every pin is exposed on every board. Super Mini is not a single
manufacturer-specific design; inspect your seller's schematic and pin labels.
The RGB data pin is editable independently of the preset.

The server validates every save, rejects duplicate active roles and malformed
fields, and excludes native USB GPIO19/20, flash/PSRAM GPIO26–37, strap pins
0/3/45/46, boot UART43/44 and nonexistent S3 GPIOs. Hardware control supports both
GPIO register banks, including custom assignments above GPIO31. Disabling onboard RGB
allows reuse of its configured pin for another role in Custom; external feedback
may not use that configured onboard RGB pin. Avoid reusing a physically attached
RGB pin for a PC switch output.

**Save & restart controller** commits a versioned NVS blob and restarts after one
second. Current pins remain unchanged until restart; no live GPIO remapping.
Outputs are held LOW, HDD sampling pauses, and Matter commands are blocked while
saving. Saving is rejected during an output pulse, its cooldown, a queued Matter
command or OTA. Storage errors retain the active map; invalid stored records fall
back to the Zero defaults. Normal restart/OTA preserves settings and Matter
pairing. Full erase removes both. Disconnect the motherboard while initially
choosing/testing a different pin map. GPIO changes do not unlock physical outputs.

Feedback priority, highest first (setup precedes normal connection/pairing status):

| WS2812 indication | PC Status colour | Meaning |
| --- | --- | --- |
| Cyan | Cyan | Firmware update or settings restart |
| Red | Red | Power/reset action active or within three seconds of its start |
| White blink | White | First-boot or recovery setup Wi-Fi |
| Blue blink | Blue | Wi-Fi disconnected / connecting |
| Purple blink | Purple | Wi-Fi connected, Matter ready but unpaired |
| Green | Green | Fresh Scarab telemetry; Matter paired or disabled |
| Amber | Amber | PLED lit, telemetry missing or older than ten seconds |
| Blue steady | Blue | PLED unlit, no fresh telemetry: off, sleep or unwired input |
| Purple steady | Purple | PLED blinking/settling/unknown, no fresh telemetry |

Fresh telemetry takes priority over PLED because an unwired input reads OFF.
Green means telemetry is arriving; it does not prove Windows is responsive or
logged in. No status colour triggers or enables a PC action.

PC Status uses the same logical colour as the onboard LED, reported as a steady
colour. It always reports the light ON; this flag is not a PC power reading.
The physical LED retains its brief once-per-second blinks and low default
brightness 16/255. Local brightness, RGB/GRB order and disable settings do not
change the logical Matter colour. Alexa may offer ordinary bulb controls;
ON/OFF, brightness and colour commands are rejected before SDK state updates.
They cannot alter the physical LED or request any PC power/reset action.

Matter publishes at most once per second during normal operation. Alexa may
refresh more slowly. If Wi-Fi/controller power is lost, there can be no new
report: Alexa may retain the last colour or mark the light unavailable. Setup
and unpaired colours cannot be viewed through a disconnected/unpaired fabric.
Cyan is published before maintenance on a best-effort basis; short restarts or
blocking uploads can finish before Alexa displays it.

The Waveshare Zero GPIO21 mapping and original 4 MB flash / 2 MB PSRAM are from
[Waveshare's documentation](https://docs.waveshare.com/ESP32-S3-Zero). GPIO exclusions
follow [Espressif's S3 GPIO documentation](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/gpio.html).

## External case NeoPixel status LED

The optional external output drives **one RGB WS2812B/NeoPixel** on another GPIO.
It uses the same status sample and blink phase as the onboard WS2812. It remains
independent of the dashboard/Matter steady-colour reporting and all PC controls.
There is no additional Matter endpoint or change in Alexa topology.

Configure both outputs under `/settings` -> **Power / status LEDs**:
- Default external data GPIO **8**. Both outputs always transmit; an unconnected case data GPIO needs no enable switch.
- Separate RGB/GRB colour-order options for the onboard and case pixels.
- **Shared PC-on brightness** (default 16/64) and **shared PC-off brightness** (default 2/64).
- The PC-off level is selected only when PLED is confirmed off and Scarab telemetry is stale.

The two outputs send the same logical colour, encoded separately for their own
colour order but with shared brightness. They are sequential RMT transmissions on separate pins, not an
electrical wire tap or cycle-perfect duplicate waveform. Their blink colour is
sampled once per loop, so the status/blink phase matches. Only the first pixel is
addressed; RGBW/SK6812-RGBW or analogue RGB LEDs are not supported by this output.

GPIO validation rejects USB/strap/flash/reserved pins, conflicts with power/reset/
PLED/HDD, and the configured onboard RGB pin even if no external pixel is installed.
Named profiles offer the same conservative exposed-pin subset as other external
connections; choose Custom only after verifying exposure. Pin masks for PC outputs
still contain only power and reset pins, never an LED data pin.

Old 16-byte pin records retain all assignments and onboard RGB settings, with the
new external output configured on GPIO8. Saving writes the 20-byte record. Older firmware
cannot read that new record; use v0.3.6 or later after saving GPIO/LED settings.
GPIO changes still take effect only after a confirmed restart. Immediately before
that restart the old active pixels are sent black, preventing removed/disabled/
remapped pixels retaining their last colour while still powered. Disabled pins are
never touched by the feedback driver, including pins reused for another role.

For replacing the case power LED, keep the motherboard PLED optocoupler input.
The new pixel has its own power, ground and DIN wiring; it is not powered from the
PLED header. See **EXTERNAL-LED-WIRING.md** for the optional hardware connection.
The new output and settings migration need physical board testing.

## Optocoupler wiring

| Function | Default ESP32-S3 GPIO (editable in settings) | Interface direction |
| --- | --- | --- |
| Power-button output | GPIO4 | GPIO → resistor → optocoupler input LED |
| Reset-button output | GPIO5 | GPIO → resistor → optocoupler input LED |
| PLED input | GPIO6 | Motherboard LED driver → optocoupler → GPIO |
| HDD LED input | GPIO7 | Motherboard LED driver → separate optocoupler → GPIO |

For a PC817, input pins are 1 anode / 2 cathode, output pins 4 collector / 3 emitter.
Check your actual part's datasheet and package orientation.

Power: GPIO4 → series resistor → input anode; cathode → ESP32 GND. Output collector
→ motherboard PW+, emitter → PW−. Reset uses GPIO5, collector → RES+, emitter → RES−.
Keep case buttons in parallel. Fit suitable pull-downs on the output GPIOs, for
example 10 kΩ to ESP32 GND, and bench-test reset/power-up behaviour before connecting
the PC. Select LED drive current/resistance to give enough optocoupler collector
current for the switch input; do not treat a GPIO as a current-limited supply.

PLED: motherboard PLED+ → suitable resistor → optocoupler input anode; cathode →
PLED−. Output collector → GPIO6, emitter → ESP32 GND. HDD sensing uses a separate
opto across HD+/HD− with its collector → GPIO7 and emitter → ESP32 GND. Both inputs
use internal pull-ups and read LOW when lit. Motherboard LED voltage must never
be connected directly to a GPIO. Adding an optocoupler alongside the case LED
must not overload the motherboard driver.

Until wired, PLED reads off/sleep and HDD reads 0%, even while Scarab says Windows
is running. The code cannot detect disconnected optocouplers. The USB connection
may already share PC/ESP32 grounds; these interfaces do not guarantee whole-system
galvanic isolation.

HDD activity is the percentage of each measured one-second window with the light
lit, not disk utilisation/IOPS/throughput. GPIO edge interrupts count flashes;
IRQ latency, optocoupler response and flash operations can miss very short pulses.
The sample includes actual elapsed time and works independently of Scarab.

## Enable and test power control

After verifying stable PLED detection and output pulse behaviour with the
motherboard disconnected, set ENABLE_POWER_CONTROL=true. This enables the
existing authenticated web buttons. Set ENABLE_MATTER_POWER_CONTROL=true to
permit Matter power/reset/force-off commands as well. EXPOSE_MATTER_RECOVERY=true
exposes the two recovery controls; false omits them entirely.

“Alexa, turn on PC Reset” requests the reset pulse. “Turn on PC Force Off” requests
the six-second hold. Alexa uses ordinary on/off device commands, with **no web
confirmation dialog**. Keep these two devices out of general groups and routines
that switch multiple devices. Reset/force-off can lose unsaved work.

The main loop rechecks PLED and cooldown before executing each queued Matter
request. The callbacks reject locked, busy or stale-state commands; no GPIO work
is performed inside the Matter stack callback. Local attribute publication is
marked so updating sensed state cannot itself issue a hardware command. A hardware
timer releases outputs independently of HTTP and the application loop. Interrupts
may be deferred briefly during flash operations; OTA cannot start during a pulse
or cooldown. This is not protection against a total MCU or electrical failure.

For normal OFF, set Windows' power-button action to Shut down. Stock Scarab is
telemetry only: no Windows command agent, automatic reset or escalation is added.

## Travelling / Parsec recovery

Matter controls the S3 locally through the Echo. Remote Alexa use relies on the
home Echo, router/internet and the controller remaining powered. The S3 runs
independently of Windows, so loss of Parsec/Scarab does not itself disable its
hardware controls. Verify standby USB power when the PC is off, including BIOS
ErP settings.

Before travelling, test Alexa from your phone on **mobile data with Wi-Fi off**:
first check power/status, then test the recovery command under controlled
conditions. Do not assume local commissioning proves remote operation. Alexa
may take time to refresh state. The controller exposes no public web endpoint;
use a VPN into your LAN if you also need remote dashboard access.

## Historical browser OTA (preview.5 and earlier only)

The validated No FS layout has two 2 MB application slots. The dashboard enables
OTA only when an inactive slot exists within the detected physical flash size.
A single-slot Huge APP layout disables browser OTA and requires USB uploads.

Export and upload the **MiniIPMIMatter.ino.bin application**, not a merged image,
bootloader, filesystem, Pico UF2/bin or another ESP32 model's image. Authentication
and X-Mini-IPMI:1 are required. The upload checks ESP magic, S3 chip ID and the
application descriptor; the ESP32 updater performs its image/boot-partition checks
before restart. There is no signed-firmware policy in this project.

Power outputs are held off and HDD sampling pauses for an accepted OTA upload.
A failed/aborted upload resumes sampling with a fresh window. Multipart requests
with more than one file are rejected before activating the update. The update
preserves NVS/Matter pairing when partition layout is unchanged. Keep standby
power connected until reboot; recover via USB if an incorrect app stops networking.

## API and checks

Dashboard/control endpoints require HTTP Basic credentials. First-boot setup is
protected by the setup Wi-Fi key; later setup also requires the existing login.
Mutations also require
X-Mini-IPMI:1; web reset/force-off, setup and settings saves require X-Confirm:YES.

| Method | Endpoint | Purpose |
| --- | --- | --- |
| GET | /api/status | Telemetry, PLED/HDD, status_text/status_rgb, maintenance, Matter status, flash/PSRAM and cooldown |
| GET | /api/events | Last 32 uptime-relative events in RAM |
| GET | /setup | First-boot/recovery page, setup Wi-Fi interface only |
| POST | /api/setup | Validate name/Wi-Fi/login, save and restart; existing login required when configured |
| GET | /api/device-name | Active name; authenticated except first-boot setup interface |
| POST | /api/device-name | Confirmed name-only save and restart, retaining credentials/pairings/pin settings |
| GET | /settings | GPIO and onboard WS2812 configuration page |
| GET | /api/settings | Active GPIO/RGB settings |
| POST | /api/settings | Validate and save GPIO/RGB settings, then restart |
| GET | /api/matter | Matter state, transport, heap and endpoint IDs; no pairing secrets |
| POST | /api/matter/prepare | Generate and return a fresh private manual code, expires in 5 minutes |
| POST | /api/matter/start | Confirm code + transport and arm one-shot commissioning reboot |
| POST | /api/matter/disable | Disable Matter and restart, preserving existing fabric storage |
| POST | /api/matter/reset | Confirmed removal of all Matter pairings and controller restart, retaining app configuration |
| POST | /api/power/on | State-checked short power press |
| POST | /api/power/shutdown | State-checked short power press |
| POST | /api/reset | Confirmed short reset press |
| POST | /api/power/forceoff | Confirmed six-second power hold |
| POST | /update | Authenticated multipart application update |

The web dashboard uses local HTTP, not HTTPS. Matter itself uses its paired-fabric
access control. No unauthenticated legacy Hue routes remain in this S3 build.

Open dashboard-preview.html for simulated readings with all controls disabled.
Build/test details and remaining bench checks are in VALIDATION.md.

References:

- https://docs.espressif.com/projects/arduino-esp32/en/latest/matter/matter.html
- https://docs.espressif.com/projects/arduino-esp32/en/latest/matter/ep_temperature_sensor.html
- https://developer.amazon.com/docs/alexaplus/smarthome/matter-support.html
- https://developer.amazon.com/docs/alexaplus/smarthome/supported-matter-device-categories.html

## Original two-wire case power LED with GPU FAULT Morse

The standard single-colour chassis power LED can be driven from an optional separate GPIO/transistor circuit, normally duplicating motherboard PLED activity but displaying the GPU FAULT Morse code after a confirmed thermal shutdown. The `case_pled_out` pin is unassigned by default and configurable in **Power / status LEDs** (GPIO9 suggested). Keep the optocoupler PLED input; remove the original case LED from the motherboard header. **See `CASE-LED-WIRING.md` for exact wiring, limitations, safety and rollback notes.** No additional Matter endpoint or NVS keys are used.

## Five-gauge dashboard update

The top-row GPU cable gauge displays the hottest connected thermistor and A/B readings below it, next to the Scarab GPU-temperature gauge. It is independent of Scarab telemetry. See `RELEASE-NOTES-FIFTH-GAUGE.md`.


## Passive USB identification and registered sensor service

See `RELEASE-NOTES-USB-PASSIVE-REGISTRATION.md` and the companion Windows service `README-MINI-IPMI.md`. This build announces a short `MINI_IPMI_HELLO` over hardware USB CDC when the host opens the serial port. The sensor service stores the physical USB serial in the registry and subsequently opens only that chip's COM port.

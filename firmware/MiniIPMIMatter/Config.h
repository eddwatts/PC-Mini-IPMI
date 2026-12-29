#pragma once

// Optional compile-time overrides. The supplied binaries use first-boot web setup.
// Saved Wi-Fi/login settings take precedence over these values. Use 2.4 GHz Wi-Fi.
constexpr char WIFI_SSID[] = "CHANGE_ME";
constexpr char WIFI_PASSWORD[] = "CHANGE_ME";
constexpr char WEB_USERNAME[] = "admin";
constexpr char WEB_PASSWORD[] = "CHANGE_ME"; // Choose at least 12 characters.
constexpr char DEVICE_HOSTNAME[] = "pc-ipmi";
constexpr char DEVICE_NAME[] = "PC Mini IPMI";
constexpr char FIRMWARE_VERSION[] = "0.4.8-matter-preview.7";

// GPIO defaults and board profiles are in PinSettings.h. Change them in /settings.
// Power/reset are active HIGH optocoupler LED drivers; fit series resistors.
constexpr bool ENABLE_POWER_CONTROL = false; // Enable only after bench testing.
constexpr bool ENABLE_RELAYS = ENABLE_POWER_CONTROL; // Compatibility alias.

// GPIO11 case-button interception. Rev N uses its DPDT slide switch to choose
// GPIO11-controlled operation or direct motherboard pass-through. Check actual
// switch contacts and PCB continuity before connecting to a motherboard.
// In GPIO mode the isolated button contacts connect to GPIO11 and ESP32 GND.
// With no GPIO11 button INPUT_PULLUP reads released and does nothing.
// This does not alter the persisted PC Lock or GPIO10 PSU-trip logic.
constexpr bool ENABLE_CASE_POWER_INPUT = true;
// The actual input GPIO comes from the saved board/pin record (0 disables it).
constexpr uint32_t CASE_POWER_DEBOUNCE_MS = 30;

// Optional optocoupler output: collector -> GPIO6; emitter -> ESP32 GND.
// GPIO6 uses INPUT_PULLUP: optocoupler conducting = LOW = PLED lit.
// Never connect the motherboard PLED output directly to GPIO6.
constexpr bool ENABLE_PLED = true;
constexpr bool PLED_ACTIVE_LOW = true;

// Separate optocoupler: collector -> GPIO7; emitter -> ESP32 GND.
// LED duty cycle is activity indication, not disk utilisation or throughput.
constexpr bool ENABLE_HDD_LED = true;
constexpr bool HDD_LED_ACTIVE_LOW = true;
constexpr unsigned HDD_WINDOW_MS = 1000;

// ESP32-S3 Matter over Wi-Fi. Hardware outputs remain locked until bench-tested.
// Capability flag only: the persisted runtime preference defaults to OFF.
constexpr bool ENABLE_MATTER = true;
// Temporary preview diagnostics: SDK logs and public events over USB for
// commissioning and the first minute of a normal Matter boot.
constexpr bool ENABLE_MATTER_SERIAL_TRACE = true;
constexpr bool ENABLE_MATTER_POWER_CONTROL = false;
constexpr bool EXPOSE_MATTER_RECOVERY = true;
constexpr char MATTER_DEVICE_NAME[] = "Gaming PC";
constexpr unsigned MATTER_COMMAND_MAX_AGE_MS = 2000;
// Configure Wi-Fi and the web login first. Matter is started only after an
// authenticated one-shot pairing request or a saved successfully paired state.

constexpr unsigned POWER_TAP_MS = 300;
constexpr unsigned RESET_TAP_MS = 300;
constexpr unsigned FORCE_OFF_MS = 6000;
constexpr unsigned ACTION_LOCKOUT_MS = 30000;
constexpr unsigned TELEMETRY_TIMEOUT_MS = 10000;
constexpr unsigned PLED_DEBOUNCE_MS = 100;
constexpr unsigned PLED_STABLE_MS = 3500;
constexpr unsigned WIFI_RETRY_MS = 30000;

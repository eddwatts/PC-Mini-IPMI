#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
for test in matter_qr_payload_test matter_trace_buffer_test matter_lifecycle_policy_test matter_lifecycle_test network_startup_test matter_reset_web_test gzip_web_test cable_usb_export_test case_power_button_test thermal_protection_test telemetry_test psu_trip_pin_reservation_test gpu_fault_morse_test; do
  c++ -std=c++17 -Wall -Wextra -I MiniIPMIMatter "tests/$test.cpp" -o "$out/$test"
  "$out/$test"
done
c++ -std=c++17 -Wall -Wextra -I tests/stubs -I MiniIPMIMatter tests/matter_trace_test.cpp -o "$out/matter_trace_test"
"$out/matter_trace_test"
for test in nvs_usage_test power_history_web_test history_migration_test preferred_memory_test; do
  c++ -std=c++17 -Wall -Wextra -I tests/stubs -I MiniIPMIMatter "tests/$test.cpp" -o "$out/$test"
  "$out/$test"
done
c++ -std=c++17 -Wall -Wextra -I tests/web_stubs -I MiniIPMIMatter tests/gzip_socket_web_test.cpp -o "$out/gzip_socket_web_test"
"$out/gzip_socket_web_test"
python3 tests/first_boot_pc_lock_test.py
python3 tests/psu_trip_boot_model_test.py
python3 tests/psu_trip_boot_sequence_test.py

python3 tests/gzip_assets_test.py

node tests/matter_lifecycle_page_test.cjs

python3 tests/matter_lifecycle_wiring_test.py

node tests/config_history_page_test.cjs

python3 tests/nvs_layout_migration_test.py
node tests/matter_qr_page_test.cjs

c++ -std=c++17 -Wall -Wextra -I tests/memory_stubs -I MiniIPMIMatter tests/memory_diagnostics_test.cpp -o "$out/memory_diagnostics_test"
"$out/memory_diagnostics_test"
node tests/dashboard_test.cjs
python3 tests/single_app_layout_test.py
for test in pin_settings_test pin_migration_test gpio_settings_web_test config_backup_web_test thermal_settings_web_test hardware_status_web_test; do
  c++ -std=c++17 -Wall -Wextra -I tests/stubs -I MiniIPMIMatter "tests/$test.cpp" -o "$out/$test"
  "$out/$test"
done
node tests/settings_page_test.cjs
python3 tests/fresh_pcb_defaults_test.py
python3 tests/hardware_status_wiring_test.py

#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
for test in cable_usb_export_test case_power_button_test thermal_protection_test telemetry_test psu_trip_pin_reservation_test gpu_fault_morse_test; do
  c++ -std=c++17 -Wall -Wextra -I MiniIPMIMatter "tests/$test.cpp" -o "$out/$test"
  "$out/$test"
done
python3 tests/first_boot_pc_lock_test.py
python3 tests/psu_trip_boot_model_test.py
python3 tests/psu_trip_boot_sequence_test.py

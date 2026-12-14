#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

ARDUINO_JSON_INC=".pio/libdeps/esp32s3_n16r8/ArduinoJson/src"
if [ ! -d "$ARDUINO_JSON_INC" ]; then
  ARDUINO_JSON_INC=".pio/libdeps/esp32c3_supermini/ArduinoJson/src"
fi
if [ ! -d "$ARDUINO_JSON_INC" ]; then
  echo "ArduinoJson not found under .pio/libdeps; run 'pio pkg install' or build first." >&2
  exit 1
fi

echo "=== 1/3 Host C++ Unit Tests ==="
TMP_BIN="$(mktemp)"
trap 'rm -f "$TMP_BIN"' EXIT
g++ -std=c++17 -O2 -Wall -Wextra -Werror \
  -Itest/host/stubs -I"$ARDUINO_JSON_INC" -Isrc \
  test/host/test_config_trigger.cpp src/ConfigValidation.cpp src/Trigger.cpp \
  -o "$TMP_BIN"
"$TMP_BIN"

echo "=== 2/3 Web UI & JS Tests ==="
node test/host/test_web_requests.js

if [ "${1:-}" != "--skip-firmware" ]; then
  echo "=== 3/3 PlatformIO Firmware Builds ==="
  pio run -e esp32c3_supermini
  pio run -e esp32s3_n16r8
fi

echo "ALL TESTS PASSED"

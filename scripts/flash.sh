#!/usr/bin/env bash
# Build in Docker, then flash the ESP32-C6-EVB over USB from macOS/Linux.
# The twin of scripts/flash.ps1: the host needs only esptool (pip install
# esptool), never a toolchain.
#
# For hvac_controller it writes bootloader, partition table and app at their own
# offsets and erases only otadata, so NVS (settings, learned data, safety
# latches, WiFi/MQTT credentials) survives. --factory instead writes the merged
# image at 0x0, which pads gaps with 0xFF and ERASES NVS. Standalone sketches
# (test_relays, blank, ...) always flash the merged image.
#
# Usage: scripts/flash.sh [-e ENV] [-p PORT] [--no-build] [--factory]
set -euo pipefail
cd "$(dirname "$0")/.."

ENV=hvac_controller PORT="" BUILD=1 FACTORY=0
while [ $# -gt 0 ]; do
  case "$1" in
    -e) ENV=$2; shift 2 ;;
    -p) PORT=$2; shift 2 ;;
    --no-build) BUILD=0; shift ;;
    --factory) FACTORY=1; shift ;;
    *) echo "Usage: $0 [-e ENV] [-p PORT] [--no-build] [--factory]" >&2; exit 2 ;;
  esac
done

if command -v esptool.py >/dev/null; then ESPTOOL=(esptool.py)
elif command -v esptool >/dev/null; then ESPTOOL=(esptool)
elif python3 -c "import esptool" 2>/dev/null; then ESPTOOL=(python3 -m esptool)
else echo "esptool not found: pip install esptool" >&2; exit 1
fi

[ "$BUILD" = 1 ] && scripts/docker-build.sh -e "$ENV"

B=.pio/build/$ENV
[ -f "$B/firmware.factory.bin" ] || { echo "No image in $B; build first (drop --no-build)." >&2; exit 1; }

if [ -z "$PORT" ]; then
  # The EVB enumerates as a native USB-Serial-JTAG device (VID 303A).
  PORT=$(python3 -c "
from serial.tools import list_ports
print(next((p.device for p in list_ports.comports() if p.vid == 0x303A), ''))" 2>/dev/null || true)
  [ -n "$PORT" ] || { echo "No Espressif USB serial device found; pass -p PORT." >&2; exit 1; }
  echo "Auto-detected board on $PORT"
fi

BAUD=921600
if [ "$ENV" = hvac_controller ] && [ "$FACTORY" = 0 ]; then
  echo "Flashing $ENV -> $PORT (NVS preserved)"
  # Offsets from partitions_4mb.csv.
  "${ESPTOOL[@]}" --chip esp32c6 --port "$PORT" --baud $BAUD --after no_reset erase_region 0x11000 0x2000
  "${ESPTOOL[@]}" --chip esp32c6 --port "$PORT" --baud $BAUD --after hard_reset write_flash -z \
    0x0 "$B/bootloader.bin" 0x8000 "$B/partitions.bin" 0x20000 "$B/firmware.bin"
else
  echo "Flashing $ENV -> $PORT (full image at 0x0)"
  "${ESPTOOL[@]}" --chip esp32c6 --port "$PORT" --baud $BAUD --after hard_reset write_flash -z 0x0 "$B/firmware.factory.bin"
fi
echo "Done. Console: scripts/console.py status"

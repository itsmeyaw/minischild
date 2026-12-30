#!/bin/sh
# Merges the built firmware into one image that starts a new board, flashed at 0x0.
# Usage: merge_image.sh OUTPUT, after `pio run -e fnk0104s`.
set -eu
out=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
cd "$(dirname "$0")/.."
build=.pio/build/fnk0104s
core=${PLATFORMIO_CORE_DIR:-$HOME/.platformio}

# boot_app0.bin makes the board start the first slot, even if it ran from the second one before.
pio pkg exec -p tool-esptoolpy -- esptool.py --chip esp32s3 merge_bin -o "$out" \
  --flash_size 16MB \
  0x0 "$build/bootloader.bin" \
  0x8000 "$build/partitions.bin" \
  0xe000 "$core/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin" \
  0x10000 "$build/firmware.bin"

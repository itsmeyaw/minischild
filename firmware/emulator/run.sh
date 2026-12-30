#!/bin/sh
# Builds the firmware and the virtual parts, and runs them in esp-emu set up like the FNK0104S.
# Arguments go to esp-emu. CONTROL_PORT (default 5556) is where ctl.py reaches the running parts.
set -eu
cd "$(dirname "$0")/.."
build=.pio/build/fnk0104s
out=.pio/emulator
core=${PLATFORMIO_CORE_DIR:-$HOME/.platformio}

pio run -e fnk0104s
(cd emulator && cargo build --release --locked --target wasm32-unknown-unknown)

mkdir -p "$out"
cp emulator/board.json emulator/target/wasm32-unknown-unknown/release/*.wasm "$out/"
# boot_app0.bin makes the board start the first slot, even if it ran from the second one before.
pio pkg exec -p tool-esptoolpy -- esptool.py --chip esp32s3 merge_bin -o "$out/firmware.bin" \
  --flash_size 16MB \
  0x0 "$build/bootloader.bin" \
  0x8000 "$build/partitions.bin" \
  0xe000 "$core/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin" \
  0x10000 "$build/firmware.bin"

# The emulator's WiFi is "myssid" with the password "mypassword".
exec esp-emu --chip esp32s3 --firmware "$out/firmware.bin" --elf "$build/firmware.elf" \
  --psram-size 8M --net user --cosim-board "$out/board.json" \
  --control-tcp "127.0.0.1:${CONTROL_PORT:-5556}" "$@"

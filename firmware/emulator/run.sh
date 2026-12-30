#!/bin/sh
# Builds the firmware and the virtual parts, and runs them in esp-emu set up like the FNK0104S.
# Arguments go to esp-emu. CONTROL_PORT (default 5556) is where ctl.py reaches the running parts.
set -eu
cd "$(dirname "$0")/.."
build=.pio/build/fnk0104s
out=.pio/emulator

pio run -e fnk0104s
(cd emulator && cargo build --release --locked --target wasm32-unknown-unknown)

mkdir -p "$out"
cp emulator/board.json emulator/target/wasm32-unknown-unknown/release/*.wasm "$out/"
scripts/merge_image.sh "$out/firmware.bin"

# The emulator's WiFi is "myssid" with the password "mypassword".
exec esp-emu --chip esp32s3 --firmware "$out/firmware.bin" --elf "$build/firmware.elf" \
  --psram-size 8M --net user --cosim-board "$out/board.json" \
  --control-tcp "127.0.0.1:${CONTROL_PORT:-5556}" "$@"

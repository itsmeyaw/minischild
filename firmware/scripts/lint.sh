#!/bin/sh
# Lints the firmware. Pass C++ files (relative to firmware/) to check only those.
# The OpenCode plugin, the pre-commit hook and CI all run this script, so they never disagree.
set -u
cd "$(dirname "$0")/.." || exit 1

[ -d .pio/libdeps/native/ArduinoJson ] && [ -d .pio/libdeps/native/lvgl ] ||
  pio pkg install -s -e native || exit 1
# The clang-tidy wheel does not find the macOS SDK on its own.
[ "$(uname)" != Darwin ] || SDKROOT=$(xcrun --show-sdk-path) && export SDKROOT

files=${*:-$(git ls-files '*.cpp' '*.h')} || exit 1
run='pipx run --quiet --spec'
status=0

# Pinned: results change between major versions.
$run clang-format==22.1.8 clang-format --dry-run --Werror $files || status=1

# Only the simulator's window needs SDL2. Without it, clang-tidy says that SDL.h is missing.
sdl=$(sdl2-config --cflags 2>/dev/null | tr ' ' '\n' | sed -n 's/^-[ID]/--extra-arg=&/p')
# shortcut: code that needs the ESP32 toolchain gets GCC warnings only (build_src_flags), lint it
# here once it also builds for the Mac.
printf '%s\n' $files |
  grep -vE '^(src/(main\.cpp|device/|provider/mvv/(arduino_http_get|setup)\.cpp|settings/|view/epaper_290/)|include/(config|device/|settings/nvs|view/epaper_290/))' |
  xargs -r -P 8 -n 1 $run clang-tidy==22.1.8 clang-tidy --quiet $sdl || status=1

if grep -n NOLINT /dev/null $files | grep -vE 'NOLINT(NEXTLINE)?\([A-Za-z0-9.-]+\): .+'; then
  echo 'Suppress one named check and say why: // NOLINT(check-name): reason'
  status=1
fi

npx --yes jscpd@5.5.0 --min-tokens 60 --exit-code --reporters ai src include || status=1
$run ruff==0.17.8 ruff check scripts lib || status=1
$run ruff==0.17.8 ruff format --check scripts lib || status=1

exit $status

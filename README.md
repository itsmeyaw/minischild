<div align="center">

# Minischild

A small always-on display that shows the upcoming public transport departures at one station.

</div>

Minischild runs on an ESP32-S3 touchscreen board and renders a live departure board. It fetches realtime data from a transit provider (MVV out of the box), shapes it into a GTFS Realtime-like model, and lets any display implementation render it.

The last version with the Companion App and Bluetooth is tagged `companion-app-final`.

## Requirements

- [PlatformIO](https://platformio.org/) (CLI or the VS Code extension)
- A Freenove FNK0104S: ESP32-S3 with 16 MB flash, 8 MB PSRAM and a 4.0" 480x320 touchscreen (without one, run it in the [emulator](#run-the-device-in-the-emulator))
- A WiFi network with internet access, for fetching departures and syncing the clock over NTP

> [!NOTE]
> The native test suite (`pio test -e native`) builds and runs without any hardware.

## Setup

The firmware is a PlatformIO project in `firmware/`; run every `pio` command below from there.

1. Copy `firmware/include/config.example.h` to `firmware/include/config.h`, then fill in:
   - WiFi SSID and password
   - the Station ID and, optionally, the Route Direction IDs and Platforms to show (leave a list empty to show everything of that kind)

2. Flash the board:

   ```sh
   pio run -e fnk0104s -t upload
   ```

3. Run the native tests:

   ```sh
   pio test -e native
   ```

The touchscreen view's tests draw each screen in memory and compare it with the images in `firmware/test/test_screen_*/reference/`. A failing test leaves what it drew in `firmware/.pio/`. To redraw the references after an intended change, delete them, run the command below, run the tests once more, and look at every image before committing it:

```sh
PLATFORMIO_BUILD_FLAGS=-DLV_TEST_SCREENSHOT_CREATE_REFERENCE_IMAGE=1 pio test -e native
```

### Try the Departure Board on a Mac

No board needed. Install SDL2 (`brew install sdl2`; macOS already has libcurl), then run this in `firmware/`:

```sh
pio run -e simulator -t exec
```

A window shows the 480x320 Departure Board at double size with live MVV Departures of Marienplatz, in Munich time. To show another Station, give its ID:

```sh
pio run -e simulator -t exec -a de:09162:6
```

The simulator uses the same MVV provider and board logic as the Device, but requests with libcurl, which honours `https_proxy`.

### Run the Device in the emulator

No board needed: [esp-emu](https://github.com/espressif/esp-emulator) runs the firmware with stand-ins for its display and touch chip, on Linux (x86_64, arm64) or a Mac with Apple Silicon. Install these once:

- [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html), with `pio` on your `PATH`. The first build downloads the ESP32 toolchain.
- Rust from [rustup.rs](https://rustup.rs), then its WebAssembly target:

  ```sh
  rustup target add wasm32-unknown-unknown
  ```

- esp-emu 1.7.0, the version this was tested with. It goes to `~/.local/bin`, which must be on your `PATH`:

  ```sh
  curl -fsSL https://raw.githubusercontent.com/espressif/esp-emulator/main/install.sh | sh -s -- --version 1.7.0
  ```

Nothing else is needed; the parts build their protocol files without `protoc`. Then, in `firmware/`, create the config header unless you have one, and set `WIFI_SSID` to `myssid` and `WIFI_PASSWORD` to `mypassword`, which are the emulator's WiFi:

```sh
cp -n include/config.example.h include/config.h
```

Now run:

```sh
emulator/run.sh
```

It builds the firmware and the parts and starts the emulator; the console shows in the terminal. While it runs, `emulator/ctl.py` reaches the parts from a second terminal:

```sh
emulator/ctl.py 127.0.0.1:5556 'part lcd screenshot screen.png'
emulator/ctl.py 127.0.0.1:5556 'part lcd state'                   # backlight in percent
emulator/ctl.py 127.0.0.1:5556 'part touch input touch:319,0'     # the top left corner
emulator/ctl.py 127.0.0.1:5556 'part touch input release'
```

Touch positions are the chip's own, 0 to 319 by 0 to 479 with the panel upright: screen `x, y` is `touch:319-y,x`.

The stand-ins are in `firmware/emulator/`; test them there with `cargo test`.

### Checks

Turn on the commit hook once per clone. It needs `pipx` and Node.js, and stops a commit whose firmware fails the lint or the native tests:

```sh
git config core.hooksPath .githooks
```

Run the lint yourself with `firmware/scripts/lint.sh`. [OpenCode](https://opencode.ai) runs it on every file an agent writes (`.opencode/`), and CI runs it on every pull request.

### Picking the view and provider

The view (display) and provider (data source) are picked independently, defaulting to `custom_view` / `custom_provider` in `firmware/platformio.ini` (touchscreen + MVV):

```sh
pio run -e fnk0104s -t upload                  # touchscreen + mvv
VIEW=<name> PROVIDER=<name> pio run -e fnk0104s
```

A name is a folder under `firmware/src/view/` or `firmware/src/provider/`; a name with no matching folder stops the build and lists the available ones. Put any settings the chosen view or provider needs in `config.h`.

## Extending

> [!IMPORTANT]
> Add new views and providers next to the existing ones; don't edit one that already works.

Paths below are relative to `firmware/`.

### Add a display

1. Implement `BoardView` (`include/view/board_view.h`) in `include/view/<name>/` and `src/view/<name>/`.
2. In `src/view/<name>/setup.cpp`, define `BoardView& setupBoardView()` (`include/setup.h`): initialise the hardware and return the view. The touchscreen view also draws on the Mac, so its `setupBoardView()` is in `src/device/display.cpp`.
3. Put any pins or settings the view needs in `config.example.h`.
4. Build with `VIEW=<name> pio run -e fnk0104s`.

### Add a data provider

Same pattern: implement `DepartureProvider` (`include/provider/departure_provider.h`) in `include/provider/<name>/` and `src/provider/<name>/`, define `DepartureProvider& setupDepartureProvider(const BoardSelection&)` in `src/provider/<name>/setup.cpp`, taking the Station and Route Directions from the Board Selection rather than `config.h`, and build with `PROVIDER=<name> pio run -e fnk0104s`. Map the source into the GTFS Realtime-shaped model (`docs/adr/0002-gtfs-realtime-shaped-model.md`) so every view can render it.

A build that defines no setup function for the picked folder fails to link with `undefined reference to setupBoardView()` (or `setupDepartureProvider()`).

## Project layout

```
firmware/                         PlatformIO project for the Device
firmware/include/, firmware/src/  board, model, provider, util and view code
firmware/src/view/<name>/         one BoardView implementation per supported display
firmware/src/provider/<name>/     one DepartureProvider implementation per data source
firmware/src/device/              what only runs on the Device: main(), display, touch and WiFi
firmware/emulator/                virtual display and touch chip for esp-emu
firmware/test/                    native Unity tests, one folder per unit under test
firmware/scripts/                 build scripts (view and provider selection)
docs/adr/                         architecture decisions, shared by every folder
GLOSSARY.md                       domain language, shared by every folder
```

## Further reading

- [`GLOSSARY.md`](GLOSSARY.md) — domain language used throughout the codebase
- Each provider's `README.md` inside [`firmware/include/provider/`](firmware/include/provider)
- [`CODING_STANDARDS.md`](CODING_STANDARDS.md) — principles the code follows
- [`docs/adr/`](docs/adr) — why the view/provider split and the GTFS-shaped model exist

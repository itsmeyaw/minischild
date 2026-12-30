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

Nothing personal is compiled into the firmware.

1. Flash the board:

   ```sh
   pio run -e fnk0104s -t upload
   ```

2. On the Device's screen, pick your WiFi, type its password, and pick your Station. The Departure Board follows. Both can be changed later: tap the board, then Settings. There you can also choose which Route Directions and Platforms to show; with none chosen, the board shows all. At night the screen dims; a touch brightens it for 30 seconds.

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

A window shows the Device's 480x320 screen at double size, with live MVV Departures in Munich time. The mouse is the finger. The window cannot dim, so its title says how bright the screen would be. The first start asks for WiFi, then for a Station: the networks are made up, `Home` has the password `mypassword` and `Cafe` is open. Later, click the board, then Settings. Version, then Check finds a made-up update; nothing is downloaded.

What you choose is kept in `firmware/simulator-settings.json` for the next start; delete it to see the first start again. To show a Station for one run without saving it, and without the first start, give its ID:

```sh
pio run -e simulator -t exec -a de:09162:6
```

The simulator uses the same screens, MVV provider and board logic as the Device, but requests with libcurl, which honours `https_proxy`.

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

Nothing else is needed; the parts build their protocol files without `protoc`. Then, in `firmware/`, run:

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

Each run starts from an empty flash, so it always begins with the first start. The emulator's only network is `myssid`, with the password `mypassword`; `emulator/run.sh --wifi-password ""` makes it open, which saves typing the password. With it open, these touches lead to the Departure Board of a Station, each followed by `part touch input release`:

| Touch | What it does |
|---|---|
| `touch:241,240` | joins `myssid` |
| `touch:23,384`, `touch:67,48`, `touch:111,168`, `touch:111,360` | types `mari` on the Station keyboard |
| `touch:245,240` | picks the first Station found |

`emulator/ctl.py 127.0.0.1:5556 reset` restarts the Device and keeps what it has stored.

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

A name is a folder under `firmware/src/view/` or `firmware/src/provider/`; a name with no matching folder stops the build and lists the available ones.

## Flash a new board from a Release

No toolchain needed. Download `firmware-usb.bin` from the [latest Release](https://github.com/itsmeyaw/minischild/releases/latest/download/firmware-usb.bin), connect the board over USB and run (with [pipx](https://pipx.pypa.io)):

```sh
pipx run esptool --chip esp32s3 write-flash 0x0 firmware-usb.bin
```

If the board is not found, hold its BOOT button while you press RESET, then run it again. This image erases the settings of a board that already had some.

## Releases

Running the Release workflow makes GitHub Actions run the checks, build the firmware, sign it and publish a Release ([ADR 0012](docs/adr/0012-signed-updates-from-github-releases.md)). Each file has a stable address, `https://github.com/itsmeyaw/minischild/releases/latest/download/<name>`:

| File | What it is |
|---|---|
| `firmware.bin` | the firmware, for updates over WiFi |
| `manifest.json` | its `version`, `size` and `sha256` |
| `manifest.sig` | the signature of `manifest.json` (ECDSA P-256 over SHA-256, DER) |
| `firmware-usb.bin` | one image for the first flash over USB |
| `LICENSES.txt` | the licences of everything built into the firmware |

Anyone can rebuild the firmware, also with a changed Arduino core: check out the tag and follow [Setup](#setup).

### Make the signing key (maintainer, once)

The private key decides what every Device installs. **Never** commit it, paste it into a chat or an issue, let a coding agent read it, put it on a command line, or keep its only copy on GitHub. If it is lost, Devices can only be updated over USB; if it leaks, make a new one and flash every Device over USB.

1. Make the key pair in a folder outside the repository:

   ```sh
   (umask 077 && mkdir -p ~/minischild-keys && cd ~/minischild-keys &&
     openssl ecparam -name prime256v1 -genkey -noout -out update-signing-key.pem &&
     openssl ec -in update-signing-key.pem -pubout -out update-signing-public.pem)
   ```

2. Back up `update-signing-key.pem` outside GitHub, for example in a password manager or on an encrypted disk. Then check the backup; this ends with "backup matches":

   ```sh
   openssl ec -in <the backup> -pubout | diff - ~/minischild-keys/update-signing-public.pem && echo "backup matches"
   ```

3. Create the GitHub environment `release`, which only `main` can use and whose runs wait for your approval, so that no other code ever sees the key:

   ```sh
   gh api -X PUT repos/itsmeyaw/minischild/environments/release --input - <<EOF
   {"reviewers": [{"type": "User", "id": $(gh api user --jq .id)}],
    "deployment_branch_policy": {"protected_branches": false, "custom_branch_policies": true}}
   EOF
   gh api -X POST repos/itsmeyaw/minischild/environments/release/deployment-branch-policies -f name=main -f type=branch
   ```

4. Store the private key as that environment's secret. `gh` reads it from the file:

   ```sh
   gh secret set UPDATE_SIGNING_KEY --env release --repo itsmeyaw/minischild < ~/minischild-keys/update-signing-key.pem
   ```

5. Let only admins change or delete `v*` tags (`5` is GitHub's repository admin role). Creating them stays allowed, because publishing a Release makes its tag with the run's own token, which is no admin:

   ```sh
   gh api -X POST repos/itsmeyaw/minischild/rulesets --input - <<EOF
   {"name": "Release tags", "target": "tag", "enforcement": "active",
    "bypass_actors": [{"actor_type": "RepositoryRole", "actor_id": 5, "bypass_mode": "always"}],
    "conditions": {"ref_name": {"include": ["refs/tags/v*"], "exclude": []}},
    "rules": [{"type": "update"}, {"type": "deletion"}]}
   EOF
   ```

6. Commit the public key, which every build compiles in:

   ```sh
   cp ~/minischild-keys/update-signing-public.pem firmware/update_public_key.pem
   ```

### Publish a version

On the repository's Actions page, choose **Release**, then **Run workflow** on `main`. Or from a terminal:

```sh
gh workflow run release.yml
```

The run works out the version from the commits since the latest `vX.Y.Z` tag: a breaking change (`feat!:` or a `BREAKING CHANGE:` footer) raises the first number, `feat` the second, anything else the third. The first version is `v1.0.0`. Read the run's summary, which names the version, the commit and its changes, then approve **Publish vX.Y.Z**. Your approval puts what is on `main` on every Device. Publishing the Release makes the tag.

If a run fails for a passing reason, re-run its failed jobs; after a fix on `main`, start a new run. A half-uploaded draft is replaced, a published Release never. Publishing also fails if a file in `.github/workflows/` changed on `main` after the run started, because GitHub does not let the run's token release the older commit: start a new run.

A Device installs a newer Release by itself: it looks a minute after each start, and each night between 03:00 and 04:00 Munich time. Settings, then Version shows the installed version and checks at once. A new version is kept after 2 minutes on WiFi; until then nothing else is installed. If it is not kept 10 minutes after its start, or restarts before it is, the version before comes back and it is not tried again by itself. Settings, then Version, then Check installs any newer version, also one that was undone.

A firmware reports the tag as its version. Any other build reports something like `v1.0.0-2-g1a2b3c4` or `v1.0.0-dirty`, and never updates itself.

If the build stops in `scripts/licenses.py`, a dependency changed: add its licence text in `firmware/licenses/` or the script, and only then list it.

## Extending

> [!IMPORTANT]
> Add new views and providers next to the existing ones; don't edit one that already works.

Paths below are relative to `firmware/`.

### Add a display

1. Implement `BoardView` (`include/view/board_view.h`) in `include/view/<name>/` and `src/view/<name>/`.
2. In `src/view/<name>/setup.cpp`, define `TouchscreenBoardView& setupBoardView()` (`include/setup.h`): initialise the hardware and return the view. The setup screens go with the touchscreen view, so another display needs that type changed. The touchscreen view also draws on the Mac, so its `setupBoardView()` is in `src/device/display.cpp`.
3. Put any pins the view needs in a header under `include/device/`.
4. Build with `VIEW=<name> pio run -e fnk0104s`.

### Add a data provider

Same pattern: implement `DepartureProvider` (`include/provider/departure_provider.h`) in `include/provider/<name>/` and `src/provider/<name>/`, define `DepartureProvider& setupDepartureProvider(const BoardSelection&)` in `src/provider/<name>/setup.cpp`, taking the Station and Route Directions from the Board Selection, and `SetupLookups& setupLookups()` for the setup screens, and build with `PROVIDER=<name> pio run -e fnk0104s`. Map the source into the GTFS Realtime-shaped model (`docs/adr/0002-gtfs-realtime-shaped-model.md`) so every view can render it.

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
firmware/scripts/                 build, release and lint scripts
firmware/licenses/                licence texts that the framework packages do not ship
docs/adr/                         architecture decisions, shared by every folder
GLOSSARY.md                       domain language, shared by every folder
```

## Further reading

- [`GLOSSARY.md`](GLOSSARY.md) — domain language used throughout the codebase
- Each provider's `README.md` inside [`firmware/include/provider/`](firmware/include/provider)
- [`CODING_STANDARDS.md`](CODING_STANDARDS.md) — principles the code follows
- [`docs/adr/`](docs/adr) — why the view/provider split and the GTFS-shaped model exist

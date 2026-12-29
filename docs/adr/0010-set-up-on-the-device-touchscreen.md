# Set up on the Device's touchscreen, with no Companion App

The Device moves from an e-paper panel to a 4.0" 480x320 touchscreen board (Freenove FNK0104S, ESP32-S3 with 8 MB PSRAM), which replaces the e-paper version. WiFi, the Board Selection, brightness and Night Hours are set on its own screen. The Companion App and the BLE service existed because the old board had no input and too little memory for station search; the new one has both, so they are removed, and someone given a Device installs nothing. This supersedes ADR 0004 and ADR 0006, ends the shared repository of ADR 0005 and the Companion App half of ADR 0007, and moves the Station search that ADR 0001 kept off the Device onto it.

## Considered Options

- **Desktop app over USB**: nothing to pair, but it has to be built, signed and installed, and every change needs a cable.
- **A hosted server with a web page**: worth running only for calendars, which were dropped.
- **Keep the phone app over BLE**: hard to share, because sideloaded iOS apps expire after 7 days without a paid Apple Developer account.

## Consequences

The owner types the WiFi password on a small on-screen keyboard, and anyone who can touch the Device can change its Board Selection.

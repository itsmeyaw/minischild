# Product

<!-- impeccable:product-schema 1 -->

## Platform

ESP32-S3 touchscreen Device, set up on its own screen.

## Users

Owners are the maintainer and friends who are given a Device; they set it up on its touchscreen without a computer or instructions. They set up the Device once: WiFi, and the Station, Route Directions and Platforms to show, and revisit it when moving, changing commute, or changing WiFi. The Device is what they look at every day.

## Product Purpose

Minischild is a small always-on display (ESP32-S3) that shows the upcoming public transport departures at one MVV station. Its touchscreen sets the Device's Board Selection and WiFi credentials, so no phone app is needed. Success: a Device is showing the right Departure Board in a few minutes, with no cloud account and no hand-edited `config.h` for day-to-day changes.

## Positioning

The Device does the Station, Route Direction and Platform lookup against the provider itself, on its own screen (ADR 0010). There is no cloud service, no account, and no phone app.

## Operating Context

- Setup happens on the Device's touchscreen (`docs/adr/0010-set-up-on-the-device-touchscreen.md`).
- The Device needs only WiFi with internet access, for fetching departures and syncing the clock.

## Capabilities and Constraints

- Terminology follows `GLOSSARY.md`: Station, Route, Route Direction, Headsign, Platform, Departure, Board Selection, Device. Avoid "line", "stop", "config", "settings", "filter" for Board Selection.
- An empty list of Route Directions or Platforms means "show all".
- Station search and platform filtering are provider-driven (MVV first; see ADRs 0001, 0007), so the Device depends on the provider's endpoints.
- Personal-use scale: a handful of Devices, no accounts, no multi-user features.

## Evidence on Hand

- ADRs in `docs/adr/` (0010 sets up on the touchscreen, and the older ones it supersedes or partly supersedes).
- No user research, testimonials, or usage metrics exist; do not invent them.

## Product Principles

1. The Device is the product; setup gets out of the way once it is configured.
2. Offline-simple: no accounts, no cloud, only what the Device needs.
3. Use the Device's and the transit provider's own vocabulary (per `GLOSSARY.md`), not generic "settings" language.
4. Setup should fail legibly: WiFi and Station search errors say what to do next.

## Accessibility & Inclusion

No product-specific requirement established.

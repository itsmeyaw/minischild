# Draw the UI with LVGL on the existing Arduino setup

The touchscreen UI uses LVGL 9.6 with LovyanGFX as the display driver, on the PlatformIO and Arduino setup the firmware already has. LVGL is MIT-licensed, provides the on-screen keyboard and touch handling, and its screens also run in a window on a Mac, so they can be built and tested without the board. The typeface is Inter: LVGL needs converted font files, which Switzer's licence forbids.

## Considered Options

- **ESP-Brookesia**: a phone-like platform with a launcher and app store. Its stable version has no UI components, and the version in development does not support 480x320.
- **Slint**: capable, but needs a move to ESP-IDF and is GPLv3 or a separate licence on embedded devices.
- **Pure ESP-IDF**: more control over chip settings, at the cost of rewriting the WiFi, HTTP and storage code for nothing the first version needs.
- **Freenove's example code**: its CC BY-NC-SA licence does not fit this Apache-2.0 repo. Only the pin numbers are reused.

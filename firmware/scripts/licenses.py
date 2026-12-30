# Writes one file with the licence texts of everything built into the firmware, after a build:
# python3 scripts/licenses.py OUTPUT
# Fails if a text is missing or the linker map names a library that is not listed here.
import glob
import json
import os
import re
import sys

ENV = "fnk0104s"
LIBRARIES = ("lvgl", "LovyanGFX", "ArduinoJson")
LOCAL_LIBRARIES = ("inter",)
# Third-party code inside LVGL that has its text below. The rest of src/libs/ is off in lv_conf.h.
LVGL_PARTS = ("lodepng",)
# The prebuilt ESP-IDF archives whose licences are in licenses/esp-idf-<version>/.
IDF_ARCHIVES = [
    "app_update",
    "bootloader_support",
    "bt",
    "coexist",
    "core",
    "cxx",
    "efuse",
    "esp_app_format",
    "esp_coex",
    "esp_common",
    "esp_driver_gpio",
    "esp_driver_i2c",
    "esp_driver_ledc",
    "esp_driver_rmt",
    "esp_driver_spi",
    "esp_driver_uart",
    "esp_driver_usb_serial_jtag",
    "esp_event",
    "esp_hw_support",
    "esp_mm",
    "esp_netif",
    "esp_partition",
    "esp_phy",
    "esp_pm",
    "esp_psram",
    "esp_ringbuf",
    "esp_rom",
    "esp_security",
    "esp_system",
    "esp_timer",
    "esp_vfs_console",
    "esp_wifi",
    "espcoredump",
    "espnow",
    "espressif__cjson",
    "espressif__esp_diagnostics",
    "espressif__network_provisioning",
    "freertos",
    "hal",
    "heap",
    "log",
    "lwip",
    "mbedcrypto",
    "mbedtls",
    "mbedtls_2",
    "mbedx509",
    "net80211",
    "newlib",
    "nvs_flash",
    "nvs_sec_provider",
    "phy",
    "pp",
    "protocomm",
    "pthread",
    "smartconfig",
    "soc",
    "spi_flash",
    "vfs",
    "wpa_supplicant",
    "xt_hal",
    "xtensa",
]
TOOLCHAIN_ARCHIVES = ("c", "gcc", "m", "stdc++")
# The files in licenses/arduino-core-<version>/ and licenses/esp-idf-<version>/.
ARDUINO_TEXTS = ("LGPL-2.1.txt",)
IDF_TEXTS = [
    "ESP-IDF.txt",
    "COPYRIGHT.rst",
    "FreeRTOS.txt",
    "lwIP.txt",
    "Mbed-TLS.txt",
    "MPL-2.0-certificate-bundle.txt",
    "cJSON.txt",
    "TLSF.txt",
    "Xtensa.txt",
    "wpa_supplicant.txt",
    "Wi-Fi-libraries.txt",
    "PHY-library.txt",
    "Coexistence-library.txt",
]


def read(path):
    try:
        with open(path, encoding="utf-8", errors="replace") as file:
            text = file.read()
    except OSError:
        text = ""
    if not text.strip():
        sys.exit("Licence text missing: %s" % path)
    return text


def linked(path):
    """The object files and archive members that have bytes in the image."""
    with open(path, errors="replace") as file:
        _, _, body = file.read().partition("Linker script and memory map")
    found = set()
    for address, size, name in re.findall(
        r"0x([0-9a-f]+)[ \t]+0x([0-9a-f]+)[ \t]+(\S.*?\.(?:o|obj|a\([^)\n]+\)))[ \t]*$",
        body,
        re.MULTILINE,
    ):
        # Debug information and dropped sections are at address 0.
        if int(address, 16) and int(size, 16):
            found.add(name)
    if not found:
        sys.exit("No linked files found in %s" % path)
    return found


def listed(path, arduino_libraries, lvgl_parts_off):
    """Whether the licence of this linked file is covered."""
    name, _, member = path.rstrip(")").partition("(")
    name = name.replace("\\", "/")
    archive = re.fullmatch(r"lib(.+)\.a", name.rsplit("/", 1)[-1])
    archive = archive.group(1) if archive else None
    if "/packages/framework-arduinoespressif32-esp32s3-libs/" in name:
        return archive in IDF_ARCHIVES
    if "/packages/toolchain-xtensa-esp-elf/" in name:
        return archive in TOOLCHAIN_ARCHIVES or archive is None
    if not name.startswith(".pio/build/%s/" % ENV):
        return False
    local = name.split("/", 3)[3]
    if local.startswith(("src/", "FrameworkArduino/")) or archive == "FrameworkArduino":
        return True
    if archive == "lvgl":
        return member not in lvgl_parts_off
    if archive:
        return archive in LOCAL_LIBRARIES + LIBRARIES or archive in arduino_libraries
    # A library built as loose objects: lib<hash>/<name>/...
    library = local.split("/")[1]
    nested = re.search(r"/(utility|Fonts)/", local)
    return library in LIBRARIES and not nested


def check_build(project, packages):
    arduino = os.path.join(packages, "framework-arduinoespressif32", "libraries")
    lvgl = os.path.join(project, ".pio", "libdeps", ENV, "lvgl", "src", "libs")
    lvgl_parts_off = {
        os.path.basename(source) + ".o"
        for source in glob.glob(os.path.join(lvgl, "*", "**", "*.c*"), recursive=True)
        if os.path.relpath(source, lvgl).split(os.sep)[0] not in LVGL_PARTS
    }
    unlisted = sorted(
        path
        for path in linked(os.path.join(project, ".pio", "build", ENV, "firmware.map"))
        if not listed(path, os.listdir(arduino), lvgl_parts_off)
    )
    # Header-only libraries never show up in the map. Unity is only for tests.
    installed = os.path.join(project, ".pio", "libdeps", ENV)
    unlisted += sorted(
        entry
        for entry in os.listdir(installed)
        if os.path.isdir(os.path.join(installed, entry)) and entry not in (*LIBRARIES, "Unity")
    )
    if unlisted:
        sys.exit("In the build, but not in scripts/licenses.py:\n" + "\n".join(unlisted))


def notices(project, core_dir):
    packages = os.path.join(core_dir, "packages")
    check_build(project, packages)
    core = os.path.join(packages, "framework-arduinoespressif32")
    header = read(os.path.join(core, "cores", "esp32", "esp_arduino_version.h"))
    arduino = ".".join(
        re.search(r"#define ESP_ARDUINO_VERSION_%s (\d+)" % part, header).group(1)
        for part in ("MAJOR", "MINOR", "PATCH")
    )
    libs = os.path.join(packages, "framework-arduinoespressif32-esp32s3-libs")
    idf = re.search(
        r"^esp-idf: v(\S+)", read(os.path.join(libs, "versions.txt")), re.MULTILINE
    ).group(1)

    def dependency(name, *files):
        folder = os.path.join(project, ".pio", "libdeps", ENV, name)
        version = json.loads(read(os.path.join(folder, "library.json")))["version"]
        return "%s %s" % (name, version), [os.path.join(folder, file) for file in files]

    def vendored(folder, names):
        # read() stops at the first one that is missing.
        return [os.path.join(project, "licenses", folder, name) for name in names]

    fonts = read(os.path.join(project, "lib", "inter", "gen_fonts.py"))
    inter = re.search(r'^INTER_VERSION = "(.+)"', fonts, re.MULTILINE).group(1)
    lvgl, lvgl_files = dependency(
        "lvgl",
        "LICENCE.txt",
        "COPYRIGHTS.md",
        "src/libs/lodepng/LICENSE.txt",
        "src/stdlib/builtin/LICENSE_SPRINTF.txt",
    )
    toolchain = os.path.join(packages, "toolchain-xtensa-esp-elf", "share", "licenses")
    parts = [
        ("Minischild (Apache 2.0)", [os.path.join(project, "..", "LICENSE")]),
        (lvgl + " (MIT, with parts under other licences)", lvgl_files),
        dependency("LovyanGFX", "license.txt"),
        dependency("ArduinoJson", "LICENSE.txt"),
        ("Inter %s (SIL OFL 1.1)" % inter, [os.path.join(project, "lib", "inter", "OFL.txt")]),
        (
            "Arduino core %s (LGPL 2.1 or later)" % arduino,
            vendored("arduino-core-" + arduino, ARDUINO_TEXTS)
            + [os.path.join(core, "cores", "esp32", "libb64", "LICENSE")],
        ),
        (
            "ESP-IDF %s (Apache 2.0, with parts under other licences)" % idf,
            vendored("esp-idf-" + idf, IDF_TEXTS),
        ),
        (
            "C and C++ libraries of the compiler (newlib, libstdc++, libgcc)",
            [
                os.path.join(toolchain, file)
                for file in ("newlib/COPYING.NEWLIB", "gcc/COPYING.RUNTIME", "gcc/COPYING3")
            ],
        ),
    ]
    text = "Licences of everything built into the Minischild firmware.\n"
    text += "The source is at https://github.com/itsmeyaw/minischild, see its README to build it.\n"
    for title, files in parts:
        text += "\n\n%s\n%s\n%s\n" % ("=" * 80, title, "=" * 80)
        for path in files:
            text += "\n--- %s ---\n\n%s\n" % (os.path.basename(path), read(path).rstrip())
    return text


if __name__ == "__main__":
    project_dir = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    home = os.environ.get("PLATFORMIO_CORE_DIR") or os.path.expanduser("~/.platformio")
    with open(sys.argv[1], "w", encoding="utf-8") as output:
        output.write(notices(project_dir, home))

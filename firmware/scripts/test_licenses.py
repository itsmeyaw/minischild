import os
import tempfile
import unittest

from licenses import notices

# The texts the framework packages do not ship.
IDF_TEXTS = (
    "COPYRIGHT.rst",
    "Coexistence-library.txt",
    "ESP-IDF.txt",
    "FreeRTOS.txt",
    "MPL-2.0-certificate-bundle.txt",
    "Mbed-TLS.txt",
    "PHY-library.txt",
    "TLSF.txt",
    "Wi-Fi-libraries.txt",
    "Xtensa.txt",
    "cJSON.txt",
    "lwIP.txt",
    "wpa_supplicant.txt",
)

LIBS = "/home/x/.platformio/packages/framework-arduinoespressif32-esp32s3-libs/lib"
TOOLCHAIN = "/home/x/.platformio/packages/toolchain-xtensa-esp-elf/lib"
BUILD = ".pio/build/fnk0104s"


class Licences(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = folder.name
        self.project = os.path.join(self.root, "repo", "firmware")
        self.core = os.path.join(self.root, "core")
        self.linked = [
            BUILD + "/src/device/main.cpp.o",
            BUILD + "/lib1/liblvgl.a(lv_obj.c.o)",
            BUILD + "/lib1/liblvgl.a(lodepng.c.o)",
            BUILD + "/lib2/LovyanGFX/lgfx/v1/LGFXBase.cpp.o",
            BUILD + "/lib3/libWiFi.a(WiFi.cpp.o)",
            BUILD + "/libFrameworkArduino.a(main.cpp.o)",
            LIBS + "/liblwip.a(tcp.c.obj)",
            TOOLCHAIN + "/libc.a(libc_a-printf.o)",
        ]
        for name in ("LICENSE",):
            self.write("repo/" + name, "text of " + name)
        deps = "repo/firmware/.pio/libdeps/fnk0104s/"
        for library, text in (
            ("lvgl", "LICENCE.txt"),
            ("LovyanGFX", "license.txt"),
            ("ArduinoJson", "LICENSE.txt"),
        ):
            self.write(deps + library + "/library.json", '{"version": "1.2.3"}')
            self.write(deps + library + "/" + text, "text of " + library)
        for name in ("COPYRIGHTS.md", "src/stdlib/builtin/LICENSE_SPRINTF.txt"):
            self.write(deps + "lvgl/" + name, "text of " + name)
        self.write(deps + "lvgl/src/libs/lodepng/LICENSE.txt", "text of lodepng")
        self.write(deps + "lvgl/src/libs/lodepng/lodepng.c", "")
        self.write(deps + "lvgl/src/libs/qrcode/qrcodegen.c", "")
        self.write("repo/firmware/lib/inter/OFL.txt", "text of Inter")
        self.write("repo/firmware/lib/inter/gen_fonts.py", 'INTER_VERSION = "4.1"\n')
        self.write("repo/firmware/licenses/arduino-core-3.3.12/LGPL-2.1.txt", "text of LGPL")
        for name in IDF_TEXTS:
            self.write("repo/firmware/licenses/esp-idf-5.5.5/" + name, "text of " + name)
        packages = "core/packages/"
        core = packages + "framework-arduinoespressif32/"
        self.write(core + "cores/esp32/esp_arduino_version.h", version_header(3, 3, 12))
        self.write(core + "cores/esp32/libb64/LICENSE", "text of libb64")
        self.write(core + "libraries/WiFi/src/WiFi.cpp", "")
        self.write(
            packages + "framework-arduinoespressif32-esp32s3-libs/versions.txt",
            "esp-idf: v5.5.5 b774170ff46\n",
        )
        toolchain = packages + "toolchain-xtensa-esp-elf/share/licenses/"
        for name in ("newlib/COPYING.NEWLIB", "gcc/COPYING.RUNTIME", "gcc/COPYING3"):
            self.write(toolchain + name, "text of " + name)

    def write(self, name, text):
        path = os.path.join(self.root, name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w") as file:
            file.write(text)

    def notices(self):
        lines = [" .text.x 0x42000000 0x10 " + path for path in self.linked]
        # Sections the linker dropped and debug information are not in the image.
        lines += [" .text.y 0x00000000 0x10 " + LIBS + "/libdropped.a(y.o)"]
        self.write(
            "repo/firmware/" + BUILD + "/firmware.map",
            "Archive member included\n\nLinker script and memory map\n" + "\n".join(lines) + "\n",
        )
        return notices(self.project, self.core)

    def test_has_the_text_of_every_part(self):
        text = self.notices()
        for part in (
            "LICENSE",
            "lvgl",
            "lodepng",
            "LovyanGFX",
            "ArduinoJson",
            "Inter",
            "LGPL",
            "libb64",
            *IDF_TEXTS,
            "newlib/COPYING.NEWLIB",
            "gcc/COPYING.RUNTIME",
        ):
            self.assertIn("text of " + part, text)
        self.assertIn("ArduinoJson 1.2.3", text)
        self.assertIn("Inter 4.1", text)
        self.assertIn("Arduino core 3.3.12", text)
        self.assertIn("ESP-IDF 5.5.5", text)

    def assert_fails(self, message):
        with self.assertRaisesRegex(SystemExit, message):
            self.notices()

    def test_a_missing_text_fails(self):
        os.remove(os.path.join(self.project, "lib/inter/OFL.txt"))
        self.assert_fails("OFL.txt")

    def test_an_empty_text_fails(self):
        self.write("repo/LICENSE", "")
        self.assert_fails("LICENSE")

    def test_each_text_that_no_package_ships_must_be_there(self):
        texts = ["esp-idf-5.5.5/" + name for name in IDF_TEXTS]
        for name in [*texts, "arduino-core-3.3.12/LGPL-2.1.txt"]:
            with self.subTest(name):
                path = os.path.join(self.project, "licenses", name)
                os.rename(path, path + ".gone")
                self.assert_fails(os.path.basename(name))
                os.rename(path + ".gone", path)

    def test_a_new_core_version_needs_its_own_texts(self):
        self.write(
            "core/packages/framework-arduinoespressif32/cores/esp32/esp_arduino_version.h",
            version_header(3, 4, 0),
        )
        self.assert_fails("arduino-core-3.4.0")

    def test_an_unlisted_library_in_the_image_fails(self):
        for path in (
            LIBS + "/libfatfs.a(ff.c.obj)",
            BUILD + "/lib4/libNewThing.a(a.o)",
            BUILD + "/lib1/liblvgl.a(qrcodegen.c.o)",
            BUILD + "/lib2/LovyanGFX/lgfx/utility/lgfx_miniz.c.o",
            "/somewhere/else/libfoo.a(a.o)",
        ):
            with self.subTest(path):
                self.linked.append(path)
                self.assert_fails(path.split("/")[-1].split("(")[0].split(".")[0])
                self.linked.pop()

    def test_an_unlisted_installed_library_fails(self):
        self.write("repo/firmware/.pio/libdeps/fnk0104s/HeaderOnly/library.json", "{}")
        self.assert_fails("HeaderOnly")

    def test_an_unreadable_map_fails(self):
        self.linked = []
        self.assert_fails("firmware.map")


def version_header(major, minor, patch):
    return "".join(
        "#define ESP_ARDUINO_VERSION_%s %d\n" % part
        for part in (("MAJOR", major), ("MINOR", minor), ("PATCH", patch))
    )


if __name__ == "__main__":
    unittest.main()

import os
import subprocess
import tempfile
import unittest

from version import firmware_version


class FirmwareVersion(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.repo = folder.name
        self.git("init", "-q")
        self.write("main.cpp", "one")
        self.commit()

    def git(self, *args):
        identity = ["-c", "user.name=t", "-c", "user.email=t@t", "-c", "commit.gpgsign=false"]
        identity += ["-c", "tag.gpgsign=false", "-c", "core.hooksPath=/dev/null"]
        subprocess.run(["git", *identity, *args], cwd=self.repo, check=True)

    def write(self, name, text):
        with open(os.path.join(self.repo, name), "w") as file:
            file.write(text)

    def commit(self):
        self.git("add", "-A")
        self.git("commit", "-qm", "c")

    def assert_development(self):
        self.assertNotRegex(firmware_version(self.repo), r"^v\d+\.\d+\.\d+$")

    def test_a_tagged_commit_reports_the_tag(self):
        self.git("tag", "v1.2.3")
        self.assertEqual(firmware_version(self.repo), "v1.2.3")

    def test_an_untagged_build_is_not_a_release(self):
        self.assert_development()

    def test_a_build_after_the_tag_is_not_a_release(self):
        self.git("tag", "v1.2.3")
        self.write("main.cpp", "two")
        self.commit()
        self.assert_development()

    def test_a_changed_file_is_not_a_release(self):
        self.git("tag", "v1.2.3")
        self.write("main.cpp", "two")
        self.assertEqual(firmware_version(self.repo), "v1.2.3-dirty")

    def test_a_new_file_is_not_a_release(self):
        self.git("tag", "v1.2.3")
        self.write("extra.cpp", "two")
        self.assertEqual(firmware_version(self.repo), "v1.2.3-dirty")


if __name__ == "__main__":
    unittest.main()

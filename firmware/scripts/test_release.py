import hashlib
import json
import os
import shutil
import subprocess
import tempfile
import unittest

SCRIPTS = os.path.dirname(os.path.abspath(__file__))
ASSETS = ("firmware.bin", "firmware-usb.bin", "manifest.json", "manifest.sig", "LICENSES.txt")

# Stands in for GitHub: logs the calls and answers from the environment.
GH = """#!/bin/sh
echo "$*" >>"$GH_LOG"
case "$*" in
  "release list "*) [ -z "$GH_DOWN" ] || exit 1; printf '%s' "$RELEASES" ;;
  "release view "*) exit 1 ;;
  "release create "*) [ -z "$GH_REFUSES" ] || exit 1 ;;
esac
"""


def openssl(*args):
    subprocess.run(["openssl", *args], check=True, capture_output=True)


class Release(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        """Throwaway keys, made for this run only."""
        folder = tempfile.TemporaryDirectory()
        cls.addClassCleanup(folder.cleanup)
        cls.keys = []
        for name in ("one", "other"):
            private = os.path.join(folder.name, name + ".pem")
            public = os.path.join(folder.name, name + ".pub.pem")
            openssl("ecparam", "-name", "prime256v1", "-genkey", "-noout", "-out", private)
            openssl("ec", "-in", private, "-pubout", "-out", public)
            with open(private) as file:
                cls.keys.append((file.read(), public))

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = folder.name
        os.makedirs(os.path.join(self.root, "scripts"))
        os.makedirs(os.path.join(self.root, "dist"))
        shutil.copy(os.path.join(SCRIPTS, "release.sh"), os.path.join(self.root, "scripts"))
        shutil.copy(os.path.join(SCRIPTS, "..", "partitions_fnk0104s.csv"), self.root)
        self.key, self.public = self.keys[0]
        shutil.copy(self.public, os.path.join(self.root, "update_public_key.pem"))
        for name in ASSETS:
            self.write("dist/" + name, "content of " + name)
        self.git("init", "-q")
        self.commit()
        self.git("update-ref", "refs/remotes/origin/main", "HEAD")
        # publish asks origin for the tags.
        self.git("remote", "add", "origin", ".")
        for tag in ("v1.2.3", "v1.9.0"):
            self.git("tag", tag)

    def git(self, *args):
        identity = ["-c", "user.name=t", "-c", "user.email=t@t", "-c", "commit.gpgsign=false"]
        identity += ["-c", "tag.gpgsign=false", "-c", "core.hooksPath=/dev/null"]
        return subprocess.check_output(["git", *identity, *args], cwd=self.root, text=True).strip()

    def commit(self, message="c"):
        self.git("commit", "-q", "--allow-empty", "--cleanup=verbatim", "-m", message)

    def head(self):
        return self.git("rev-parse", "HEAD")

    def write(self, name, text):
        with open(os.path.join(self.root, name), "w") as file:
            file.write(text)

    def release(self, *args, **env):
        return subprocess.run(
            [os.path.join(self.root, "scripts", "release.sh"), *args],
            env={**os.environ, "UPDATE_SIGNING_KEY": "", **env},
            cwd=self.root,
            capture_output=True,
            text=True,
            check=False,
        )

    def assert_ok(self, result):
        self.assertEqual(result.returncode, 0, result.stderr)

    def assert_fails(self, result, message):
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(message, result.stderr)

    def sign(self):
        return self.release("sign", "v1.2.3", "dist", UPDATE_SIGNING_KEY=self.key)

    def test_only_a_version_tag_is_released(self):
        self.assert_ok(self.release("check", "v10.0.3"))
        for tag in ("v1.0", "v1.0.0-rc1", "1.0.0", "v1.0.0.1", "companion-app-final", "v1.0.0\nx"):
            with self.subTest(tag):
                self.assert_fails(self.release("check", tag), "not vX.Y.Z")

    def test_a_commit_on_main_is_accepted_also_after_main_moved_on(self):
        released = self.head()
        self.commit()
        self.git("update-ref", "refs/remotes/origin/main", "HEAD")
        self.assert_ok(self.release("onmain", released))

    def test_a_commit_beside_main_is_refused(self):
        self.commit()
        self.assert_fails(self.release("onmain", self.head()), "not on main")

    def test_a_commit_is_refused_when_main_is_unknown(self):
        self.git("update-ref", "-d", "refs/remotes/origin/main")
        self.assert_fails(self.release("onmain", self.head()), "not on main")

    def test_nothing_is_signed_for_a_commit_beside_main(self):
        self.commit()
        self.assert_fails(self.sign(), "not on main")
        with open(os.path.join(self.root, "dist", "manifest.sig")) as file:
            self.assertEqual(file.read(), "content of manifest.sig")

    def test_nothing_is_published_for_a_commit_beside_main(self):
        self.commit()
        result, calls = self.publish()
        self.assert_fails(result, "not on main")
        self.assertEqual(calls, [])

    def test_nothing_is_published_for_a_tag_of_another_commit(self):
        for kind in (["-f"], ["-f", "-a", "-m", "t"]):
            with self.subTest(kind):
                self.setUp()
                self.commit()
                self.git("update-ref", "refs/remotes/origin/main", "HEAD")
                self.git("tag", *kind, "v1.2.3", "HEAD~1")
                result, calls = self.publish()
                self.assert_fails(result, "already exists on another commit")
                self.assertEqual(calls, [])

    def test_an_annotated_tag_of_the_same_commit_is_no_obstacle(self):
        self.git("tag", "-f", "-a", "-m", "t", "v1.2.3")
        result, _ = self.publish()
        self.assert_ok(result)

    def test_nothing_is_published_when_the_tags_cannot_be_asked(self):
        self.git("remote", "set-url", "origin", "nowhere")
        result, calls = self.publish()
        self.assert_fails(result, "cannot ask origin")
        self.assertEqual(calls, [])

    def test_a_release_needs_the_public_key(self):
        os.remove(os.path.join(self.root, "update_public_key.pem"))
        self.assert_fails(self.release("check", "v1.0.0"), "No update_public_key.pem")

    def test_a_private_key_in_place_of_the_public_one_is_refused(self):
        self.write("update_public_key.pem", self.key)
        self.assert_fails(self.release("check", "v1.0.0"), "public key")

    def test_the_firmware_must_fit_its_slot(self):
        with open(os.path.join(self.root, "big.bin"), "wb") as file:
            file.truncate(0x600000)
        self.assert_ok(self.release("size", "big.bin"))
        with open(os.path.join(self.root, "big.bin"), "ab") as file:
            file.write(b"x")
        self.assert_fails(self.release("size", "big.bin"), "does not fit")

    def history(self, *messages, tag="v1.2.3"):
        """A released commit, and one commit per message after it."""
        self.git("tag", "-d", "v1.2.3", "v1.9.0")
        if tag:
            self.git("tag", tag)
        for message in messages:
            self.commit(message)

    def assert_next(self, version):
        result = self.release("next")
        self.assert_ok(result)
        self.assertEqual(result.stdout, version + "\n")

    def test_the_commits_since_the_last_version_name_the_next_one(self):
        for messages, version in (
            (["fix: a"], "v1.2.4"),
            (["docs: a", "Update README"], "v1.2.4"),
            (["fix: a", "feat: b", "fix: c"], "v1.3.0"),
            (["feat(view): a"], "v1.3.0"),
            (["feature: a", "fix: feat: b", 'Revert "feat!: c"'], "v1.2.4"),
            (["feat!: a"], "v2.0.0"),
            (["fix(mvv)!: a", "feat: b"], "v2.0.0"),
            (["fix: a\n\nBREAKING CHANGE: b"], "v2.0.0"),
            (["fix: a\n\nbody\n\nBREAKING-CHANGE: b"], "v2.0.0"),
            (["docs: a\n\nThis is no BREAKING CHANGE: at all"], "v1.2.4"),
        ):
            with self.subTest(messages):
                self.setUp()
                self.history(*messages)
                self.assert_next(version)

    def test_the_first_version_is_1_0_0(self):
        self.history("feat!: a", tag=None)
        self.git("tag", "companion-app-final")
        self.assert_next("v1.0.0")

    def test_only_version_tags_on_the_way_here_count(self):
        self.history("fix: a", tag="v1.9.0")
        self.git("tag", "v1.10.0")
        for tag in ("v2.0.0-rc1", "v3.0", "v4.0.0.1", "companion-app-final"):
            self.git("tag", tag)
        self.commit("fix: b")
        self.git("checkout", "-qb", "beside", "HEAD~1")
        self.commit("fix: beside")
        self.git("tag", "v9.0.0")
        self.git("checkout", "-q", "-")
        self.assert_next("v1.10.1")

    def test_a_merge_is_no_change_but_what_it_brings_is(self):
        self.history()
        self.git("checkout", "-qb", "topic")
        self.commit("fix: a")
        self.git("checkout", "-q", "-")
        self.git("merge", "-q", "--no-ff", "-m", "feat!: merge", "topic")
        self.assert_next("v1.2.4")

    def test_without_new_commits_there_is_no_next_version(self):
        self.history()
        self.assert_fails(self.release("next"), "no new commits since v1.2.3")

    def test_the_summary_names_version_commit_and_changes(self):
        self.history("fix: a", "feat: b")
        result = self.release("summary", "v1.3.0")
        self.assert_ok(result)
        for line in ("## Publish v1.3.0", "Commit: " + self.head(), "Version before: v1.2.3"):
            self.assertIn(line, result.stdout)
        self.assertRegex(result.stdout, r"\n    \w+ feat: b\n    \w+ fix: a\n$")

    def test_the_first_summary_lists_all_commits(self):
        self.history("fix: a", tag=None)
        result = self.release("summary", "v1.0.0")
        self.assert_ok(result)
        self.assertIn("Version before: none", result.stdout)
        self.assertRegex(result.stdout, r"\n    \w+ fix: a\n    \w+ c\n$")

    def test_a_commit_subject_stays_inside_its_code_block(self):
        self.history("```\r# out <img src=x> $(touch owned) `touch owned`\n# still the subject")
        result = self.release("summary", "v1.2.4")
        self.assert_ok(result)
        changes = result.stdout.split("Commits since then:\n\n")[1]
        self.assertNotIn("\r", changes)
        for line in changes.splitlines():
            self.assertTrue(line.startswith("    "), line)
        self.assertFalse(os.path.exists(os.path.join(self.root, "owned")))

    def test_the_signed_manifest_names_version_size_and_checksum(self):
        self.assert_ok(self.sign())
        with open(os.path.join(self.root, "dist", "manifest.json")) as file:
            manifest = json.load(file)
        self.assertEqual(manifest["version"], "v1.2.3")
        self.assertEqual(manifest["size"], len("content of firmware.bin"))
        checksum = hashlib.sha256(b"content of firmware.bin").hexdigest()
        self.assertEqual(manifest["sha256"], checksum)
        self.assert_ok(self.release("verify", "dist"))

    def test_signing_never_shows_or_stores_the_key(self):
        result = self.sign()
        secret = self.key.splitlines()[1]
        self.assertNotIn(secret, result.stdout + result.stderr)
        for folder, _, names in os.walk(self.root):
            for name in names:
                with open(os.path.join(folder, name), "rb") as file:
                    self.assertNotIn(secret.encode(), file.read(), name)

    def test_without_the_secret_nothing_is_signed(self):
        self.assert_fails(self.release("sign", "v1.2.3", "dist"), "UPDATE_SIGNING_KEY")

    def test_the_wrong_key_is_caught(self):
        self.key = self.keys[1][0]
        self.assert_fails(self.sign(), "signature does not match")

    def test_changed_firmware_or_manifest_is_caught(self):
        self.assert_ok(self.sign())
        self.write("dist/firmware.bin", "content of firmware.biN")
        self.assert_fails(self.release("verify", "dist"), "firmware does not match")
        self.write("dist/firmware.bin", "content of firmware.bin")
        with open(os.path.join(self.root, "dist", "manifest.json")) as file:
            manifest = file.read()
        self.write("dist/manifest.json", manifest.replace("v1.2.3", "v9.2.3"))
        self.assert_fails(self.release("verify", "dist"), "signature does not match")

    def broken_tool(self, name, when, then):
        """Puts a stand-in for a tool on PATH, that fails for one kind of call."""
        folder = os.path.join(self.root, "broken")
        os.makedirs(folder, exist_ok=True)
        path = os.path.join(folder, name)
        with open(path, "w") as file:
            real = shutil.which(name)
            file.write(
                '#!/bin/sh\ncase "$*" in %s) %s ;; esac\nexec %s "$@"\n' % (when, then, real)
            )
        os.chmod(path, 0o755)
        return folder + os.pathsep + os.environ["PATH"]

    def test_a_checksum_that_cannot_be_made_stops_signing_and_verifying(self):
        self.assert_ok(self.sign())
        for then in ("exit 1", "echo; exit 0", 'echo "abc *file"; exit 0'):
            with self.subTest(then):
                path = self.broken_tool("openssl", '"dgst -sha256 -r "*', then)
                signed = self.release(
                    "sign", "v1.2.3", "dist", UPDATE_SIGNING_KEY=self.key, PATH=path
                )
                self.assert_fails(signed, "no SHA-256")
                self.assert_fails(self.release("verify", "dist", PATH=path), "no SHA-256")

    def test_a_missing_file_has_no_size_and_does_not_fit(self):
        self.assert_fails(self.release("size", "nothing.bin"), "cannot read nothing.bin")

    def publish(self, tag="v1.2.3", releases=(), down="", refused=""):
        """releases: (tag, is draft, is latest) as GitHub lists them."""
        self.write("gh", GH)
        os.chmod(os.path.join(self.root, "gh"), 0o755)
        log = os.path.join(self.root, "gh.log")
        if os.path.exists(log):
            os.remove(log)
        result = self.release(
            "publish",
            tag,
            "dist",
            PATH=self.root + os.pathsep + os.environ["PATH"],
            GH_LOG=log,
            GH_DOWN=down,
            GH_REFUSES=refused,
            RELEASES="".join("%s %s %s\n" % release for release in releases),
        )
        calls = []
        if os.path.exists(log):
            with open(log) as file:
                calls = [line for line in file.read().splitlines() if "release list" not in line]
        return result, calls

    def test_uploads_everything_to_a_draft_and_publishes_it_last(self):
        result, calls = self.publish(releases=[("v1.2.2", "false", "true")])
        self.assert_ok(result)
        self.assertEqual(len(calls), 2)
        create = "release create v1.2.3 --draft --target %s " % self.head()
        self.assertTrue(calls[0].startswith(create), calls[0])
        for name in ASSETS:
            self.assertIn("dist/" + name, calls[0])
        self.assertEqual(calls[1], "release edit v1.2.3 --draft=false --latest")

    def test_a_failed_upload_says_what_else_can_cause_it(self):
        result, _ = self.publish(refused="yes")
        self.assert_fails(result, ".github/workflows")

    def test_publishes_the_first_release(self):
        result, calls = self.publish()
        self.assert_ok(result)
        self.assertEqual(len(calls), 2)

    def test_nothing_is_published_when_the_releases_cannot_be_listed(self):
        result, calls = self.publish(down="yes")
        self.assert_fails(result, "cannot list the releases")
        self.assertEqual(calls, [])

    def test_replaces_the_draft_of_a_failed_run(self):
        result, calls = self.publish(releases=[("v1.2.3", "true", "false")])
        self.assert_ok(result)
        self.assertEqual(calls[0], "release delete v1.2.3 --yes")

    def test_never_replaces_a_published_release(self):
        result, calls = self.publish(releases=[("v1.2.3", "false", "false")])
        self.assert_fails(result, "already published")
        self.assertEqual(calls, [])

    def test_the_latest_release_never_goes_back(self):
        for tag, latest in (("v1.9.0", "v1.10.0"), ("v1.2.3", "v2.0.0")):
            with self.subTest(tag):
                result, calls = self.publish(tag=tag, releases=[(latest, "false", "true")])
                self.assert_fails(result, "not newer")
                self.assertEqual(calls, [])


if __name__ == "__main__":
    unittest.main()

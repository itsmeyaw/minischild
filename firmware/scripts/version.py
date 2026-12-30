# The version the firmware reports: the git tag for a release build, anything else for the rest.
# Run it to print the version of this checkout.
import os
import subprocess


def git(folder, *args):
    return subprocess.check_output(
        ["git", *args], cwd=folder, stderr=subprocess.DEVNULL, universal_newlines=True
    ).strip()


def firmware_version(folder):
    try:
        version = git(folder, "describe", "--tags", "--match", "v*", "--always", "--dirty")
        # --dirty does not see new files, and PlatformIO compiles them too.
        if not version.endswith("-dirty") and git(folder, "status", "--porcelain"):
            version += "-dirty"
        return version
    except (OSError, subprocess.CalledProcessError):
        return "unknown"


if __name__ == "__main__":
    print(firmware_version(os.path.dirname(os.path.abspath(__file__))))

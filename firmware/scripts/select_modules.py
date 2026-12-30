# Builds everything under src/ except the Mac-only simulator/ and the view and provider folders,
# plus the picked view and provider. With custom_device, src/device/ takes the place of src/main.cpp.
# The VIEW and PROVIDER environment variables override custom_view and custom_provider in
# platformio.ini. Also defines FIRMWARE_VERSION from git describe.
import os
import subprocess
import sys

Import("env")


def firmware_version(project_dir):
    try:
        return subprocess.check_output(
            ["git", "describe", "--tags", "--match", "v*", "--always", "--dirty"],
            cwd=project_dir,
            stderr=subprocess.DEVNULL,
            universal_newlines=True,
        ).strip()
    except (OSError, subprocess.CalledProcessError):
        return "unknown"


src = env.subst("$PROJECT_SRC_DIR")
selected = {}
for kind, variable in (("view", "VIEW"), ("provider", "PROVIDER")):
    name = os.environ.get(variable) or env.GetProjectOption("custom_" + kind)
    kind_dir = os.path.join(src, kind)
    if not os.path.isdir(os.path.join(kind_dir, name)):
        choices = sorted(
            d for d in os.listdir(kind_dir) if os.path.isdir(os.path.join(kind_dir, d))
        )
        sys.stderr.write(
            "%s=%s: no src/%s/%s/ (available: %s)\n"
            % (variable, name, kind, name, ", ".join(choices))
        )
        env.Exit(1)
    selected[kind] = name

version = firmware_version(env.subst("$PROJECT_DIR"))
print(
    "Building view=%(view)s provider=%(provider)s firmware=%(version)s"
    % dict(selected, version=version)
)
env.Append(CPPDEFINES=[("FIRMWARE_VERSION", env.StringifyMacro(version))])
sources = [
    "+<*>",
    "-<view/>",
    "-<provider/>",
    "-<simulator/>",
    "-<device/>",
    "+<view/%s/>" % selected["view"],
    "+<provider/%s/>" % selected["provider"],
]
if env.GetProjectOption("custom_device", ""):
    sources += ["-<main.cpp>", "+<device/>"]
env.Replace(SRC_FILTER=sources)

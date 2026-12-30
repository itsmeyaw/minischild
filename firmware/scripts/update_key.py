# Compiles firmware/update_public_key.pem, the key updates are signed with (ADR 0012), into the
# firmware. Without the file the key is empty, so that a development build still works.
import os
import re

PEM = re.compile(r"-----BEGIN PUBLIC KEY-----\n[A-Za-z0-9+/=\n]+-----END PUBLIC KEY-----\n?")


def header(pem):
    if pem is None:
        lines = ' ""'
    elif PEM.fullmatch(pem):
        lines = "".join('\n    "%s\\n"' % line for line in pem.splitlines())
    else:
        # Anything else could put the private key into a published firmware.
        raise ValueError("update_public_key.pem must hold one PUBLIC KEY and nothing else")
    return "#pragma once\n\ninline constexpr char kUpdatePublicKey[] =%s;\n" % lines


def write_header(env):
    path = os.path.join(env.subst("$PROJECT_DIR"), "update_public_key.pem")
    pem = None
    if os.path.exists(path):
        with open(path) as file:
            pem = file.read()
    folder = os.path.join(env.subst("$BUILD_DIR"), "generated")
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, "update_key.h"), "w") as file:
        file.write(header(pem))
    env.Append(CPPPATH=[folder])


if "Import" in globals():  # run by PlatformIO, not imported by a test
    Import("env")
    write_header(env)

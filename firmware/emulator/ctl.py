#!/usr/bin/env python3
"""Send one line to esp-emu's --control-tcp channel and print the reply.

usage: ctl.py HOST:PORT 'part lcd screenshot shot.png'
"""

import socket
import sys

if len(sys.argv) != 3:
    sys.exit(__doc__)
host, port = sys.argv[1].rsplit(":", 1)
with socket.create_connection((host, int(port)), timeout=20) as connection:
    connection.sendall((sys.argv[2] + "\n").encode())
    reply = connection.makefile().readline().rstrip()
print(reply)
sys.exit(0 if reply.startswith("ok") else 1)

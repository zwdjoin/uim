#!/usr/bin/env python3
"""Capture two explicitly selected macOS serial ports without flashing devices."""
import argparse
import os
from pathlib import Path
import select
import termios
import time
import tty

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--port-a", required=True)
    parser.add_argument("--port-b", required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--seconds", type=float, default=30)
    args = parser.parse_args()
    if args.port_a == args.port_b or args.seconds <= 0:
        parser.error("distinct ports and positive duration required")
    args.output.mkdir(parents=True, exist_ok=False)
    ports = {}
    files = []
    try:
        for role, name in (("A", args.port_a), ("B", args.port_b)):
            fd = os.open(name, os.O_RDONLY | os.O_NONBLOCK | os.O_NOCTTY)
            ports[fd] = role
            tty.setraw(fd)
            cfg = termios.tcgetattr(fd)
            cfg[4] = cfg[5] = termios.B115200
            cfg[2] |= termios.CLOCAL | termios.CREAD
            termios.tcsetattr(fd, termios.TCSANOW, cfg)
            files.append((args.output / (role + ".uart.log")).open("xb"))
        streams = dict(zip(("A", "B"), files))
        end = time.monotonic() + args.seconds
        while time.monotonic() < end:
            ready, _, _ = select.select(list(ports), [], [], min(0.5, max(0, end-time.monotonic())))
            for fd in ready:
                data = os.read(fd, 65536)
                if data:
                    streams[ports[fd]].write(data)
                    streams[ports[fd]].flush()
    finally:
        for fd in ports:
            os.close(fd)
        for f in files:
            f.close()

if __name__ == "__main__":
    main()

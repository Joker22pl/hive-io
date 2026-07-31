"""Tiny JSON Lines terminal for ad-hoc HIVE-IO testing (H2+).

Usage:

    python tools/serial_terminal.py /dev/ttyACM0 115200

Reads lines from stdin, writes them to the serial port with '\n' if missing.
Prints responses from the serial port.
"""

from __future__ import annotations

import argparse
import sys


def main() -> int:
    parser = argparse.ArgumentParser(description="JSON Lines terminal for HIVE-IO")
    parser.add_argument("port", help="Serial port (e.g. /dev/ttyACM0)")
    parser.add_argument("baud", type=int, nargs="?", default=115200, help="Baud rate")
    args = parser.parse_args()

    print(f"[serial_terminal] would open {args.port} @ {args.baud}", file=sys.stderr)
    print("[serial_terminal] H0 stub — real pyserial in H2.", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())

"""Tiny JSON Lines terminal for ad-hoc HIVE-IO testing.

Usage:
    python tools/serial_terminal.py /dev/ttyACM0 115200

Reads JSON Lines commands from stdin (one per line) and writes them
to the serial port with a trailing newline. Prints responses from
the serial port to stdout.

Empty lines and lines starting with `#` are ignored (comments).
Send `quit` (or EOF via Ctrl+D) to disconnect cleanly.
"""

from __future__ import annotations

import argparse
import json
import sys
import threading
from typing import Any

try:
    import serial  # type: ignore[import-not-found]
except ImportError:  # pragma: no cover
    serial = None  # type: ignore[assignment]


def _decode_line(raw: bytes) -> str:
    return raw.decode("utf-8", errors="replace").rstrip("\r\n")


def _read_stdin_loop(write_line) -> None:
    """Background thread: forward stdin lines to the serial port."""
    try:
        for line in sys.stdin:
            text = line.rstrip("\n")
            if not text or text.startswith("#"):
                continue
            if text.strip().lower() in {"quit", "exit"}:
                write_line(b'"_host_quit_"\n')
                return
            payload = (text + "\n").encode("utf-8")
            try:
                write_line(payload)
            except Exception as e:
                sys.stderr.write(f"[write error] {e}\n")
                return
    except KeyboardInterrupt:
        return


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="JSON Lines terminal for HIVE-IO")
    parser.add_argument("port", help="Serial port (e.g. /dev/ttyACM0)")
    parser.add_argument("baud", type=int, nargs="?", default=115200, help="Baud rate")
    parser.add_argument(
        "--read-timeout",
        type=float,
        default=1.0,
        help="Per-line read timeout in seconds (default 1.0).",
    )
    args = parser.parse_args(argv)

    if serial is None:
        sys.stderr.write(
            "pyserial is required: install with `pip install pyserial`.\n"
        )
        return 2

    try:
        port = serial.Serial(
            port=args.port,
            baudrate=args.baud,
            timeout=args.read_timeout,
        )
    except Exception as e:
        sys.stderr.write(f"Failed to open {args.port} @ {args.baud}: {e}\n")
        return 1

    sys.stderr.write(
        f"[serial_terminal] connected to {args.port} @ {args.baud}\n"
        "[serial_terminal] type JSON Lines requests, one per line. "
        "'quit' or Ctrl+D to exit.\n"
    )

    stop = threading.Event()

    def stdin_loop() -> None:
        try:
            for line in sys.stdin:
                text = line.rstrip("\n")
                if not text or text.startswith("#"):
                    continue
                if text.strip().lower() in {"quit", "exit"}:
                    stop.set()
                    return
                payload = (text + "\n").encode("utf-8")
                try:
                    port.write(payload)
                except Exception as e:
                    sys.stderr.write(f"[write error] {e}\n")
                    stop.set()
                    return
        except KeyboardInterrupt:
            pass
        finally:
            stop.set()

    stdin_thread = threading.Thread(
        target=stdin_loop,
        name="serial-terminal-stdin",
        daemon=True,
    )
    stdin_thread.start()

    try:
        while not stop.is_set():
            raw = port.readline()
            if not raw:
                continue
            line = _decode_line(raw)
            if not line:
                continue
            try:
                obj: Any = json.loads(line)
            except json.JSONDecodeError:
                sys.stdout.write(line + "\n")
                sys.stdout.flush()
                continue
            sys.stdout.write(json.dumps(obj) + "\n")
            sys.stdout.flush()
    except KeyboardInterrupt:
        sys.stderr.write("\n[serial_terminal] interrupted.\n")
    finally:
        stop.set()
        stdin_thread.join(timeout=0.5)
        port.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
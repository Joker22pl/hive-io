"""HIVE-IO PTY mock — exposes a fake firmware over a real pseudo-terminal.

Used by integration tests and ad-hoc manual sessions. The firmware
runs in a background thread on the master side of a PTY pair; the
host side is exposed via `slave_path` (or via `SlaveSerialTransport`
which wraps the slave file descriptor in the same HiveIOTransport
interface used by SerialHiveIOClient).

Wire protocol: see `hive-core/docs/io-protocol.md`.

Safety contract: the same ESTOP blocking rules that the real firmware
must enforce (motor_enable_set and power_set are rejected when ESTOP
is active). The mock is intentionally faithful here so that downstream
tests validate the real firmware's behaviour against a known-good
implementation.
"""

from __future__ import annotations

import argparse
import json
import os
import pty
import select
import signal
import sys
import threading
import time
from dataclasses import dataclass, field
from pathlib import Path


PROTOCOL_VERSION = "0.1.0"


def _now_iso() -> str:
    return time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())


@dataclass
class HiveIOState:
    """Mutable channel state shared by the firmware loop."""

    power: dict[str, bool] = field(
        default_factory=lambda: {f"power_{n}": False for n in _POWER_NAMES}
    )
    boot: dict[str, bool] = field(
        default_factory=lambda: {f"boot_{n}": False for n in _BOOT_NAMES}
    )
    reset: dict[str, bool] = field(
        default_factory=lambda: {f"reset_{n}": True for n in _RESET_NAMES}
    )
    motor_enable: bool = False
    estop_active: bool = False
    state: str = "IDLE"
    firmware_version: str = "0.1.0-mock"


_POWER_NAMES = ("esp32_1", "esp32_2", "pico_1", "pico_2", "sensor_1", "aux_1", "host_1")
_BOOT_NAMES = ("esp32_1", "esp32_2", "pico_1")
_RESET_NAMES = ("esp32_1", "esp32_2", "pico_1")


def _ok_response(request_id: str, observed_state=None) -> dict:
    return {
        "protocol_version": PROTOCOL_VERSION,
        "request_id": request_id,
        "result": "ok",
        "observed_state": observed_state,
    }


def _err_response(request_id: str, code: str, message: str) -> dict:
    return {
        "protocol_version": PROTOCOL_VERSION,
        "request_id": request_id,
        "result": "error",
        "error_class": code,
        "message": message,
    }


def _state_snapshot(state: HiveIOState) -> dict:
    return {
        "state": state.state,
        "power": dict(state.power),
        "boot": dict(state.boot),
        "reset": dict(state.reset),
        "motor_enable": state.motor_enable,
        "estop_active": state.estop_active,
    }


def handle_request(req: dict, state: HiveIOState) -> dict:
    """Pure dispatcher — same logic the real firmware must implement."""
    cmd = req.get("command")
    if not isinstance(cmd, str):
        return _err_response(req.get("request_id", ""), "BAD_REQUEST", "missing 'command'")
    request_id = req.get("request_id", "")
    params = req.get("params") or {}

    if cmd == "get_status":
        return _ok_response(request_id, _state_snapshot(state))
    if cmd == "get_capabilities":
        channels = (
            list(state.power)
            + list(state.boot)
            + list(state.reset)
            + ["motor_enable"]
        )
        return _ok_response(request_id, {"channels": channels})
    if cmd == "firmware_version":
        return _ok_response(request_id, {"version": state.firmware_version})
    if cmd == "heartbeat":
        return _ok_response(request_id, "ack")
    if cmd == "safe_state":
        for k in state.power:
            state.power[k] = False
        for k in state.boot:
            state.boot[k] = False
        for k in state.reset:
            state.reset[k] = True
        state.motor_enable = False
        state.state = "SAFE"
        return _ok_response(request_id, _state_snapshot(state))
    if cmd == "power_set":
        ch = params.get("channel")
        if ch not in state.power:
            return _err_response(request_id, "UNKNOWN_CHANNEL", f"unknown channel: {ch}")
        if bool(params.get("state")) and state.estop_active:
            return _err_response(
                request_id,
                "SAFETY_INTERLOCK_OPEN",
                "cannot power on while ESTOP active",
            )
        state.power[ch] = bool(params.get("state"))
        return _ok_response(request_id, _state_snapshot(state))
    if cmd == "motor_enable_set":
        new_state = bool(params.get("state"))
        if new_state and state.estop_active:
            return _err_response(
                request_id,
                "SAFETY_INTERLOCK_OPEN",
                "cannot enable motors: ESTOP active",
            )
        state.motor_enable = new_state
        return _ok_response(request_id, _state_snapshot(state))
    if cmd == "estop_status":
        return _ok_response(
            request_id,
            "ACTIVE" if state.estop_active else "INACTIVE",
        )
    return _err_response(request_id, "UNKNOWN_COMMAND", f"unknown command: {cmd}")


def _read_line(fd: int) -> str | None:
    """Read a single JSON Lines line from fd. None on EOF or non-blocking timeout."""
    chunks: list[str] = []
    while True:
        ch = os.read(fd, 1)
        if not ch:
            return None
        c = ch.decode("utf-8", errors="replace")
        if c == "\n":
            return "".join(chunks)
        chunks.append(c)


def _write_line(fd: int, payload: dict) -> None:
    line = json.dumps(payload, separators=(",", ":")) + "\n"
    os.write(fd, line.encode("utf-8"))


def firmware_loop(master_fd: int, stop_event: threading.Event, state: HiveIOState) -> None:
    """Background loop: read JSON Lines requests, dispatch, write JSON Lines replies."""
    while not stop_event.is_set():
        ready, _, _ = select.select([master_fd], [], [], 0.05)
        if not ready:
            continue
        try:
            line = _read_line(master_fd)
        except OSError:
            return
        if line is None:
            return  # EOF — peer closed
        if not line.strip():
            continue
        try:
            req = json.loads(line)
        except json.JSONDecodeError:
            # Drop malformed lines silently — matches real firmware.
            continue
        resp = handle_request(req, state)
        try:
            _write_line(master_fd, resp)
        except OSError:
            return


@dataclass
class PtyHiveIOFirmware:
    """In-process PTY-backed fake firmware for integration tests."""

    master_fd: int
    slave_path: str
    state: HiveIOState = field(default_factory=HiveIOState)
    _thread: threading.Thread | None = None
    _stop: threading.Event = field(default_factory=threading.Event)

    @classmethod
    def start(cls) -> PtyHiveIOFirmware:
        master_fd, slave_fd = pty.openpty()
        slave_path = os.ttyname(slave_fd)
        # Keep the slave open for the lifetime of the firmware.
        self = cls(master_fd=master_fd, slave_path=slave_path)
        self._thread = threading.Thread(
            target=firmware_loop,
            args=(master_fd, self._stop, self.state),
            name="PtyHiveIOFirmware",
            daemon=True,
        )
        self._thread.start()
        return self

    def stop(self) -> None:
        self._stop.set()
        try:
            os.close(self.master_fd)
        except OSError:
            pass
        if self._thread is not None:
            self._thread.join(timeout=1.0)
            self._thread = None


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="HIVE-IO PTY mock")
    parser.add_argument(
        "--slave-path",
        type=Path,
        default=None,
        help="Print the slave PTY path to this file and exit (test harness mode).",
    )
    parser.add_argument(
        "--foreground",
        action="store_true",
        help="Run in foreground (default). Send SIGINT to stop.",
    )
    args = parser.parse_args(argv)

    firmware = PtyHiveIOFirmware.start()

    if args.slave_path is not None:
        args.slave_path.write_text(firmware.slave_path + "\n")
        # Test harness mode: keep running so the host can connect.
        try:
            signal.pause()
        except KeyboardInterrupt:
            pass
        finally:
            firmware.stop()
        return 0

    sys.stderr.write(f"HIVE-IO PTY mock — slave path: {firmware.slave_path}\n")
    sys.stderr.write("Press Ctrl+C to stop.\n")
    try:
        signal.pause()
    except KeyboardInterrupt:
        sys.stderr.write("\nStopping...\n")
    finally:
        firmware.stop()
    return 0


if __name__ == "__main__":
    sys.exit(main())
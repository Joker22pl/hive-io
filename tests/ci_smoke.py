"""CI smoke test for the HIVE-IO mock + serial terminal.

Spawns `tools/mock_hive_io.py` as a subprocess, opens the slave PTY
with pyserial, pipes a JSON Lines request through `tools/serial_terminal.py`,
and verifies the response is a valid `result: ok` envelope with the
expected channels.

Exit codes:
    0 — smoke passed
    1 — smoke failed (output on stderr)
    2 — environment not supported (PTY unavailable, missing dependency)
"""

from __future__ import annotations

import json
import os
import subprocess
import sys
import time
from pathlib import Path

THIS_DIR = Path(__file__).resolve().parent
MOCK_TOOL = THIS_DIR.parent / "tools" / "mock_hive_io.py"
TERM_TOOL = THIS_DIR.parent / "tools" / "serial_terminal.py"


def _probe_pty() -> bool:
    if not hasattr(os, "openpty"):
        return False
    try:
        import pty  # noqa: F401
    except ImportError:
        return False
    try:
        import serial  # noqa: F401
    except ImportError:
        return False
    return True


def _spawn_mock() -> tuple[subprocess.Popen, Path]:
    proc = subprocess.Popen(
        [sys.executable, str(MOCK_TOOL), "--foreground"],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
    )
    deadline = time.monotonic() + 5
    buf = b""
    slave_path: Path | None = None
    while time.monotonic() < deadline:
        chunk = proc.stderr.readline() if proc.stderr is not None else b""
        if not chunk:
            time.sleep(0.02)
            continue
        buf += chunk
        if b"slave path:" in buf:
            line = buf.decode().splitlines()[-1]
            slave_path = Path(line.split("slave path:")[-1].strip())
            break
    if slave_path is None:
        proc.kill()
        raise RuntimeError(f"mock did not announce a slave path; got: {buf!r}")
    return proc, slave_path


def _terminal_round_trip(slave_path: Path) -> list[dict]:
    """Drive the serial terminal with one request and return parsed responses."""
    proc = subprocess.Popen(
        [sys.executable, str(TERM_TOOL), str(slave_path), "115200"],
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
    )
    assert proc.stdin is not None and proc.stdout is not None
    proc.stdin.write(
        b'{"protocol_version":"0.1.0","request_id":"ci-1","command":"get_capabilities","params":{}}\n'
    )
    proc.stdin.flush()
    time.sleep(0.3)
    proc.stdin.write(b"quit\n")
    proc.stdin.flush()
    try:
        out, _ = proc.communicate(timeout=5)
    except subprocess.TimeoutExpired:
        proc.kill()
        out, _ = proc.communicate()
    return [json.loads(line) for line in out.decode("utf-8").splitlines() if line.strip()]


def main() -> int:
    if not _probe_pty():
        print("PTY / pyserial unavailable on this platform — skipping", file=sys.stderr)
        return 2
    if not MOCK_TOOL.is_file():
        print(f"missing mock tool: {MOCK_TOOL}", file=sys.stderr)
        return 1
    if not TERM_TOOL.is_file():
        print(f"missing terminal tool: {TERM_TOOL}", file=sys.stderr)
        return 1
    mock, slave = _spawn_mock()
    try:
        responses = _terminal_round_trip(slave)
        if not responses:
            print("no responses from terminal", file=sys.stderr)
            return 1
        first = responses[0]
        if first.get("result") != "ok":
            print(f"unexpected first response: {first}", file=sys.stderr)
            return 1
        if "channels" not in (first.get("observed_state") or {}):
            print(f"missing channels in response: {first}", file=sys.stderr)
            return 1
        print(json.dumps({"smoke": "ok", "channels": len(first["observed_state"]["channels"])}))
    finally:
        mock.terminate()
        try:
            mock.wait(timeout=2)
        except subprocess.TimeoutExpired:
            mock.kill()
    return 0


if __name__ == "__main__":
    sys.exit(main())
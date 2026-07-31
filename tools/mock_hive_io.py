"""Mock HIVE-IO for HIVE Core integration tests (H2+).

H0: file exists but the mock client is implemented in Python in
`hive-core/src/hive/io_controller/mock.py`. This is a thin wrapper
script for ad-hoc interactive testing.

H2: real mock that simulates a connected HIVE-IO over a virtual
serial port (socat / pseudoterminal). Useful for integration tests.
"""

from __future__ import annotations

import json
import sys
import time
from pathlib import Path


def main() -> int:
    """Print a fake HIVE-IO startup banner and one sample response."""
    print("HIVE-IO mock starting (host-side)...", file=sys.stderr)
    print(
        json.dumps(
            {
                "protocol_version": "0.1.0",
                "event": "BOOT_COMPLETE",
                "timestamp": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
            }
        )
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())

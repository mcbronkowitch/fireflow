"""Writes the clock-probe switch as a real header.

Same shape and same reason as write_shell_raw_spread.py: a bare -D is
invisible to make, and the script deletes the dependent objects itself. It
ALWAYS defines the symbol, position 0 included.

Why the switch exists: the play image prints nothing about the CLOCK jack, so
the tempo and the beat jitter of a patched clock were unmeasured on the board.
"""
import sys
from pathlib import Path


def main() -> int:
    if len(sys.argv) < 3 or sys.argv[2] not in {"0", "1"}:
        raise SystemExit(
            "usage: write_shell_clock_probe.py OUTPUT {0|1} [STALE_OBJECT...]")
    output = Path(sys.argv[1])
    # The script runs while the Makefile is parsed, so before any rule has
    # created build/.
    output.parent.mkdir(parents=True, exist_ok=True)
    content = "#define SHELL_CLOCK_PROBE %s\n" % sys.argv[2]
    if not output.is_file() or output.read_text(encoding="utf-8") != content:
        output.write_text(content, encoding="utf-8")
        for stale in sys.argv[3:]:
            Path(stale).unlink(missing_ok=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

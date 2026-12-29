#!/usr/bin/env python3
"""Exercise real CLI startup, level loading, rendering and teardown on Linux.

Boots every level headlessly through SDL's offscreen video driver, with and
without the touch-control preview overlay, and checks that malformed
command lines are rejected with a clear message instead of starting the game.

Usage: StartupSmokeTests.py path/to/Bugdom2
"""

import os
from pathlib import Path
import subprocess
import sys
import tempfile

NUM_LEVELS = 10
LEVEL_NAMES = ("Gnome Garden", "Sidewalk", "Fido", "Plumbing", "Playroom",
               "Closet", "Gutter", "Garbage", "Balsa", "Park")


def run(binary: Path, args: list[str], marker: str | None = None,
        rejection: str | None = None, extra_env: dict[str, str] | None = None) -> str:
    with tempfile.TemporaryDirectory(prefix="b2-smoke-", dir=os.environ.get("TMPDIR") or "/var/tmp") as scratch:
        env = os.environ.copy()
        env.update(
            SDL_VIDEODRIVER="offscreen",
            SDL_AUDIODRIVER="dummy",
            LIBGL_ALWAYS_SOFTWARE="1",
            HOME=scratch,
            XDG_CONFIG_HOME=scratch,
            XDG_CACHE_HOME=scratch,
            XDG_DATA_HOME=scratch,
            UBSAN_OPTIONS="halt_on_error=1:print_stacktrace=1",
            # Mesa/EGL keeps process-lifetime allocations after SDL unloads the
            # driver. Keep ASan/UBSan errors fatal; leak detection stays on in
            # the unit tests.
            ASAN_OPTIONS="halt_on_error=1:detect_leaks=0",
        )
        env.update(extra_env or {})
        result = subprocess.run([str(binary), *args], env=env,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                text=True, timeout=180)
        output = result.stdout
        if rejection is not None:
            passed = result.returncode != 0 and rejection in output and "SMOKE: PASS" not in output
        else:
            passed = result.returncode == 0 and marker in output
        if (not passed or "ERROR: AddressSanitizer" in output
                or "ERROR: LeakSanitizer" in output or "runtime error:" in output
                or "Game Fatal Alert:" in output):
            raise AssertionError(f"Startup failed for {args} (exit {result.returncode}):\n{output}")
        label = " ".join(args) if not extra_env else f"{' '.join(f'{k}={v}' for k, v in extra_env.items())} {' '.join(args)}"
        print(f"PASS: {label}", flush=True)
        return output


def main() -> None:
    binary = Path(sys.argv[1]).resolve(strict=True)

    for level in ("0", str(NUM_LEVELS + 1), "-1", "1.5", "garbage", ""):
        run(binary, ["--level", level, "--smoke-test-frames", "3"],
            rejection=f"Invalid --level value '{level}' (expected 1..{NUM_LEVELS})")
    for flag, values in (("--smoke-test-frames", ("0", "100001", "3x")),
                         ("--smoke-fixed-fps", ("9", "1001", "60fps")),
                         ("--smoke-seed", ("-1", "2147483648", "0x10"))):
        for value in values:
            run(binary, ["--level", "1", "--smoke-test-frames", "3", flag, value],
                rejection=f"Invalid {flag} value '{value}'")
    for flag in ("--level", "--smoke-test-frames", "--smoke-fixed-fps", "--smoke-seed"):
        run(binary, ["--level", "1", "--smoke-test-frames", "3", flag], rejection=f"{flag} requires a value")
    run(binary, ["--smoke-test-frames", "3"], rejection="--smoke-test-frames requires --level")
    run(binary, ["--level", "1", "--smoke-seed", "4"],
        rejection="--smoke-fixed-fps and --smoke-seed require --smoke-test-frames")

    for level in range(1, NUM_LEVELS + 1):
        print(f"-- level {level}: {LEVEL_NAMES[level - 1]}", flush=True)
        args = ["--level", str(level), "--smoke-test-frames", "3"]
        marker = f"SMOKE: PASS (3 frames on level {level},"
        run(binary, args, marker)
        # The touch overlay draws over every level type: on foot, tunnels and the balsa plane.
        run(binary, args, marker, extra_env={"B2_SMOKE_TOUCH_PREVIEW": "1"})

    # Floating-stick preview and a longer run with a non-default timestep and seed.
    run(binary, ["--level", "1", "--smoke-test-frames", "3"], "SMOKE: PASS (3 frames on level 1,",
        extra_env={"B2_SMOKE_TOUCH_PREVIEW": "floating"})
    run(binary, ["--level", "2", "--smoke-test-frames", "90", "--smoke-fixed-fps", "30", "--smoke-seed", "7"],
        "SMOKE: PASS (90 frames on level 2,")


if __name__ == "__main__":
    main()

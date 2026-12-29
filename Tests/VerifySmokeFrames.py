#!/usr/bin/env python3
"""Check that headless smoke frames are really rendered, and that two renderers agree.

Each binary renders the same frame of a few levels (fixed timestep and seed, so
the simulation is identical). Every frame must look like a 3D scene rather
than a blank or single-colour buffer. Given two binaries, typically the
OpenGL 3.3 core build and the OpenGL ES 3.0 build, their frames must match
within a small tolerance, which catches shader-path regressions that only
one renderer would show.

Usage: VerifySmokeFrames.py <primary_binary> [<comparison_binary>]
"""

from collections import Counter
import os
from pathlib import Path
import subprocess
import sys
import tempfile

# Gnome Garden (outdoor terrain, fog), Plumbing (tunnel spline mesh) and Balsa (flying).
LEVELS = (1, 4, 9)
FRAME = 30


def parse_ppm(path: Path) -> tuple[int, int, bytes]:
    raw = path.read_bytes()
    pos = 0
    tokens: list[bytes] = []
    while len(tokens) < 4:
        while pos < len(raw) and raw[pos] in b" \t\r\n":
            pos += 1
        if pos < len(raw) and raw[pos] == ord("#"):
            while pos < len(raw) and raw[pos] != ord("\n"):
                pos += 1
            continue
        start = pos
        while pos < len(raw) and raw[pos] not in b" \t\r\n#":
            pos += 1
        if pos == start:
            raise AssertionError(f"Malformed PPM header in {path}")
        tokens.append(raw[start:pos])

    if pos >= len(raw) or raw[pos] not in b" \t\r\n":
        raise AssertionError(f"Missing whitespace after PPM header in {path}")
    pos += 1

    magic, w_tok, h_tok, maxval_tok = tokens
    if magic != b"P6":
        raise AssertionError(f"Expected P6 PPM in {path}, got {magic!r}")
    width, height, maxval = int(w_tok), int(h_tok), int(maxval_tok)
    if maxval != 255 or width < 320 or height < 240:
        raise AssertionError(f"Unexpected PPM header in {path}: {width}x{height} maxval={maxval}")

    pixels = raw[pos:]
    expected = width * height * 3
    if len(pixels) != expected:
        raise AssertionError(f"PPM payload length mismatch in {path}: got {len(pixels)}, expected {expected}")
    return width, height, pixels


def dump_frame(binary: Path, level: int, out_ppm: Path, label: str) -> tuple[int, int, bytes]:
    with tempfile.TemporaryDirectory(prefix="b2-frame-smoke-", dir=os.environ.get("TMPDIR") or "/var/tmp") as scratch:
        env = os.environ.copy()
        env.update(
            SDL_VIDEODRIVER=env.get("SDL_VIDEODRIVER", "offscreen"),
            SDL_AUDIODRIVER="dummy",
            LIBGL_ALWAYS_SOFTWARE="1",
            HOME=scratch,
            XDG_CONFIG_HOME=scratch,
            XDG_CACHE_HOME=scratch,
            XDG_DATA_HOME=scratch,
            B2_SMOKE_FRAME_DUMP=str(out_ppm),
            UBSAN_OPTIONS="halt_on_error=1:print_stacktrace=1",
            ASAN_OPTIONS="halt_on_error=1:detect_leaks=0",
        )
        env.pop("B2_SMOKE_TOUCH_PREVIEW", None)
        env.pop("B2_SMOKE_FRAME_DUMP_INDEX", None)
        args = [str(binary), "--level", str(level), "--smoke-test-frames", str(FRAME),
                "--smoke-fixed-fps", "60", "--smoke-seed", "12345"]
        result = subprocess.run(args, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                text=True, timeout=180)
        if (result.returncode != 0 or f"SMOKE: dumped frame {FRAME} " not in result.stdout
                or "SMOKE: PASS" not in result.stdout):
            raise AssertionError(f"{label} level {level} frame dump failed (exit {result.returncode}):\n{result.stdout}")
        if not out_ppm.is_file():
            raise AssertionError(f"{label} did not create {out_ppm}")

    width, height, pixels = parse_ppm(out_ppm)
    counts: Counter[bytes] = Counter(pixels[i:i + 3] for i in range(0, len(pixels), 3))
    distinct_colors = len(counts)
    top_color, top_count = counts.most_common(1)[0]
    top_fraction = top_count / (width * height)

    if distinct_colors < 100:
        raise AssertionError(f"{label} level {level} rendered only {distinct_colors} distinct colors "
                             "(expected >= 100); the frame looks blank or broken")
    if top_fraction > 0.85:
        raise AssertionError(f"{label} level {level} frame is {top_fraction * 100:.1f}% a single color "
                             f"{tuple(top_color)}; expected a rendered 3D scene")

    print(f"PASS: {label} level {level} rendered {width}x{height} "
          f"({distinct_colors} distinct colors, top color {top_fraction * 100:.1f}%)", flush=True)
    return width, height, pixels


def compare_frames(a: tuple[int, int, bytes], b: tuple[int, int, bytes], level: int,
                   label_a: str, label_b: str) -> None:
    wa, ha, pa = a
    wb, hb, pb = b
    if (wa, ha) != (wb, hb):
        raise AssertionError(f"Resolution mismatch on level {level}: {label_a} is {wa}x{ha}, {label_b} is {wb}x{hb}")

    total_pixels = wa * ha
    total_abs_diff = 0
    large_diff_pixels = 0
    for i in range(0, len(pa), 3):
        dr = abs(pa[i] - pb[i])
        dg = abs(pa[i + 1] - pb[i + 1])
        db = abs(pa[i + 2] - pb[i + 2])
        total_abs_diff += dr + dg + db
        if dr > 8 or dg > 8 or db > 8:
            large_diff_pixels += 1

    mad = total_abs_diff / (total_pixels * 3)
    diff_frac = large_diff_pixels / total_pixels
    if mad > 2.0 or diff_frac > 0.01:
        raise AssertionError(f"{label_a} vs {label_b} parity failed on level {level}: MAD={mad:.3f} (limit 2.0), "
                             f"pixels with delta>8={diff_frac * 100:.2f}% (limit 1.0%)")
    print(f"PASS: {label_a} vs {label_b} parity on level {level} "
          f"(MAD={mad:.4f}, pixels delta>8={diff_frac * 100:.3f}%)", flush=True)


def main() -> None:
    if len(sys.argv) not in (2, 3):
        print(f"Usage: {sys.argv[0]} <primary_binary> [<comparison_binary>]", file=sys.stderr)
        sys.exit(2)

    bin_a = Path(sys.argv[1]).resolve(strict=True)
    bin_b = Path(sys.argv[2]).resolve(strict=True) if len(sys.argv) == 3 else None

    with tempfile.TemporaryDirectory(prefix="b2-ppm-", dir=os.environ.get("TMPDIR") or "/var/tmp") as tmpdir:
        tmp = Path(tmpdir)
        for level in LEVELS:
            frame_a = dump_frame(bin_a, level, tmp / f"primary-{level}.ppm", bin_a.parent.name)
            if bin_b is not None:
                frame_b = dump_frame(bin_b, level, tmp / f"comparison-{level}.ppm", bin_b.parent.name)
                compare_frames(frame_a, frame_b, level, bin_a.parent.name, bin_b.parent.name)


if __name__ == "__main__":
    main()

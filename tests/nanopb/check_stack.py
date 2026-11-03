#!/usr/bin/env python3
"""Check compiler-estimated Cortex-M7 stack frames from GCC -fstack-usage files.

These are per-function regression budgets, not a measured thread high-water mark.
"""
import pathlib
import sys

MAX_FRAME = 4096
MAX_QR_FRAME = 2048
MAX_FIT_PLUS_QR = 5120
SEGMENTED_MODELS = ("SplineCubicModel", "MultiLineModel", "PolyModel")


def main():
    frames = []
    for path in pathlib.Path(sys.argv[1]).glob("*.su"):
        for line in path.read_text(errors="replace").splitlines():
            fields = line.split("\t")
            if len(fields) >= 3 and fields[1].isdigit():
                frames.append((int(fields[1]), fields[0].split(":")[-1], fields[0]))
    if not frames:
        sys.exit("No -fstack-usage output found")

    for size, name, _ in sorted(frames, reverse=True)[:8]:
        print(f"{size:6d} B  {name}")

    oversized = [frame for frame in frames if frame[0] > MAX_FRAME]
    if oversized:
        sys.exit(f"Frames above {MAX_FRAME} B: {oversized}")

    qr = [size for size, _, text in frames if "least_squares_inplace" in text]
    if not qr or max(qr) > MAX_QR_FRAME:
        sys.exit(f"least_squares_inplace frame {qr} is above {MAX_QR_FRAME} B")

    for model in SEGMENTED_MODELS:
        fits = [size for size, _, text in frames if f"{model}::fit" in text]
        if not fits:
            sys.exit(f"No frame found for {model}::fit")
        total = max(fits) + max(qr)
        print(f"{model}::fit + QR = {total} B")
        if total > MAX_FIT_PLUS_QR:
            sys.exit(f"{model} fit plus QR is above {MAX_FIT_PLUS_QR} B")
    print(f"PASS: {len(frames)} frames within budget")


if __name__ == "__main__":
    main()

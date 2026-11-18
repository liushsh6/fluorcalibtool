#!/usr/bin/env python3
"""Check compiler-estimated Cortex-M7 stack frames from GCC -fstack-usage files.

These are compiler-estimated per-function and selected nested-chain budgets,
not a measured thread high-water mark. Chains exclude external libm routines,
interrupts and the caller's task stack. Inlined helpers are already included
in their surviving caller's compiler frame and therefore contribute no extra
standalone frame.
"""
import pathlib
import sys

MAX_FRAME = 4096
MAX_QR_FRAME = 2048
MAX_FIT_PLUS_QR = 5120
SEGMENTED_MODELS = ("SplineCubicModel", "MultiLineModel", "PolyModel")


def polynomial_chains(frames, qr_frame):
    """Bound the actual polynomial paths, including shared expression helpers.

    The call structure follows ElisaPolynomialFit/ElisaFloatExpr. Sequential
    phases use max(), nested calls add their live frames. Missing helper frames
    are allowed: an optimizer can inline them into a recorded caller frame.
    """
    def frame(signature):
        return max((size for size, _, text in frames if signature in text), default=0)

    wide = 'elisa_polynomial_precision::'
    phase = 'elisa_polynomial_detail::'
    normalize = frame(wide+'normalize(')
    add = frame(wide+'add_full(')+normalize
    multiply = frame(wide+'multiply_full(')+normalize
    rounding = frame(wide+'rounded(')+normalize
    plus = frame(wide+'operator+(')+max(add, rounding)
    minus = frame(wide+'operator-(')+max(add, rounding)
    times = frame(wide+'operator*(')+max(multiply, rounding)
    divide = frame(wide+'operator/(')+max(add, multiply, rounding)
    root = frame(wide+'sqrt(')+max(add, multiply, rounding)
    absolute = frame(wide+'fabs(')
    arithmetic = max(plus, minus, times, divide, root, absolute,
                     frame(wide+'StoredDouble::operator+=(')+plus,
                     frame(wide+'StoredDouble::operator/=(')+divide)
    hypot = frame(phase+'hypot0(')+max(plus, times, divide, root, absolute)
    shift = frame(phase+'qr_shift(')+max(
        frame(phase+'initial_shift(')+arithmetic,
        frame(phase+'finish_shift(')+arithmetic, hypot)
    rotations = frame(phase+'rotate_columns(')+arithmetic
    diagonal = frame(phase+'diagonalize(')+max(shift, rotations, hypot, arithmetic)
    phases = max(frame(phase+'reduce_bidiagonal(')+arithmetic,
                 frame(phase+'accumulate_right(')+arithmetic,
                 frame(phase+'accumulate_left(')+arithmetic, diagonal)
    svd = frame(phase+'svd(')+phases
    solve = frame('solvers::elisa_polynomial_fit(')+max(svd, arithmetic)
    # CalibEngine enters the inherited diagnostic adapter before Poly::fit.
    entry = (frame('CalibEngine::fit(')+frame('ICalibModel::fit_with_diagnostics(')
             + frame('PolyModel::fit('))
    return {
        'Poly SVD chain': entry+frame('PolyModel::fit_compatible(')+solve,
        'Poly QR fallback chain': entry+frame('PolyModel::fit_regression(')+qr_frame,
    }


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
    if any('ElisaPolynomialFit.hpp' in text or 'PolyModel::fit_compatible(' in text
           for _, _, text in frames):
        print('Polynomial chains: compiler estimates excluding external libm')
        for name, total in polynomial_chains(frames, max(qr)).items():
            print(f'{name} = {total} B')
            if total > MAX_FIT_PLUS_QR:
                sys.exit(f'{name} is above {MAX_FIT_PLUS_QR} B: {total} B')
    print(f"PASS: {len(frames)} frames within budget")


if __name__ == "__main__":
    main()

# Calibration fitting regression matrix

Baseline: commit c861099a069acec1ed4f0665774827c80e307647.
The baseline test commit precedes any implementation changes.

## Algorithms
Run every test category against all 13 registered algorithms unless the domain
is mathematically inapplicable: Linear, Log, Exp, Power, Hill, Logistic3P,
Logistic4P, Logistic5P, Exp5P, MMF, SplineCubic, MultiLine, Poly.

## Categories
1. Factory: all supported IDs, invalid IDs, correct method/proto oneof.
2. Samples: null, zero, one, below minimum, exactly minimum, 16, 17,
   mismatched x/y, NaN, infinities, repeated and unsorted concentrations.
3. Domain: negative, zero, strictly positive x; constant responses,
   increasing/decreasing curves, near-zero gradients, close x-spacing,
   invalid/exact domain endpoints and out-of-range extrapolation.
4. Fit: golden synthetic reference, noisy and degenerate data,
   monotonicity, rank deficiency, known non-convergence, stable parameters,
   failure atomicity and no state leakage.
5. Segments: 1/2/12 segments, knots at calibrators, duplicate/reversed/
   out-of-range/non-calibrator knots, C0/C1/C2 continuity as applicable,
   polynomial degrees 2/3/4/5, underdetermined fits.
6. Evaluation: forward/inverse reference values, descending directions,
   endpoints, clamping, NaN and unique inverse handling.
7. Codec: Protobuf PC/nanopb MCU, round-trip precision, invalid/truncated/
   oversized/corrupted bytes, wrong method/oneof, float rounding,
   capacity bounds, and failure atomicity.
8. Portability: no Eigen requirement, no heap allocation on MCU model
   creation/evaluation, fixed-memory limits, consistent wire schema,
   PC/MCU golden vector parity.
9. UI: previews match fitted results, manual segment changes, saved knots,
   invalid configuration status and formatting.

Existing coverage: tests/CalibModelRangeTest.cpp, SegmentConfigDlgTest.cpp.
Additional executable: CalibModelRobustnessTest.

## Gate
- Existing tests and new regression cases must pass on the baseline when
  intended as characterization; new safety invariants may be red initially,
  and must be green before the refactor is considered complete.
- Run CTest on Linux/Windows/macOS and run MCU nanopb parity tests against
  the same golden vectors. A single successful desktop build is not enough.
- Compare new and old coefficients and forward/inverse outputs on approved
  reference vectors; intentional behavior changes must be explicitly listed.

## Added fitted-model and portability matrix (2026-10-29)

- 13 independently generated curves are passed through real `fit()`,
  with model-specific relative RMSE thresholds.
- 64 deterministic adversarial inputs per model (832 total; seed
  `0x3b4192f1`) cover 2..16 points, duplicates, invalid samples,
  noisy/negative responses and manual segment knots.
- PC and MCU test 13-model `FitResult` decoding, re-encoding and parity
  with existing model forward calculations.
- GCC/Clang, model tests, ASan/UBSan and nanopb no-exceptions/no-rtti CI.

## Native-model architecture gate (2026-10-29)

- `PureModelHeaders.cpp`: GCC and Clang compile all 13 model headers with
  neither Qt nor protobuf generated headers available, using `-Werror`.
- `PureModelRuntime.cpp`: GCC and Clang execute all 13 analytical fitting
  benchmarks using `NoWire.cpp` and the original numerical solvers.
  Uses `-O2 -fno-exceptions -fno-rtti` with no protocol library.
- Native fixed-capacity parameters must serialize to exactly the previous
  PC / nanopb wire values, verified by matching serialized message bytes.
- `ModelFactory` no longer registers codec adapters alongside models.

## Intentional MMF inverse boundary correction (2026-10-30)

The legacy MMF inverse returned the wrong concentration endpoint for response
values outside the asymptotes of a **descending** four-parameter MMF curve
(`a > c`, with `b,d > 0`). The corrected contract is:

- Increasing (`c > a`): response below the lower asymptote => domain low;
  response above the upper asymptote => domain high.
- Decreasing (`a > c`): response below the lower asymptote => domain high;
  response above the upper asymptote => domain low.
- A constant curve (`a == c`) has no unique inverse: return NaN.
  Nonfinite requested responses also return NaN.

`CalibModelRobustnessTest::mmfInverseClampsBothDirections` covers both
directions, inverse/forward round-trips, special values and agreement with the
wire-independent `FitResult::inverse_monotone` evaluator.

This changes **inverse saturation/invalid-input behavior only**; forward
coefficients and the serialized wire format are unchanged. Because it is an
intentional divergence from the original application's inverse behavior,
customer calibration fixtures and the consuming instrument's out-of-range
display policy must be explicitly reviewed before merge.

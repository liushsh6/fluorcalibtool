# Calibration engine: architecture and acceptance gates

This draft keeps the original 13 numerical regression implementations while
making model results independent of their transport. Numerical refactoring
must stay gated by regression tests.

## Current layers

- `core/`: Domain, Validation, Metrics, and read-only fixed-capacity
  `FitResult` (pure C++ without Qt, Eigen, protobuf or heap allocation).
- `solvers/`: monotone bisection and fixed-size piecewise mathematics.
- `models/`: original numerical regression implementations, still internally
  coupled to protobuf-generated coefficient types.
- `codec/`: PC protobuf and MCU nanopb adapters; `FitResultCodec` can
  decode/encode all 13 model families into/from the common result type.
- `iface/`: model factory and runtime API; `ICalibModel.hpp` no longer
  includes the generated fitting protobuf or legacy solver header.
- `legacy/`: existing linear and nonlinear solvers retained.

Both PC and MCU expose `adapter.result(FitResult&)` for read-only numeric
snapshots. Fitting still runs the existing implementations; it has NOT yet
been converted to a transport-free model-parameter engine.

## Validated behavior

- Failed PC fit preserves the previous complete model.
- Failed MCU replacement invalidates the old single-slot model.
- Method/oneof and segment structure validation rejects malformed messages.
- Explicit domain wins over input-based domain; inverse respects decreasing
  and increasing response curves.
- No `Eigen3::Eigen` in build dependencies, and no project-owned Eigen usage.

## Test gates

- `CalibModelRangeTest`: previous fitting and inverse reference tests.
- `CalibModelRobustnessTest`: malformed bytes, invalid points, breakpoints,
  failed-state invariants and domain cases.
- `CalibModelFitMatrixTest`: actual fitting against all 13 independently
  generated mathematical curves; bounded RMSE and typed-result parity.
- Seeded 832-case (13 x 64) adversarial fit matrix.
- `CalibPortableCoreTest`: pure C++ GCC/Clang tests.
- `McuCalibModelTest`: 13 reference vectors, nanopb generation and
  round-trip, repeated construction and invalid parameter handling.
- CI includes sanitizers (ASan/UBSan), strict nanopb compilation with
  -O2/-fno-exceptions/-fno-rtti, a 4 KiB adapter-object bound and
  project-owned Eigen source/dependency audit.

## Outstanding — keep this PR a draft

1. Remove protobuf-generated coefficient types from all model internals;
   retire redundant CRTP/adapter layers once the pure model is authoritative.
2. Compare optimizer coefficients and convergence on real historical
   calibration datasets before consolidating the nonlinear solvers.
3. Long-duration fuzzing, actual MCU compiler/stack/heap profiling,
   and PC/MCU byte-format parity.
4. Full Qt application CTest/build/package on Linux, Windows and macOS.

Green model-only CI does not establish completion of the full project.

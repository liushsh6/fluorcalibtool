# Calibration architecture — test-gated migration

The 13 numerical fitting algorithms are preserved. This branch restructures
where their state and protocol encoding live, without intentionally replacing
the existing regression solvers or changing the wire schema.

## Finalized boundaries in this branch

- `core/ModelParameters.hpp`: all 13 native, fixed-capacity coefficient
  structures. These contain no protobuf, nanopb, Qt or Eigen types.
- `core/Domain.hpp`, `Validation.hpp`, `Metrics.hpp`,
  `FitResult.hpp`: pure C++ input/result logic.
- `models/1..13.*Model.hpp`: numerics and native coefficients; mathematical
  model headers compile under GCC/Clang without generated message files.
- `solvers/`: shared inverse/segmented numerical utilities.
- `iface/ModelCRTP.hpp`, `ICalibModel.hpp`: common fitting, evaluation,
  result state and protocol-neutral serialization entrypoints.
- `codec/PbAdapters.hpp`: native <-> Google Protobuf / nanopb converters.
- `codec/ModelSerialization.cpp`: thin typed dispatch to the selected wire
  codec, compiled only when persistent calibration messages are wanted.
- `codec/NoWire.cpp`: alternative no-protocol implementation for pure
  embedded fitting builds, never link alongside ModelSerialization.cpp.
- `codec/FitResultCodec.hpp`: independently converts the immutable
  FitResult to/from the full Fitting message for PC/MCU exchange.
- `legacy/`: original linear/nonlinear solvers, retained until fit
  convergence and coefficient parity are demonstrated on customer data.

## Verified contracts

1. Existing 13-family synthetic `fit()` references and manual piecewise
   configurations retain expected residuals and forward curves.
2. 832 seeded anomalous input combinations cover bounded point counts,
   duplicate calibrators, negative/noisy signals and nonfinite samples.
3. PC and MCU fit-message and FitResult codecs preserve the existing
   parameter wire format; malformed model structures are rejected.
4. PC failure preserves the last complete model, while MCU invalid
   replacement clears its single model slot.
5. All mathematical models can be compiled **and run** without any Qt,
   Google Protobuf, nanopb or Eigen dependency; no RTTI or exceptions.
6. nanopb fits compile and run with fixed repeated capacities, strict
   no-exceptions/no-rtti flags and an adapter object size bound.
7. Standalone PC regression tests run under AddressSanitizer and
   UndefinedBehaviorSanitizer.

## Work that still needs evidence before merging as final

- Run the entire Qt application build/CTest (not just model targets) and
  packaging on supported desktop platforms.
- Test with real, stored calibration points: lock coefficient values,
  optimizer success/failure and inverse/precision tolerances before
  rewriting or merging nonlinear solvers.
- Validate on the actual ARM embedded target: compiler, flash size, stack
  high-water mark, runtime, SRAM limits and generated wire compatibility.
- Expand long-duration fuzz tests and define acceptance thresholds for
  extrapolation, near-singular regressions and difficult convergence.

The open PR remains a draft until those release gates are satisfied.

# Calibration engine: architecture and acceptance gates

This is an incremental, behavior-preserving migration. The old numerical
formulas are deliberately not replaced merely to achieve a tidier tree.

## Current layout

- `core/Domain.hpp`, `core/Validation.hpp`, `core/Metrics.hpp`: independent
  of Qt, Protobuf, Eigen and dynamic allocation.
- `solvers/Inverse.hpp`: direction-aware bounded inverse. `solvers/PiecewiseFitMath.hpp`:
  fixed-size segmented numerical primitives; arithmetic remains unchanged.
- `models/`: 13 existing mathematical model implementations.
- `codec/PbAdapters.hpp`, `codec/ModelAdapters.hpp`: Google Protobuf and
  nanopb adapters, with old paths kept as forwarding headers.
- `iface/ICalibModel.hpp`, `ModelCRTP.hpp`, `ModelFactory.hpp`: common runtime
  interface, factory and code shared between platforms.
- `legacy/`: existing regression and nonlinear solvers. No Eigen dependency.

## Invariants being enforced

1. Inputs with non-finite values or unsupported point counts fail; no silent
   discard of calibration points.
2. A failed PC fit does not alter a usable previous fitted model.
3. Domain selection has one source: explicit user setting if present,
   otherwise the current input concentration span.
4. Inverse computation must work on both increasing and decreasing curves.
5. Model/Protobuf algorithm tags must agree; decode failure must not expose
   partially constructed model state.
6. MCU model construction/destruction requires no heap and must invoke
   the derived destructor before reusing static aligned storage.
7. PC Google Protobuf and MCU nanopb encode the same parameter schema, using
   explicit field capacities for MCU repeated fields.

## Implemented verification

- `CalibModelRangeTest`: existing calibrated forward/inverse, segmented,
  sorting, polynomial degree and limit tests.
- `CalibModelRobustnessTest`: invalid inputs for all 13 models, failed-state
  atomicity, descending segment inversion, knots, codec and domain tests.
- `CalibPortableCoreTest`: GCC/Clang portable numeric helpers.
- `McuCalibModelTest`: nanopb generation, all 13 golden forward/inverse
  vectors, serialization, non-owning model view and repeated placement-new.
- `.github/workflows/calib-regression.yml`: no vcpkg or Eigen required.

## Outstanding before a complete algorithm-layer rewrite

- Move each mathematical model's stored coefficients out of generated
  Protobuf types into independent, typed C++ parameters and an immutable
  `FitResult`. The current CRTP/model parameter coupling remains.
- Extract and consolidate model-specific nonlinear optimizers into a
  shared solver without changing their public numerical behavior.
- Characterize actual fitting (not only evaluation) for every nonlinear
  model with approved real-data vectors, convergence diagnostics and
  ill-conditioned cases; compare coefficients and outputs before/after.
- Add property-based/fuzz/serialization corruption tests and sanitizer jobs.
- Run the complete Qt application CTest and package workflow on every
  supported platform, and real MCU toolchain/stack-budget validation.

This branch is an unmerged draft until those outstanding items are resolved.

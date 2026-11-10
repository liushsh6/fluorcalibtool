#pragma once

namespace calibfit {

enum class FitStatus {
  NotRun,
  Success,
  Failure,
  InvalidInput,
  IterationLimit,
  Stalled,
  NumericalFailure,
  NonInvertible
};

// Per-attempt diagnostics only; never stored or transmitted with coefficients.
struct FitDiagnostics {
  FitStatus status = FitStatus::NotRun;
  unsigned iterations = 0;
};

} // namespace calibfit

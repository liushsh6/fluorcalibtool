#pragma once

#include "../core/FitDiagnostics.hpp"

namespace calibfit {
namespace solvers {

typedef double (*Curve)(const double *parameters, int count, double x);

// Trust-region damped Gauss-Newton for the four and five parameter logistic
// curves. `parameters` holds the starting point and is only replaced when the
// iteration converges. Handles at most 5 parameters and Limits::max_points
// samples; nonconvergence and nonfinite trial values are reported as failure.
bool levenberg_marquardt(Curve curve, double *parameters, int count,
                         const double *x, const double *y, int n,
                         FitDiagnostics *diagnostics = nullptr);

} // namespace solvers
} // namespace calibfit

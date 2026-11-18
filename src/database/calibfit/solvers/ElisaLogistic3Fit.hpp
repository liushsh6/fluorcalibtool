#pragma once
// SPDX-License-Identifier: LGPL-2.0-only
// Adapted from fitlogis.pas and Regress.pas, (c) J. Debord, August 2000.
// Modified 2026-11-18 for fixed-capacity C++11 and ELISACalc model 11 with
// constant term disabled. See third_party/licenses/DMath-NOTICE.md.
#include <array>
#include <cmath>
#include <limits>

#include "ElisaMarquardt.hpp"

namespace calibfit {
namespace solvers {

class ElisaLogistic3Fit {
  using Parameters = std::array<double, 3>; // upper, rate, log(b)

public:
  bool invalid_math = false;

  double value(const Parameters &p, double x) const {
    return p[0] / (1.0 + std::exp(p[2] - p[1] * x));
  }

  Parameters derivative(const Parameters &p, double x, double) const {
    const double q = std::exp(p[2] - p[1] * x);
    const double fraction = 1.0 / (1.0 + q);
    const double offsetDerivative = std::isinf(q) ? 0.0 :
        -p[0] * (q * fraction) * fraction;
    return {{fraction, -offsetDerivative * x, offsetDerivative}};
  }

  // Input is sorted in ascending concentration. The original initializer
  // fits log(upper/y - 1) = offset - rate*x on the interior calibrators.
  ElisaFitResult<3> solve(const double *x, const double *y, std::size_t n) {
    ElisaFitResult<3> failed = {};
    failed.status = -4;
    if (!x || !y || n < 4 || n > Limits::max_points)
      return failed;
    const double upper = y[n - 1] + .05 * (y[n - 1] - y[0]);
    if (!(upper > 0.0) || !std::isfinite(upper))
      return failed;
    double sw = 0, sx = 0, sy = 0, sxx = 0, sxy = 0;
    for (std::size_t i = 1; i + 1 < n; ++i) {
      if (!(y[i] > 0.0 && y[i] < upper))
        return failed;
      const double transformed = std::log(upper / y[i] - 1.0);
      const double scale = y[i] * (y[i] - upper) / upper;
      const double weight = scale * scale, wx = weight * x[i];
      sw += weight;
      sx += wx;
      sy += weight * transformed;
      sxx += wx * x[i];
      sxy += wx * transformed;
    }
    const double det = sw * sxx - sx * sx;
    if (!(det > 0.0) || !std::isfinite(det))
      return failed;
    const double cross = -sx / det;
    const double offset = (sxx / det) * sy + cross * sxy;
    const double rate = -(cross * sy + (sw / det) * sxy);
    ElisaMarquardt<3, ElisaLogistic3Fit> solver(*this, x, y, n);
    return solver.solve(Parameters{{upper, rate, offset}});
  }
};

} // namespace solvers
} // namespace calibfit

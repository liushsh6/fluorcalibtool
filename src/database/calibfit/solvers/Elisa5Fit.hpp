#pragma once
// SPDX-License-Identifier: LGPL-2.0-only
// Uses the DMath-derived shared Marquardt implementation; see
// third_party/licenses/DMath-NOTICE.md and accompanying license texts.
// Standard 5PL initialization/Jacobian order is corroborated against original
// ELISACalc Logis3 CODE 0x48bc58 / 0x48ba34. No runtime EXE dependency.
#include <algorithm>
#include <array>
#include <cmath>

#include "ElisaMarquardt.hpp"

namespace calibfit {
namespace solvers {

typedef ElisaFitResult<5> Elisa5Result;

class Elisa5Fit {
  using V = std::array<double, 5>;
  const double *xs, *ys;
  std::size_t n;

  V initial() {
    const double low = *std::min_element(ys, ys + n),
                 high = *std::max_element(ys, ys + n);
    const double span = high - low;
    V p{{high + .05 * span, 0, 0, low - .05 * span, .5}};
    double su = 0, sv = 0, suv = 0, suu = 0;
    for (std::size_t k = 0; k < n; ++k)
      if (xs[k] > 0) {
        const double u = std::log(xs[k]);
        const double ratio = (p[0] - p[3]) / (ys[k] - p[3]);
        const double v = std::log(ratio * ratio - 1.0);
        su += u;
        sv += v;
        suv += u * v;
        suu += u * u;
      }
    // Preserve the original initializer's total N, including zero blanks.
    const double count = double(n);
    p[1] = (su * sv / count - suv) / (su * su / count - suu);
    p[2] = (sv - p[1] * su) / count;
    p[2] = std::exp(-p[2] / p[1]);
    return p;
  }

public:
  bool invalid_math = false;

  double value(const V &p, double x) {
    if (std::fabs(x) < 1e-7)
      return p[1] > 0 ? p[0] : p[3];
    const double q = elisa_trial_power(x / p[2], p[1], invalid_math);
    const double denominator = elisa_trial_power(1.0 + q, p[4], invalid_math);
    return p[3] + (p[0] - p[3]) / denominator;
  }

  V derivative(const V &p, double x, double) {
    if (std::fabs(x) < 1e-7)
      return p[1] > 0 ? V{{1, 0, 0, 0, 0}} : V{{0, 0, 0, 1, 0}};
    if (!(p[2] > 0)) {
      invalid_math = true;
      return V{{0, 0, 0, 0, 0}};
    }
    const double u = x / p[2], q = elisa_trial_power(u, p[1], invalid_math),
                 r = 1.0 / (1.0 + q);
    const double s = (p[0] - p[3]) * p[4] *
                     elisa_trial_power(r, p[4] + 1.0, invalid_math) * q;
    const double a = elisa_trial_power(r, p[4], invalid_math);
    const double d = 1.0 - elisa_trial_power(r, p[4], invalid_math);
    const double e =
        (p[0] - p[3]) * elisa_trial_power(r, p[4], invalid_math) * std::log(r);
    return V{{a, -s * std::log(u), s * p[1] / p[2], d, e}};
  }

  Elisa5Result solve(const double *x, const double *y, std::size_t count) {
    Elisa5Result failed = {};
    failed.status = -4;
    if (!x || !y || count < 5 || count > Limits::max_points)
      return failed;
    for (std::size_t k = 0; k < count; ++k)
      if (!std::isfinite(x[k]) || !std::isfinite(y[k]) || x[k] < 0)
        return failed;
    xs = x;
    ys = y;
    n = count;
    invalid_math = false;
    ElisaMarquardt<5, Elisa5Fit> solver(*this, x, y, n);
    Elisa5Result result = solver.solve(initial());
    if (!(result.parameters[2] > 0) || !(result.parameters[4] > 0) ||
        result.parameters[1] == 0 ||
        result.parameters[0] == result.parameters[3])
      result.status = -5;
    return result;
  }
};

} // namespace solvers
} // namespace calibfit

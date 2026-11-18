#pragma once
// SPDX-License-Identifier: LGPL-2.0-only
// Uses the DMath-derived shared Marquardt implementation; see
// third_party/licenses/DMath-NOTICE.md and the accompanying license texts.
// 4PL initialization/Jacobian operation order is corroborated against original
// ELISACalc CODE 0x48b628 / 0x48b47c. No runtime EXE dependency.
#include <algorithm>
#include <array>
#include <cmath>
#include "ElisaMarquardt.hpp"
namespace calibfit {
namespace solvers {
typedef ElisaFitResult<4> Elisa4Result;
class Elisa4Fit {
  using V = std::array<double, 4>;
  const double *xs, *ys;
  std::size_t n;
  V initial() {
    const double low = *std::min_element(ys, ys + n),
                 high = *std::max_element(ys, ys + n);
    const double span = high - low;
    V p{{high + .05 * span, 0, 0, low - .05 * span}};
    double su = 0, sv = 0, suv = 0, suu = 0;
    for (std::size_t k = 0; k < n; ++k)
      if (xs[k] > 0) {
        const double u = std::log(xs[k]),
                     v = std::log((p[0] - p[3]) / (ys[k] - p[3]) - 1);
        su += u;
        sv += v;
        suv += u * v;
        suu += u * u;
      }
    const double count = double(n);
    p[1] = (su * sv / count - suv) / (su * su / count - suu);
    p[2] = (sv - p[1] * su) / count;
    p[2] = std::exp(-p[2] / p[1]);
    return p;
  }

public:
  bool invalid_math;
  double value(const V &p, double x) {
    if (std::fabs(x) < 1e-7)
      return p[1] > 0 ? p[0] : p[3];
    return p[3] + (p[0] - p[3]) /
                      (1 + elisa_trial_power(x / p[2], p[1], invalid_math));
  }
  V derivative(const V &p, double x, double) {
    if (std::fabs(x) < 1e-7)
      return p[1] > 0 ? V{{1, 0, 0, 0}} : V{{0, 0, 0, 1}};
    if (!(p[2] > 0)) {
      invalid_math = true;
      return V{{0, 0, 0, 0}};
    }
    const double u = x / p[2], q = elisa_trial_power(u, p[1], invalid_math),
                 r = 1 / (1 + q), s = (p[0] - p[3]) * r * r;
    V d{{r, -s * q * std::log(u), s * x / (p[2] * p[2]), 1 - r}};
    d[2] = d[2] * p[1] * q / u;
    return d;
  }
  Elisa4Result solve(const double *x, const double *y, std::size_t count) {
    Elisa4Result failed = {};
    failed.status = -4;
    if (!x || !y || count < 4 || count > Limits::max_points)
      return failed;
    for (std::size_t k = 0; k < count; ++k)
      if (!std::isfinite(x[k]) || !std::isfinite(y[k]) || x[k] < 0)
        return failed;
    xs = x;
    ys = y;
    n = count;
    invalid_math = false;
    ElisaMarquardt<4, Elisa4Fit> solver(*this, x, y, n);
    Elisa4Result result = solver.solve(initial());
    if (!(result.parameters[2] > 0) || result.parameters[1] == 0 ||
        result.parameters[0] == result.parameters[3])
      result.status = -5;
    return result;
  }
};
} // namespace solvers
} // namespace calibfit

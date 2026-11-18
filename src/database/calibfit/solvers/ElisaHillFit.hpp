#pragma once
// SPDX-License-Identifier: LGPL-2.0-only
// Adapted from DMath numerical routines (c) Jean Debord, 2000-2001.
// Modified 2026-11-17: fixed-capacity C++11/EXE-compatibility adaptation.
// Attribution, source/version and license: third_party/licenses/DMath-NOTICE.md
// GNU Library GPL v2; no warranty. See DMath-LGPL-2.0.txt and DMath-GPL-2.0.txt.
// Portable numerical compatibility with the original ELISACalc Hill path:
// initializer 0x48a44c, Marquardt 0x481f18, derivative 0x48a310.
// This preserves the original cached-prediction gradient, golden line search,
// tolerance and final Newton step. It intentionally does not select the lowest
// SSE among modern solver starts: the caller requests agreement with that path.
// All storage is fixed capacity; no EXE, emulator or external library is used.
#include <algorithm>
#include <array>
#include <cmath>
#include "ElisaMarquardt.hpp"
namespace calibfit {
namespace solvers {
typedef ElisaFitResult<3> ElisaHillResult;
class ElisaHillFit {
  using V = std::array<double, 3>;
  const double *xs, *ys;
  std::size_t n;
  V init() {
    double ymax = *std::max_element(ys, ys + n);
    ymax += ymax * .05;
    double sw = 0, sx = 0, sy = 0, sxx = 0, sxy = 0;
    for (unsigned k = 0; k < n; ++k)
      if (xs[k] > 0 && ys[k] > 0 && ys[k] < ymax) {
        double u = std::log(xs[k]), v = std::log(ymax / ys[k] - 1),
               q = ys[k] * (1 - ys[k] / ymax), w = q * q, wx = w * u;
        sw += w;
        sx += wx;
        sy += w * v;
        sxx += wx * u;
        sxy += wx * v;
      }
    double den = sw * sxx - sx * sx;
    double v00 = sxx / den, v01 = -sx / den, v11 = sw / den;
    double a0 = v00 * sy + v01 * sxy, a1 = v01 * sy + v11 * sxy;
    return V{{ymax, std::exp(-a0 / a1), -a1}};
  }

public:
  bool invalid_math;
  double value(const V &p, double x) {
    if (x == 0)
      return p[2] > 0 ? 0 : p[0];
    return p[0] / (1 + elisa_trial_power(p[1] / x, p[2], invalid_math));
  }
  V derivative(const V &p, double x, double cachedY) {
    if (x == 0)
      return p[2] > 0 ? V{{0, 0, 0}} : V{{1, 0, 0}};
    if (!(p[1] > 0)) {
      invalid_math = true;
      return V{{0, 0, 0}};
    }
    double q = elisa_trial_power(p[1] / x, p[2], invalid_math), r = 1 / (1 + q),
           v = -cachedY * r * q;
    return V{{r, v * p[2] / p[1], v * std::log(p[1] / x)}};
  }
  ElisaHillResult solve(const double *x, const double *y, std::size_t count) {
    ElisaHillResult failed = {};
    failed.status = -4;
    if (!x || !y || count < 3 || count > Limits::max_points)
      return failed;
    for (std::size_t k = 0; k < count; ++k)
      if (!std::isfinite(x[k]) || !std::isfinite(y[k]) || x[k] < 0)
        return failed;
    xs = x;
    ys = y;
    n = count;
    invalid_math = false;
    ElisaMarquardt<3, ElisaHillFit> solver(*this, x, y, n);
    ElisaHillResult result = solver.solve(init());
    for (int j = 0; j < 3; ++j)
      if (!std::isfinite(result.parameters[j]) ||
          (j == 2 ? result.parameters[j] == 0.0 : !(result.parameters[j] > 0)))
        result.status = -5;
    return result;
  }
};
} // namespace solvers
} // namespace calibfit

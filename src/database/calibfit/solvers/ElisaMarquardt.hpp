#pragma once
// SPDX-License-Identifier: LGPL-2.0-only
// Adapted from DMath numerical routines (c) Jean Debord, 2000-2001.
// Modified 2026-11-17: fixed-capacity C++11/EXE-compatibility adaptation.
// Attribution, source/version and license: third_party/licenses/DMath-NOTICE.md
// GNU Library GPL v2; no warranty. See DMath-LGPL-2.0.txt and DMath-GPL-2.0.txt.
// Portable numerical compatibility with the original ELISACalc numerical path:
// Marquardt 0x481f18, Gauss-Jordan 0x47c96c and golden line search.
// This preserves the original cached-prediction gradient, golden line search,
// tolerance and final Newton step. It intentionally does not select the lowest
// SSE among modern solver starts: the caller requests agreement with that path.
// All storage is fixed capacity; no EXE, emulator or external library is used.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include "../core/Limits.hpp"
namespace calibfit {
namespace solvers {
template <int Count> struct ElisaFitResult {
  int status;
  unsigned iterations;
  double parameters[Count];
};
// FMath's trial-point behavior: unsupported powers return zero; overflow
// saturates. Derivatives/final acceptance reject unusable mathematical domains.
inline double elisa_trial_power(double x, double y, bool &invalid) {
  if (!std::isfinite(y)) {
    invalid = true;
    return 0;
  }
  if (x <= 0 && y != std::trunc(y))
    return 0;
  const double value = std::pow(x, y);
  if (std::isinf(value))
    return std::numeric_limits<double>::max();
  if (std::isnan(value)) {
    invalid = true;
    return 0;
  }
  return value;
}
template <int Count, class Problem> class ElisaMarquardt {
  using V = std::array<double, Count>;
  using M = std::array<V, Count>;
  Problem &problem;
  const double *xs, *ys;
  std::size_t n;
  double cache[Limits::max_points];
  unsigned iterations;
  double objective(const V &p) {
    for (double v : p) {
      if (!std::isfinite(v)) {
        problem.invalid_math = true;
        return 1e30;
      }
      if (v < -1e6 || v > 1e6)
        return 1e30;
    }
    double sum = 0;
    for (std::size_t k = 0; k < n; ++k) {
      cache[k] = problem.value(p, xs[k]);
      const double residual = ys[k] - cache[k];
      sum += residual * residual;
      if (!std::isfinite(sum)) {
        problem.invalid_math = true;
        return 1e30;
      }
      if (sum > 1e30)
        return 1e30;
    }
    return sum;
  }
  bool gj(M a, V b, M &inv, V &x) {
    inv = a;
    x = b;
    int pr[Count], pc[Count];
    for (int k = 0; k < Count; ++k) {
      double pivot = inv[k][k];
      pr[k] = pc[k] = k;
      for (int i = k; i < Count; ++i)
        for (int j = k; j < Count; ++j)
          if (std::fabs(inv[i][j]) > std::fabs(pivot)) {
            pivot = inv[i][j];
            pr[k] = i;
            pc[k] = j;
          }
      if (!std::isfinite(pivot) || std::fabs(pivot) < 2.220446049250313e-16)
        return false;
      if (pr[k] != k) {
        std::swap(inv[pr[k]], inv[k]);
        std::swap(x[pr[k]], x[k]);
      }
      if (pc[k] != k)
        for (int i = 0; i < Count; ++i)
          std::swap(inv[i][pc[k]], inv[i][k]);
      inv[k][k] = 1;
      for (int j = 0; j < Count; ++j)
        inv[k][j] /= pivot;
      x[k] /= pivot;
      for (int i = 0; i < Count; ++i)
        if (i != k) {
          double t = inv[i][k];
          inv[i][k] = 0;
          for (int j = 0; j < Count; ++j)
            inv[i][j] -= t * inv[k][j];
          x[i] -= t * x[k];
        }
    }
    for (int i = Count - 1; i >= 0; --i)
      if (pc[i] != i) {
        std::swap(inv[pc[i]], inv[i]);
        std::swap(x[pc[i]], x[i]);
      }
    for (int j = Count - 1; j >= 0; --j)
      if (pr[j] != j)
        for (int i = 0; i < Count; ++i)
          std::swap(inv[i][pr[j]], inv[i][j]);
    return true;
  }
  template <class Function>
  int golden(const Function &f, double &xmin, double &ymin) {
    const double gold = 1.61803398874989484821, cgold = .38196601125010515179;
    double a = 0, b = 1, fa = f(a), fb = f(b);
    if (fb > fa) {
      std::swap(a, b);
      std::swap(fa, fb);
    }
    double c = b + gold * (b - a), fc = f(c);
    int guard = 0;
    while (fc < fb && ++guard < 10000) {
      a = b;
      b = c;
      fa = fb;
      fb = fc;
      c = b + gold * (b - a);
      fc = f(c);
    }
    if (a > c) {
      std::swap(a, c);
      std::swap(fa, fc);
    }
    double x0 = a, x3 = c, x1, x2, f1, f2;
    if (c - b > b - a) {
      x1 = b;
      x2 = b + cgold * (c - b);
      f1 = fb;
      f2 = f(x2);
    } else {
      x1 = b - cgold * (b - a);
      x2 = b;
      f1 = f(x1);
      f2 = fb;
    }
    int iter = 0;
    while (iter <= 100 &&
           std::fabs(x3 - x0) > .01 * (std::fabs(x1) + std::fabs(x2))) {
      if (f2 < f1) {
        x0 = x1;
        x1 = x2;
        f1 = f2;
        x2 = x1 + cgold * (x3 - x1);
        f2 = f(x2);
      } else {
        x3 = x2;
        x2 = x1;
        f2 = f1;
        x1 = x2 - cgold * (x2 - x0);
        f1 = f(x1);
      }
      ++iter;
    }
    if (f1 < f2) {
      xmin = x1;
      ymin = f1;
    } else {
      xmin = x2;
      ymin = f2;
    }
    return iter > 100 || guard >= 10000 ? -3 : 0;
  }
  int fit(V &p) {
    double lambda = .01, fmin = objective(p);
    bool conv = false, done = false;
    int err = 0, iter = 1;
    do {
      iterations = unsigned(iter);
      V old = p, g{}, dx;
      M h{}, a{}, inv{};
      // Preserve the EXE's most recent objective prediction cache. Golden
      // search does not refresh it at the selected minimum before this call.
      for (unsigned k = 0; k < n; ++k) {
        double r = ys[k] - cache[k];
        V d = problem.derivative(p, xs[k], cache[k]);
        for (double v : d)
          if (!std::isfinite(v))
            problem.invalid_math = true;
        for (int i = 0; i < Count; ++i) {
          g[i] -= d[i] * r;
          for (int j = i; j < Count; ++j)
            h[i][j] += d[i] * d[j];
        }
      }
      if (problem.invalid_math)
        return -5;
      for (int i = 1; i < Count; ++i)
        for (int j = 0; j < i; ++j)
          h[i][j] = h[j][i];
      a = h;
      for (double &v : g)
        v = -v;
      if (conv) {
        // The original algorithm performs one final undamped Newton step;
        // the caller separately validates its finite, invertible float curve.
        if (!gj(a, g, inv, dx))
          err = -1;
        else
          for (int i = 0; i < Count; ++i)
            p[i] = old[i] + dx[i];
        done = true;
      } else {
        bool ok = false;
        double f1 = fmin;
        unsigned dampingAttempts = 0;
        do {
          // Bound repeated damping even if lambda underflows to zero.
          if (++dampingAttempts > 64) {
            err = -2;
            break;
          }
          for (int i = 0; i < Count; ++i)
            a[i][i] = (1 + lambda) * h[i][i];
          if (!gj(a, g, inv, dx)) {
            err = -1;
            break;
          }
          p = old;
          double r;
          err = golden(
              [&](double r) {
                V q;
                for (int i = 0; i < Count; ++i)
                  q[i] = old[i] + r * dx[i];
                return objective(q);
              },
              r, f1);
          if (problem.invalid_math)
            return -5;
          if (!err)
            for (int i = 0; i < Count; ++i)
              p[i] += r * dx[i];
          ok = (f1 - fmin) < fmin * 1e-10;
          if (!ok)
            lambda *= 10;
          if (lambda > 1e3)
            err = -2;
        } while (!ok && !err);
        conv = true;
        for (int i = 0; i < Count; ++i)
          conv = conv && (std::fabs(p[i] - old[i]) <
                          std::max(.001, .001 * std::fabs(old[i])));
        lambda *= .1;
        fmin = f1;
      }
      if (++iter > 4000)
        err = -3;
    } while (!done && !err);
    return err;
  }

public:
  ElisaMarquardt(Problem &model, const double *x, const double *y,
                 std::size_t count)
      : problem(model), xs(x), ys(y), n(count), cache{}, iterations(0) {}
  ElisaFitResult<Count> solve(V parameters) {
    ElisaFitResult<Count> result = {};
    result.status = -4;
    if (!xs || !ys || n < Count || n > Limits::max_points)
      return result;
    for (double v : parameters)
      if (!std::isfinite(v))
        return result;
    result.status = fit(parameters);
    result.iterations = iterations;
    for (int j = 0; j < Count; ++j) {
      result.parameters[j] = parameters[j];
      if (!std::isfinite(parameters[j]))
        result.status = -5;
    }
    return result;
  }
};
} // namespace solvers
} // namespace calibfit

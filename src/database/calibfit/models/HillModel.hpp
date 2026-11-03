#pragma once

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <limits>

#include "../iface/ICalibModel.hpp"
#include "../solvers/Dense.hpp"

namespace calibfit {

// y = a*x^b / (c^b + x^b). Scalars: a, b, c.
class HillModel final : public ICalibModel {
public:
  constexpr HillModel() {}

  std::size_t min_points(const FitOptions &) const override { return 3; }

  bool fit(const double *x, const double *y, std::size_t n, const FitOptions &,
           Coefficients &out) const override {
    double xmin = DBL_MAX, xmax = -DBL_MAX, ymax = -DBL_MAX;
    for (std::size_t i = 0; i < n; ++i) {
      if (x[i] > 0.0) {
        xmin = std::min(xmin, x[i]);
        xmax = std::max(xmax, x[i]);
      }
      ymax = std::max(ymax, y[i]);
    }
    if (!(xmin < xmax) || !(ymax > 0.0)) return false;

    double a = std::max(ymax, 1e-6);
    double b = 1.0;
    double c = std::sqrt(xmin * xmax);
    if (!(c > 0.0)) c = 1.0;

    double lambda = 1e-3;
    const int kMaxIter = 50;
    const double kTolRel = 1e-10;
    const double kTolAbs = 1e-12;

    const auto sse_of = [&](double aa, double bb, double cc) -> double {
      double sse = 0.0;
      for (std::size_t i = 0; i < n; ++i) {
        const double fi = curve(aa, bb, cc, x[i]);
        if (!std::isfinite(fi)) return std::numeric_limits<double>::infinity();
        const double ri = y[i] - fi;
        sse += ri * ri;
      }
      return sse;
    };

    double sse = sse_of(a, b, c);
    if (!std::isfinite(sse)) return false;
    bool converged = sse < 1e-24;

    for (int it = 0; it < kMaxIter && !converged; ++it) {
      double H[3][3] = {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}};  // J^T J
      double g[3] = {0, 0, 0};                             // J^T r

      for (std::size_t i = 0; i < n; ++i) {
        const double xi = x[i], yi = y[i];
        if (!(xi > 0.0)) continue;

        double t = b * (std::log(c) - std::log(xi));
        t = clamp_value(t, -50.0, 50.0);
        const double et = std::exp(t);
        const double s = 1.0 / (1.0 + et);
        const double f = a * s;
        const double r = yi - f;

        // ds/dt = -s(1-s)
        const double s1 = s * (1.0 - s);
        const double dfdA = s;
        const double dfdB = a * (-s1) * (std::log(c) - std::log(xi));
        const double dfdC = a * (-s1) * (b / c);

        const double J[3] = {dfdA, dfdB, dfdC};
        for (int r1 = 0; r1 < 3; ++r1) {
          g[r1] += J[r1] * r;
          for (int c1 = 0; c1 < 3; ++c1) H[r1][c1] += J[r1] * J[c1];
        }
      }

      H[0][0] += lambda;
      H[1][1] += lambda;
      H[2][2] += lambda;

      double dp[3];
      if (!solvers::gauss_jordan<3>(H, g, dp)) break;

      // Backtrack until the parameters stay positive and the SSE drops.
      double step = 1.0;
      bool accepted = false;
      double a_new = a, b_new = b, c_new = c, sse_new = sse;
      for (int ls = 0; ls < 10; ++ls) {
        a_new = a + step * dp[0];
        b_new = b + step * dp[1];
        c_new = c + step * dp[2];
        if (a_new <= 0.0 || b_new <= 0.0 || c_new <= 0.0) {
          step *= 0.5;
          continue;
        }
        sse_new = sse_of(a_new, b_new, c_new);
        if (std::isfinite(sse_new) && sse_new < sse) {
          accepted = true;
          break;
        }
        step *= 0.5;
      }

      if (!accepted) {
        lambda *= 10.0;
        if (lambda > 1e12) break;
        continue;
      }

      const double da = std::fabs(a_new - a);
      const double db = std::fabs(b_new - b);
      const double dc = std::fabs(c_new - c);
      a = a_new;
      b = b_new;
      c = c_new;
      sse = sse_new;
      lambda = std::max(1e-12, lambda * 0.3);

      if (sse < 1e-24 || (da <= kTolAbs && db <= kTolAbs && dc <= kTolAbs) ||
          (da <= kTolRel * std::max(1.0, std::fabs(a)) &&
           db <= kTolRel * std::max(1.0, std::fabs(b)) &&
           dc <= kTolRel * std::max(1.0, std::fabs(c)))) {
        converged = true;
        break;
      }
    }

    if (!converged || !(a > 0.0 && b > 0.0 && c > 0.0) || !std::isfinite(sse))
      return false;
    const double scalars[] = {a, b, c};
    set_scalars(out, scalars, 3);
    return true;
  }

  double forward(const Coefficients &p, double x) const override {
    const double a = p.scalars[0], b = p.scalars[1], c = p.scalars[2];
    if (!(a > 0.0 && b > 0.0 && c > 0.0))
      return std::numeric_limits<double>::quiet_NaN();
    if (!(x > 0.0)) return 0.0;
    const double t = clamp_value(b * (std::log(c) - std::log(x)), -50.0, 50.0);
    return a * (1.0 / (1.0 + std::exp(t)));
  }

  // x = c*(y/(a-y))^(1/b), with y kept just inside (0,a).
  double inverse(const Coefficients &p, double y, const Domain &) const override {
    const double a = p.scalars[0], b = p.scalars[1], c = p.scalars[2];
    if (!(a > 0 && b > 0 && c > 0))
      return std::numeric_limits<double>::quiet_NaN();

    const double eps = std::max(1e-12, 1e-12 * a);
    double yb = y;
    if (yb <= 0.0) yb = eps;
    if (yb >= a) yb = a - eps;

    const double lnratio = std::log(yb) - std::log(a - yb);
    const double x = c * std::exp(lnratio / b);
    return std::isfinite(x) ? x : std::numeric_limits<double>::quiet_NaN();
  }

  bool valid(const Coefficients &c) const override { return scalars_valid(c, 3); }

private:
  static double curve(double a, double b, double c, double x) {
    if (!(x >= 0.0) || !(a > 0.0) || !(b > 0.0) || !(c > 0.0))
      return std::numeric_limits<double>::quiet_NaN();
    if (x == 0.0) return 0.0;  // Zero-concentration limit.
    const double t = clamp_value(b * (std::log(c) - std::log(x)), -50.0, 50.0);
    return a * (1.0 / (1.0 + std::exp(t)));
  }
};

}  // namespace calibfit

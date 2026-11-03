#pragma once

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <limits>

#include "../iface/ICalibModel.hpp"
#include "../solvers/LineFit.hpp"

namespace calibfit {

// y = a / (1 + b*exp(-c*x)). Scalars: a, b, c.
class Logist3PModel final : public ICalibModel {
public:
  constexpr Logist3PModel() {}

  std::size_t min_points(const FitOptions &) const override { return 3; }

  // Two rounds of linearization with a closed-form a.
  bool fit(const double *x, const double *y, std::size_t n, const FitOptions &,
           Coefficients &out) const override {
    double ymax = -DBL_MAX, xmin = DBL_MAX, xmax = -DBL_MAX;
    for (std::size_t i = 0; i < n; ++i) {
      ymax = std::max(ymax, y[i]);
      if (x[i] > 0.0) {
        xmin = std::min(xmin, x[i]);
        xmax = std::max(xmax, x[i]);
      }
    }
    if (!(ymax > 0.0) || !(xmin < xmax)) return false;

    // Slightly above the largest response so log(a-y) stays defined.
    double a = std::nextafter(std::max(ymax, 1e-12),
                              std::numeric_limits<double>::infinity());
    double b = 1.0, c = 1.0;
    for (int round = 0; round < 2; ++round) {
      if (!linearize(x, y, n, a, b, c)) return false;
      const double next = closed_form_a(x, y, n, ymax, b, c);
      if (!(next > 0.0) || !std::isfinite(next)) return false;
      a = next;
    }
    const double scalars[] = {a, b, c};
    set_scalars(out, scalars, 3);
    return true;
  }

  double forward(const Coefficients &p, double x) const override {
    const double a = p.scalars[0], b = p.scalars[1], c = p.scalars[2];
    if (!(a > 0.0 && b > 0.0 && c > 0.0))
      return std::numeric_limits<double>::quiet_NaN();
    const double u = clamp_value(std::log(b) - c * x, -50.0, 50.0);
    return a / (1.0 + std::exp(u));
  }

  // x = (ln b - ln(a/y - 1)) / c, for 0 < y < a.
  double inverse(const Coefficients &p, double y, const Domain &d) const override {
    const double a = p.scalars[0], b = p.scalars[1], c = p.scalars[2];
    if (!(a > 0.0 && b > 0.0 && c > 0.0))
      return std::numeric_limits<double>::quiet_NaN();
    if (y <= 0.0) return d.low;
    if (y >= a) return d.high;

    const double eps = std::max(1e-12, 1e-12 * a);
    const double yb = clamp_value(y, eps, a - eps);
    const double v = std::log(a - yb) - std::log(yb);
    const double x = (v - std::log(b)) / (-c);
    return std::isfinite(x) ? x : std::numeric_limits<double>::quiet_NaN();
  }

  bool valid(const Coefficients &c) const override { return scalars_valid(c, 3); }

private:
  // s(x) = 1/(1 + b*exp(-c*x))
  static double stable_s(double b, double c, double x) {
    if (!(x >= 0.0) || !(b > 0.0) || !(c > 0.0))
      return std::numeric_limits<double>::quiet_NaN();
    const double u = clamp_value(std::log(b) - c * x, -50.0, 50.0);
    return 1.0 / (1.0 + std::exp(u));
  }

  // For fixed b and c: a = sum(s*y) / sum(s^2), never below the largest y.
  static double closed_form_a(const double *x, const double *y, std::size_t n,
                              double ymax, double b, double c) {
    double num = 0.0, den = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
      const double si = stable_s(b, c, x[i]);
      num += si * y[i];
      den += si * si;
    }
    if (!(den > 0.0)) return std::numeric_limits<double>::quiet_NaN();
    const double a = num / den;
    return a > ymax
               ? a
               : std::nextafter(ymax, std::numeric_limits<double>::infinity());
  }

  // Maps a regression line onto (b,c) and scores it on the linearized samples.
  static bool map_line(double slope, double intercept, const double *X,
                       const double *V, std::size_t m, double &b, double &c,
                       double &sse) {
    const double kBMin = 1e-12, kBMax = 1e12;
    const double kCMin = 1e-6, kCMax = 1e6;
    if (!std::isfinite(-slope)) return false;
    const double cc = clamp_value(-slope, kCMin, kCMax);
    const double exponential = std::exp(intercept);
    if (!std::isfinite(exponential)) return false;
    const double bb = clamp_value(exponential, kBMin, kBMax);

    sse = 0.0;
    for (std::size_t i = 0; i < m; ++i) {
      const double r = V[i] - (std::log(bb) - cc * X[i]);
      sse += r * r;
    }
    b = bb;
    c = cc;
    return true;
  }

  // v = ln(a/y - 1) = ln b - c*x for a fixed a. Both assignments of the two
  // regression outputs are tried and the better fitting one kept.
  static bool linearize(const double *x, const double *y, std::size_t n,
                        double a, double &b, double &c) {
    const double eps = std::max(1e-12, 1e-12 * a);
    double X[Limits::max_points], V[Limits::max_points];
    std::size_t m = 0;
    for (std::size_t i = 0; i < n; ++i) {
      if (x[i] >= 0.0 && y[i] > eps && y[i] < a - eps) {
        X[m] = x[i];
        V[m] = std::log(a - y[i]) - std::log(y[i]);
        ++m;
      }
    }
    if (m < 2) return false;

    double line[2] = {0.0, 0.0};
    if (!solvers::line_fit(line, X, V, int(m))) return false;

    double b1, c1, e1, b2, c2, e2;
    const bool ok1 = map_line(line[0], line[1], X, V, m, b1, c1, e1);
    const bool ok2 = map_line(line[1], line[0], X, V, m, b2, c2, e2);
    if (!ok1 && !ok2) return false;
    const bool first = ok1 && (!ok2 || e1 <= e2);
    b = first ? b1 : b2;
    c = first ? c1 : c2;
    return true;
  }
};

}  // namespace calibfit

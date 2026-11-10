#pragma once

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <limits>

#include "../iface/ICalibModel.hpp"
#include "../core/StableMath.hpp"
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
    if (!(ymax > 0.0) || !(xmin < xmax))
      return false;

    // Slightly above the largest response so log(a-y) stays defined.
    double a = std::nextafter(std::max(ymax, 1e-12),
                              std::numeric_limits<double>::infinity());
    double b = 1.0, c = 1.0;
    for (int round = 0; round < 2; ++round) {
      if (!linearize(x, y, n, a, b, c))
        return false;
      const double next = closed_form_a(x, y, n, ymax, b, c);
      if (!(next > 0.0) || !std::isfinite(next))
        return false;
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
    return a * logistic_fraction(std::log(b) - c * x);
  }

  // x = (ln b - ln(a/y - 1)) / c, for 0 < y < a.
  double inverse(const Coefficients &p, double y,
                 const Domain &d) const override {
    if (!std::isfinite(y))
      return std::numeric_limits<double>::quiet_NaN();
    const double a = p.scalars[0], b = p.scalars[1], c = p.scalars[2];
    if (!(a > 0.0 && b > 0.0 && c > 0.0))
      return std::numeric_limits<double>::quiet_NaN();
    if (y <= 0.0)
      return d.low;
    if (y >= a)
      return d.high;

    const double v = std::log(a - y) - std::log(y);
    const double x = (v - std::log(b)) / (-c);
    return std::isfinite(x) ? x : std::numeric_limits<double>::quiet_NaN();
  }

  bool valid(const Coefficients &c) const override {
    return scalars_valid(c, 3);
  }

  bool valid_on_domain(const Coefficients &c, const Domain &d) const override {
    return ICalibModel::valid_on_domain(c, d) && c.scalars[0] > 0.0f &&
           c.scalars[1] > 0.0f && c.scalars[2] > 0.0f;
  }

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
    if (!(den > 0.0))
      return std::numeric_limits<double>::quiet_NaN();
    const double a = num / den;
    return a > ymax
               ? a
               : std::nextafter(ymax, std::numeric_limits<double>::infinity());
  }

  // v = ln(a/y - 1) = ln b - c*x for a fixed a.
  static bool linearize(const double *x, const double *y, std::size_t n,
                        double a, double &b, double &c) {
    const double eps = 1e-12 * a;
    double X[Limits::max_points], V[Limits::max_points];
    std::size_t m = 0;
    for (std::size_t i = 0; i < n; ++i) {
      if (x[i] >= 0.0 && y[i] > eps && y[i] < a - eps) {
        X[m] = x[i];
        V[m] = std::log(a - y[i]) - std::log(y[i]);
        ++m;
      }
    }
    if (m < 2)
      return false;

    double line[2] = {0.0, 0.0};
    if (!solvers::line_fit(line, X, V, int(m)))
      return false;

    // LineFit returns slope first and intercept second.
    if (!std::isfinite(line[0]) || !std::isfinite(line[1]))
      return false;
    const double exponential = std::exp(line[1]);
    if (!std::isfinite(exponential))
      return false;
    b = clamp_value(exponential, 1e-12, 1e12);
    c = clamp_value(-line[0], 1e-6, 1e6);
    return true;
  }
};

} // namespace calibfit

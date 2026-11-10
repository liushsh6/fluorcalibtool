#pragma once

#include <cmath>
#include <limits>

#include "../iface/ICalibModel.hpp"
#include "../solvers/LineFit.hpp"
#include "../solvers/Inverse.hpp"

namespace calibfit {

// y = a*x^b. Scalars: a, b.
class PowerModel final : public ICalibModel {
public:
  constexpr PowerModel() {}

  std::size_t min_points(const FitOptions &) const override { return 2; }

  bool fit(const double *x, const double *y, std::size_t n, const FitOptions &,
           Coefficients &out) const override {
    double U[Limits::max_points], V[Limits::max_points];
    // The log-log transformation requires every calibrator to be positive.
    for (std::size_t i = 0; i < n; ++i) {
      if (!(x[i] > 0.0 && y[i] > 0.0))
        return false;
      U[i] = std::log(x[i]);
      V[i] = std::log(y[i]);
    }
    double line[2] = {0.0, 0.0};
    if (!solvers::line_fit(line, U, V, int(n)))
      return false;
    const double b = line[0], a = std::exp(line[1]);
    if (!(std::isfinite(a) && std::isfinite(b)) || a <= 0.0 ||
        std::fabs(b) < 1e-14)
      return false;
    const double scalars[] = {a, b};
    set_scalars(out, scalars, 2);
    return true;
  }

  double forward(const Coefficients &c, double x) const override {
    const double a = c.scalars[0], b = c.scalars[1];
    if (x <= 0.0)
      return b > 0.0 ? 0.0 : std::numeric_limits<double>::quiet_NaN();
    return a * std::pow(x, b);
  }

  double inverse(const Coefficients &c, double y,
                 const Domain &d) const override {
    if (!std::isfinite(y))
      return std::numeric_limits<double>::quiet_NaN();
    if (d.valid()) {
      if (!valid_on_domain(c, d))
        return std::numeric_limits<double>::quiet_NaN();
      double endpoint;
      if (solvers::inverse_endpoint(
              [this, &c](double x) { return forward(c, x); }, y, d, endpoint))
        return endpoint;
    }
    const double a = c.scalars[0], b = c.scalars[1];
    if (a <= 0.0 || std::fabs(b) < 1e-18)
      return std::numeric_limits<double>::quiet_NaN();
    // The curve only approaches zero, at the low end when it rises.
    if (y <= 0.0)
      return b > 0.0 ? d.low : d.high;
    const double ratio = y / a;
    if (ratio <= 0.0 || !std::isfinite(ratio))
      return std::numeric_limits<double>::quiet_NaN();
    const double x = std::pow(ratio, 1.0 / b);
    return std::isfinite(x) ? x : std::numeric_limits<double>::quiet_NaN();
  }

  bool valid(const Coefficients &c) const override {
    return scalars_valid(c, 2);
  }

  bool valid_on_domain(const Coefficients &c, const Domain &d) const override {
    return ICalibModel::valid_on_domain(c, d) && c.scalars[0] > 0.0f &&
           std::fabs(double(c.scalars[1])) >= 1e-18 &&
           (d.low > 0.0 || (d.low == 0.0 && c.scalars[1] > 0.0f));
  }
};

} // namespace calibfit

#pragma once

#include <cmath>
#include <limits>

#include "../iface/ICalibModel.hpp"
#include "../solvers/LineFit.hpp"
#include "../solvers/Inverse.hpp"

namespace calibfit {

// y = a*exp(b*x). Scalars: a, b.
class ExpModel final : public ICalibModel {
public:
  constexpr ExpModel() {}

  std::size_t min_points(const FitOptions &) const override { return 2; }

  // Least squares on ln(y), not untransformed nonlinear least squares.
  bool fit(const double *x, const double *y, std::size_t n, const FitOptions &,
           Coefficients &out) const override {
    double logY[Limits::max_points];
    for (std::size_t i = 0; i < n; ++i) {
      if (!(y[i] > 0.0))
        return false;
      logY[i] = std::log(y[i]);
    }
    double line[2];
    if (!solvers::line_fit(line, x, logY, int(n)))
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
    return double(c.scalars[0]) * std::exp(double(c.scalars[1]) * x);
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
    const double t = std::log(y / a) / b;
    return std::isfinite(t) ? t : std::numeric_limits<double>::quiet_NaN();
  }

  bool valid(const Coefficients &c) const override {
    return scalars_valid(c, 2);
  }

  bool valid_on_domain(const Coefficients &c, const Domain &d) const override {
    return ICalibModel::valid_on_domain(c, d) && c.scalars[0] > 0.0f &&
           std::fabs(double(c.scalars[1])) >= 1e-18;
  }
};

} // namespace calibfit

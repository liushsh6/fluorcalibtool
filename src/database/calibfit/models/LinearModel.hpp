#pragma once

#include <cmath>
#include <limits>

#include "../iface/ICalibModel.hpp"
#include "../solvers/LineFit.hpp"

namespace calibfit {

// y = k*x + b. Scalars: k, b.
class LinearModel final : public ICalibModel {
public:
  constexpr LinearModel() {}

  std::size_t min_points(const FitOptions &) const override { return 2; }

  bool fit(const double *x, const double *y, std::size_t n, const FitOptions &,
           Coefficients &out) const override {
    double line[2] = {0.0, 0.0};
    if (!solvers::line_fit(line, x, y, int(n)))
      return false;
    // A horizontal fit has no unique inverse concentration.
    if (!std::isfinite(line[0]) || std::abs(line[0]) <= 1e-14)
      return false;
    set_scalars(out, line, 2);
    return true;
  }

  double forward(const Coefficients &c, double x) const override {
    return double(c.scalars[0]) * x + double(c.scalars[1]);
  }

  double inverse(const Coefficients &c, double y,
                 const Domain &) const override {
    if (!std::isfinite(y))
      return std::numeric_limits<double>::quiet_NaN();
    const double k = c.scalars[0], b = c.scalars[1];
    if (std::fabs(k) < 1e-18)
      return std::numeric_limits<double>::quiet_NaN();
    return (y - b) / k;
  }

  bool valid(const Coefficients &c) const override {
    return scalars_valid(c, 2);
  }

  bool valid_on_domain(const Coefficients &c, const Domain &d) const override {
    return ICalibModel::valid_on_domain(c, d) &&
           std::fabs(double(c.scalars[0])) >= 1e-18;
  }
};

} // namespace calibfit

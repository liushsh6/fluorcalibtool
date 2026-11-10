#pragma once

#include <algorithm>
#include <cmath>
#include <limits>

#include "../iface/ICalibModel.hpp"
#include "../solvers/LineFit.hpp"
#include "../solvers/Inverse.hpp"

namespace calibfit {

// y = a + b*ln(x). Scalars: a, b.
class LogModel final : public ICalibModel {
public:
  constexpr LogModel() {}

  std::size_t min_points(const FitOptions &) const override { return 2; }

  bool fit(const double *x, const double *y, std::size_t n, const FitOptions &,
           Coefficients &out) const override {
    double z[Limits::max_points];
    for (std::size_t i = 0; i < n; ++i) {
      if (!(x[i] > 0.0))
        return false;
      z[i] = std::log(x[i]);
    }
    double line[2] = {0.0, 0.0};
    if (!solvers::line_fit(line, z, y, int(n)))
      return false;
    const double scalars[] = {line[1], line[0]};
    set_scalars(out, scalars, 2);
    return true;
  }

  double forward(const Coefficients &c, double x) const override {
    if (!(x > 0.0))
      return std::numeric_limits<double>::quiet_NaN();
    return double(c.scalars[0]) + double(c.scalars[1]) * std::log(x);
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
    if (std::fabs(b) < 1e-18)
      return std::numeric_limits<double>::quiet_NaN();

    const double t = (y - a) / b;
    return std::isfinite(t) ? std::exp(t)
                            : std::numeric_limits<double>::quiet_NaN();
  }

  bool valid(const Coefficients &c) const override {
    return scalars_valid(c, 2);
  }

  bool valid_on_domain(const Coefficients &c, const Domain &d) const override {
    return ICalibModel::valid_on_domain(c, d) && d.low > 0.0 &&
           std::fabs(double(c.scalars[1])) >= 1e-18;
  }
};

} // namespace calibfit

#pragma once

#include <cfloat>
#include <cmath>
#include <limits>

#include "../iface/ICalibModel.hpp"
#include "../solvers/Inverse.hpp"
#include "../solvers/LevenbergMarquardt.hpp"
#include "../solvers/SortSamples.hpp"

namespace calibfit {

// y = (a-d)/(1+(x/c)^b) + d. Scalars: a, b, c, d.
class Logist4PModel final : public ICalibModel {
public:
  constexpr Logist4PModel() {}

  std::size_t min_points(const FitOptions &) const override { return 4; }

  bool fit(const double *x, const double *y, std::size_t n,
           const FitOptions &options, Coefficients &out) const override {
    FitDiagnostics diagnostics;
    return fit_with_diagnostics(x, y, n, options, out, diagnostics);
  }

  bool fit_with_diagnostics(const double *x, const double *y, std::size_t n,
                            const FitOptions &, Coefficients &out,
                            FitDiagnostics &diagnostics) const override {
    double X[Limits::max_points], Y[Limits::max_points];
    solvers::sort_samples(x, y, n, X, Y);

    // The iteration works on a, c, b, d.
    double para[4];
    para[0] = X[0] >= 0.00001 ? Y[0] - (Y[1] - Y[0]) * 0.5 : Y[0];
    para[1] = X[n - 1];
    para[2] = 1.0;
    para[3] = 2 * Y[n - 1] - para[0];
    if (!solvers::levenberg_marquardt(curve, para, 4, X, Y, int(n),
                                      &diagnostics))
      return false;
    const double scalars[] = {para[0], para[2], para[1], para[3]};
    set_scalars(out, scalars, 4);
    return true;
  }

  double forward(const Coefficients &p, double x) const override {
    const double para[4] = {p.scalars[0], p.scalars[2], p.scalars[1],
                            p.scalars[3]};
    // x=0 is a valid blank calibrator when the slope is positive.
    if (!(x >= 0.0) || !(para[1] > 0.0) || (x == 0.0 && !(para[2] > 0.0)))
      return std::numeric_limits<double>::quiet_NaN();
    return curve(para, 4, x);
  }

  double inverse(const Coefficients &p, double y,
                 const Domain &domain) const override {
    const double a = p.scalars[0], b = p.scalars[1], c = p.scalars[2],
                 d = p.scalars[3];
    if (!std::isfinite(y) || (domain.valid() && !valid_on_domain(p, domain)))
      return std::numeric_limits<double>::quiet_NaN();
    const bool increasing = (d > a) == (b > 0.0);
    if (domain.valid()) {
      if (domain.low == domain.high)
        return domain.low;
      const double lowResponse = forward(p, domain.low);
      const double highResponse = forward(p, domain.high);
      if ((increasing && y <= lowResponse) || (!increasing && y >= lowResponse))
        return domain.low;
      if ((increasing && y >= highResponse) ||
          (!increasing && y <= highResponse))
        return domain.high;
    }
    if (std::fabs(d) < 1e-18 && (a > 0.0 || !domain.valid())) {
      if (!(b != 0.0 && c > 0.0 && a > 0.0) || !(y > 0.0 && y < a))
        return std::numeric_limits<double>::quiet_NaN();
      const double t = a / y - 1.0;
      if (!(t > 0.0) || !std::isfinite(t))
        return std::numeric_limits<double>::quiet_NaN();
      const double x = c * std::pow(t, 1.0 / b);
      return std::isfinite(x) && x > 0.0
                 ? x
                 : std::numeric_limits<double>::quiet_NaN();
    }

    const double para[4] = {a, c, b, d};
    if (!domain.valid())
      return std::numeric_limits<double>::quiet_NaN();
    return solvers::bisect(
        [&para](double value) { return curve(para, 4, value); }, y, domain.low,
        domain.high, increasing ? 1 : -1);
  }

  bool valid(const Coefficients &c) const override {
    return scalars_valid(c, 4);
  }

  bool valid_on_domain(const Coefficients &c, const Domain &d) const override {
    return ICalibModel::valid_on_domain(c, d) && d.low >= 0.0 &&
           c.scalars[2] > 0.0f && c.scalars[1] != 0.0f &&
           c.scalars[0] != c.scalars[3] && (d.low > 0.0 || c.scalars[1] > 0.0f);
  }

private:
  static double curve(const double *a, int, double x) {
    if (a[1] < DBL_EPSILON)
      return 0;
    return (a[0] - a[3]) / (1.0 + std::pow(x / a[1], a[2])) + a[3];
  }
};

} // namespace calibfit

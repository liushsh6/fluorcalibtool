#pragma once

#include <cfloat>
#include <cmath>
#include <limits>

#include "../iface/ICalibModel.hpp"
#include "../solvers/Inverse.hpp"
#include "../solvers/LevenbergMarquardt.hpp"
#include "../solvers/SortSamples.hpp"

namespace calibfit {

// y = R + K / (1 + exp(-(A + B*ln(x) + C*x))). Scalars: K, A, B, C, R.
class Logist5PModel final : public ICalibModel {
public:
  constexpr Logist5PModel() {}

  std::size_t min_points(const FitOptions &) const override { return 5; }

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

    double para[5] = {2 * Y[n - 1] - Y[0], 0.0, 0.0, 0.0, Y[0]};
    if (!solvers::levenberg_marquardt(curve, para, 5, X, Y, int(n),
                                      &diagnostics))
      return false;
    set_scalars(out, para, 5);
    return true;
  }

  double forward(const Coefficients &p, double x) const override {
    const double K = p.scalars[0], A = p.scalars[1], B = p.scalars[2],
                 C = p.scalars[3], R = p.scalars[4];
    if (x == 0.0)
      return R; // The blank response.
    if (!(x > 0.0))
      return std::numeric_limits<double>::quiet_NaN();
    const double s = A + B * std::log(x) + C * x;
    return R + K / (1.0 + std::exp(-s));
  }

  double inverse(const Coefficients &p, double y,
                 const Domain &d) const override {
    if (!std::isfinite(y) || !valid_on_domain(p, d))
      return std::numeric_limits<double>::quiet_NaN();
    if (d.low == d.high)
      return d.low;
    const double lowResponse = forward(p, d.low);
    const double highResponse = forward(p, d.high);
    const bool increasing = highResponse > lowResponse;
    if ((increasing && y <= lowResponse) || (!increasing && y >= lowResponse))
      return d.low;
    if ((increasing && y >= highResponse) || (!increasing && y <= highResponse))
      return d.high;
    return solvers::bisect(
        [this, &p](double value) { return forward(p, value); }, y, d.low,
        d.high, increasing ? 1 : -1);
  }

  bool valid(const Coefficients &c) const override {
    return scalars_valid(c, 5);
  }

  bool valid_on_domain(const Coefficients &c, const Domain &d) const override {
    if (!ICalibModel::valid_on_domain(c, d) || d.low < 0.0 ||
        c.scalars[0] == 0.0f)
      return false;
    if (d.low == d.high)
      return true;
    const double B = c.scalars[2], C = c.scalars[3];
    // The explicit blank R agrees with the positive-concentration limit only
    // when the logarithmic term tends to minus infinity at zero.
    if (d.low == 0.0 && !(B > 0.0))
      return false;
    // For x>0 the derivative has the sign of K*(B+C*x). Its numerator is
    // linear, so both endpoints prove its sign over the complete interval.
    const double left = B + C * d.low, right = B + C * d.high;
    return std::isfinite(left) && std::isfinite(right) &&
           ((left >= 0.0 && right >= 0.0 && (left > 0.0 || right > 0.0)) ||
            (left <= 0.0 && right <= 0.0 && (left < 0.0 || right < 0.0)));
  }

private:
  static double curve(const double *a, int, double x) {
    if (x < DBL_EPSILON)
      return a[4];
    return a[0] / (1.0 + std::exp(-(a[1] + a[2] * std::log(x) + a[3] * x))) +
           a[4];
  }
};

} // namespace calibfit

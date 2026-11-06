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

  bool fit(const double *x, const double *y, std::size_t n, const FitOptions &,
           Coefficients &out) const override {
    double X[Limits::max_points], Y[Limits::max_points];
    solvers::sort_samples(x, y, n, X, Y);

    double para[5] = {2 * Y[n - 1] - Y[0], 0.0, 0.0, 0.0, Y[0]};
    if (!solvers::levenberg_marquardt(curve, para, 5, X, Y, int(n)))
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
    const double para[5] = {p.scalars[0], p.scalars[1], p.scalars[2],
                            p.scalars[3], p.scalars[4]};
    const double rising =
        curve(para, 5, d.high / 2) - curve(para, 5, d.high / 4);
    return solvers::bisect(
        [&para](double value) { return curve(para, 5, value); }, y, d.low,
        d.high, rising > 0 ? 1 : -1);
  }

  bool valid(const Coefficients &c) const override {
    return scalars_valid(c, 5);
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

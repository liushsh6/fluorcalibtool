#pragma once

#include <algorithm>
#include <cmath>
#include <limits>

#include "../iface/ICalibModel.hpp"
#include "../solvers/Dense.hpp"
#include "../solvers/Inverse.hpp"
#include "../solvers/SortSamples.hpp"

namespace calibfit {

// y = e + a*exp(b*L + c*L^2 + d*L^3), L = ln(x). Scalars: a, b, c, d, e.
class Exp5PModel final : public ICalibModel {
public:
  constexpr Exp5PModel() {}

  std::size_t min_points(const FitOptions &) const override { return 5; }

  // A baseline plus a cubic in ln(x), not a free five-parameter regression.
  bool fit(const double *x, const double *y, std::size_t n, const FitOptions &,
           Coefficients &out) const override {
    // The first concentration sets the baseline, so results must not depend
    // on the table row order.
    double X[Limits::max_points], Y[Limits::max_points];
    solvers::sort_samples(x, y, n, X, Y);
    for (std::size_t i = 1; i < n; ++i)
      if (X[i] <= X[i - 1] || !(X[i] > 0))
        return false;

    double para[5] = {0.0, 0.0, 0.0, 0.0, 0.0};
    if (!fit_log_cubic(para, X, Y, int(n)))
      return false;
    set_scalars(out, para, 5);
    return true;
  }

  double forward(const Coefficients &p, double x) const override {
    const double a = p.scalars[0], b = p.scalars[1], c = p.scalars[2],
                 d = p.scalars[3], e = p.scalars[4];
    if (x == 0.0)
      return e; // The blank is the fixed baseline.
    if (!(x > 0.0))
      return std::numeric_limits<double>::quiet_NaN();
    const double L = std::log(x);
    return e + a * std::exp(b * L + c * L * L + d * L * L * L);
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

  bool valid_on_domain(const Coefficients &p,
                       const Domain &domain) const override {
    if (!ICalibModel::valid_on_domain(p, domain) || domain.low < 0.0 ||
        p.scalars[0] == 0.0f)
      return false;
    if (domain.low == domain.high)
      return true;
    const double b = p.scalars[1], c = p.scalars[2], d = p.scalars[3];
    const double high = std::log(domain.high);
    const auto slope = [b, c, d](double L) {
      return b + L * (2.0 * c + 3.0 * d * L);
    };
    if (domain.low == 0.0) {
      // The explicit blank e is continuous exactly when the log polynomial
      // tends to minus infinity as L tends to minus infinity.
      if (!(d > 0.0 || (d == 0.0 && c < 0.0) ||
            (d == 0.0 && c == 0.0 && b > 0.0)))
        return false;
      double minimum = slope(high);
      // On the half-line the derivative is positive near minus infinity.
      // Its only possible interior minimum is the quadratic's vertex.
      if (d > 0.0) {
        const double vertex = -c / (3.0 * d);
        if (vertex < high)
          minimum = std::min(minimum, slope(vertex));
      }
      return std::isfinite(minimum) && minimum >= 0.0;
    }
    const double low = std::log(domain.low);
    const double left = slope(low), right = slope(high);
    double minimum = std::min(left, right), maximum = std::max(left, right);
    if (d != 0.0) {
      const double vertex = -c / (3.0 * d);
      if (vertex > low && vertex < high) {
        const double value = slope(vertex);
        minimum = std::min(minimum, value);
        maximum = std::max(maximum, value);
      }
    }
    return std::isfinite(minimum) && std::isfinite(maximum) &&
           ((minimum >= 0.0 && maximum > 0.0) ||
            (maximum <= 0.0 && minimum < 0.0));
  }

private:
  // The first calibrator fixes the baseline a[4] and stays out of the
  // regression; the rest solve the normal equations of ln(y-e).
  static bool fit_log_cubic(double *a, const double *x, const double *y,
                            int count) {
    constexpr int Columns = 4;
    constexpr std::size_t Rows = Limits::max_points - 1;
    const int rows = count - 1;
    const int inc = (y[1] - y[0]) * (x[1] - x[0]) > 0 ? 1 : -1;
    a[4] = inc > 0 ? y[0] : 0.5 * y[count - 1];

    double A[Rows * Columns], At[Rows * Columns], B[Rows];
    for (int i = 0; i < rows; ++i) {
      const double L = std::log(x[i + 1]);
      A[Columns * i + 0] = 1;
      A[Columns * i + 1] = L;
      A[Columns * i + 2] = L * L;
      A[Columns * i + 3] = L * L * L;
      if ((y[i + 1] - a[4]) <= 0 || !std::isfinite(L))
        return false;
      B[i] = std::log(y[i + 1] - a[4]);
    }

    double AtA[Columns * Columns], inverse[Columns * Columns];
    double Atb[Columns], solution[Columns];
    solvers::transpose(At, A, rows, Columns);
    solvers::multiply(AtA, At, A, Columns, Columns, rows);
    solvers::multiply(Atb, At, B, Columns, 1, rows);
    if (!solvers::invert4(inverse, AtA))
      return false;
    solvers::multiply(solution, inverse, Atb, Columns, 1, Columns);

    a[0] = std::exp(solution[0]);
    a[1] = solution[1];
    a[2] = solution[2];
    a[3] = solution[3];
    return std::isfinite(a[0]) && std::isfinite(a[1]) && std::isfinite(a[2]) &&
           std::isfinite(a[3]) && std::isfinite(a[4]);
  }
};

} // namespace calibfit

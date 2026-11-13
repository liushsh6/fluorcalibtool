#pragma once

#include <algorithm>
#include <cmath>
#include <limits>

#include "../iface/ICalibModel.hpp"
#include "../solvers/Inverse.hpp"
#include "../core/StableMath.hpp"
#include "../solvers/LeastSquaresQR.hpp"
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
    diagnostics = FitDiagnostics();
    diagnostics.status = FitStatus::InvalidInput;
    if (!x || !y || n < 5 || n > Limits::max_points)
      return false;
    double X[Limits::max_points] = {}, Y[Limits::max_points] = {};
    solvers::sort_samples(x, y, n, X, Y);
    double ymin = std::numeric_limits<double>::infinity();
    double ymax = -ymin, scale = 1e-12;
    double minPositive = std::numeric_limits<double>::infinity();
    for (std::size_t i = 0; i < n; ++i) {
      if (!std::isfinite(X[i]) || !std::isfinite(Y[i]) || X[i] < 0 ||
          (i && !(X[i] > X[i - 1])))
        return false;
      ymin = std::min(ymin, Y[i]);
      ymax = std::max(ymax, Y[i]);
      scale = std::max(scale, std::fabs(Y[i]));
      if (X[i] > 0)
        minPositive = std::min(minPositive, X[i]);
    }
    if (!(ymax > ymin) || !(X[n-1] > 0) ||
        !std::isfinite(minPositive))
      return false;
    const double xref = std::sqrt(minPositive * X[n - 1]);
    const double logRef = std::log(xref), xscale = X[n - 1];
    const Residual residual = {X, Y, n, logRef, xref, xscale, scale};
    const double trend = Y[n - 1] >= Y[0] ? 1.0 : -1.0;
    const double spread = ymax - ymin;
    const double initials[5][4] = {
        {1.2, 0.05, 1.0, 0.0},
        {1.6, 0.15, 1.0, 0.0},
        {2.0, 0.25, 0.5, 0.5},
        {3.0, 0.50, 1.5, -0.5},
        {2.0, 0.20, 2.0, 0.0}};
    double best[5] = {};
    double bestCost = std::numeric_limits<double>::infinity();
    bool found = false;
    diagnostics.status = FitStatus::NumericalFailure;
    for (unsigned seed = 0; seed < 5; ++seed) {
      const double K = trend * initials[seed][0] * spread;
      const double R = Y[0] - trend * initials[seed][1] * spread;
      const double midway = Y[n / 2];
      const double fraction = clamp_value((midway - R) / K,
                                          1e-3, 1.0 - 1e-3);
      const double b = initials[seed][2];
      const double c = initials[seed][3];
      const double center = std::log(fraction / (1.0 - fraction));
      const double tlog = std::log(X[n / 2] / xref);
      const double tlin = (X[n / 2] - xref) / xscale;
      double p[5] = {K / scale, center - b*tlog - c*tlin, b, c, R / scale};
      const solvers::QrLmResult result =
          solvers::least_squares_qr(residual, p, n, 5);
      diagnostics.iterations += result.iterations;
      if (result.status == solvers::QrLmStatus::MaxIterations)
        diagnostics.status = FitStatus::IterationLimit;
      else if (result.status == solvers::QrLmStatus::NoProgress &&
               diagnostics.status != FitStatus::IterationLimit)
        diagnostics.status = FitStatus::Stalled;
      if (result.status != solvers::QrLmStatus::Converged)
        continue;
      const double candidate[] = {
          p[0] * scale, p[1] - p[2] * logRef - p[3] * xref / xscale,
          p[2], p[3] / xscale, p[4] * scale};
      bool finite = true;
      for (int j = 0; j < 5; ++j)
        if (!std::isfinite(static_cast<float>(candidate[j])))
          finite = false;
      if (!finite) continue;
      Coefficients stored{};
      set_scalars(stored, candidate, 5);
      if (!valid_on_domain(stored, Domain(X[0], X[n - 1])))
        continue;
      if (result.cost < bestCost) {
        bestCost = result.cost;
        std::copy(candidate, candidate + 5, best);
        found = true;
      }
      if (bestCost < 1e-24) break;
    }
    if (!found)
      return false;
    set_scalars(out, best, 5);
    diagnostics.status = FitStatus::Success;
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
    return R + K * logistic_fraction(-s);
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
  struct Residual {
    const double *x, *y;
    std::size_t n;
    double logRef, xref, xscale, yscale;
    // p = (K/yscale, A+B*log(xref)+C*xref, B, C*xscale, R/yscale).
    bool operator()(const double p[5], double *r, double (*jac)[5]) const {
      for (int j = 0; j < 5; ++j)
        if (!std::isfinite(p[j]) || std::fabs(p[j]) > 200)
          return false;
      for (std::size_t i = 0; i < n; ++i) {
        const double tlog = x[i] > 0 ? std::log(x[i]) - logRef : 0;
        const double tlin = x[i] > 0 ? (x[i] - xref) / xscale : 0;
        const double sigmoid = x[i] > 0
            ? logistic_fraction(-(p[1] + p[2]*tlog + p[3]*tlin)) : 0;
        const double prediction = p[4] + p[0] * sigmoid;
        r[i] = prediction - y[i] / yscale;
        if (!std::isfinite(r[i])) return false;
        if (jac) {
          const double v = p[0] * sigmoid * (1 - sigmoid);
          jac[i][0] = sigmoid;
          jac[i][1] = v;
          jac[i][2] = v * tlog;
          jac[i][3] = v * tlin;
          jac[i][4] = 1;
        }
      }
      return true;
    }
  };
};

} // namespace calibfit

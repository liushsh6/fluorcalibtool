#pragma once

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <limits>

#include "../iface/ICalibModel.hpp"
#include "../core/StableMath.hpp"
#include "../solvers/TrustRegionLM.hpp"
#include "../solvers/SortSamples.hpp"

namespace calibfit {

// y = a*x^b / (c^b + x^b). Scalars: a, b, c.
class HillModel final : public ICalibModel {
public:
  constexpr HillModel() {}

  std::size_t min_points(const FitOptions &) const override { return 3; }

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
    if (!x || !y || n < 3 || n > Limits::max_points)
      return false;
    double xmin = DBL_MAX, xmax = 0.0, ymax = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
      if (!std::isfinite(x[i]) || !std::isfinite(y[i]) || x[i] < 0.0)
        return false;
      if (x[i] > 0.0) {
        xmin = std::min(xmin, x[i]);
        xmax = std::max(xmax, x[i]);
      }
      ymax = std::max(ymax, y[i]);
    }
    if (!(xmin < xmax) || !(ymax > 0.0))
      return false;

    // Trust-region QR and residual-cost reductions are floating-point
    // order-sensitive. A calibration is an unordered set of measured pairs;
    // use one canonical order for every initialization and LM iteration.
    double sortedX[Limits::max_points], sortedY[Limits::max_points];
    solvers::sort_samples(x, y, n, sortedX, sortedY);
    x = sortedX;
    y = sortedY;

    diagnostics.status = FitStatus::NumericalFailure;
    const double logXscale = 0.5 * (std::log(xmin) + std::log(xmax));
    const HillResidual function = {x, y, n, ymax, logXscale};
    // Multi-start minimizes dependence on the initial asymptote estimate.
    const double seeds[4][3] = {
        {std::log(1.5), 0.0, 0.0},
        {std::log(3.0), std::log(2.0), std::log(xmax) - logXscale},
        {std::log(1.1), std::log(0.7), std::log(xmin) - logXscale},
        {std::log(1.5), std::log(3.0), 0.0}};
    double best[3] = {};
    double bestCost = std::numeric_limits<double>::infinity();
    bool solved = false;
    for (int start = 0; start < 4; ++start) {
      double parameters[3] = {seeds[start][0], seeds[start][1],
                              seeds[start][2]};
      const solvers::Lm3Result result =
          solvers::levenberg_marquardt_qr3(function, parameters, n);
      diagnostics.iterations += static_cast<unsigned>(result.iterations);
      // An unusable start must not hide another start that reached a stopping
      // condition after making progress.
      if (result.status == solvers::Lm3Status::MaxIterations)
        diagnostics.status = FitStatus::IterationLimit;
      else if (result.status == solvers::Lm3Status::NoProgress &&
               diagnostics.status != FitStatus::IterationLimit)
        diagnostics.status = FitStatus::Stalled;
      if (result.status != solvers::Lm3Status::Converged ||
          !std::isfinite(result.cost))
        continue;
      const double a = ymax * std::exp(parameters[0]);
      const double b = std::exp(parameters[1]);
      const double c = std::exp(logXscale + parameters[2]);
      const float fa = static_cast<float>(a);
      const float fb = static_cast<float>(b);
      const float fc = static_cast<float>(c);
      if (!(fa > 0.0f && fb > 0.0f && fc > 0.0f) || !std::isfinite(fa) ||
          !std::isfinite(fb) || !std::isfinite(fc))
        continue;

      double sse = 0.0;
      for (std::size_t i = 0; i < n; ++i) {
        const double prediction = curve(a, b, c, x[i]);
        if (!std::isfinite(prediction)) {
          sse = std::numeric_limits<double>::infinity();
          break;
        }
        const double scaledResidual = (prediction - y[i]) / ymax;
        sse += scaledResidual * scaledResidual;
      }
      if (sse < bestCost) {
        bestCost = sse;
        best[0] = a;
        best[1] = b;
        best[2] = c;
        solved = true;
      }
      if (bestCost < 1e-24)
        break;
    }
    if (!solved)
      return false;
    set_scalars(out, best, 3);
    diagnostics.status = FitStatus::Success;
    return true;
  }

  double forward(const Coefficients &p, double x) const override {
    const double a = p.scalars[0], b = p.scalars[1], c = p.scalars[2];
    if (!(a > 0.0 && b > 0.0 && c > 0.0))
      return std::numeric_limits<double>::quiet_NaN();
    if (!(x > 0.0))
      return 0.0;
    return a * logistic_fraction(b * (std::log(c) - std::log(x)));
  }

  // x = c*(y/(a-y))^(1/b). A configured range takes priority over
  // asymptote regularization, including for steep curves near saturation.
  double inverse(const Coefficients &p, double y,
                 const Domain &domain) const override {
    if (!std::isfinite(y))
      return std::numeric_limits<double>::quiet_NaN();
    const double a = p.scalars[0], b = p.scalars[1], c = p.scalars[2];
    if (!(a > 0 && b > 0 && c > 0))
      return std::numeric_limits<double>::quiet_NaN();

    if (domain.valid()) {
      if (!valid_on_domain(p, domain))
        return std::numeric_limits<double>::quiet_NaN();
      if (y <= forward(p, domain.low))
        return domain.low;
      if (y >= forward(p, domain.high))
        return domain.high;
    }

    const double eps = std::max(1e-12, 1e-12 * a);
    double yb = y;
    if (yb <= 0.0)
      yb = eps;
    if (yb >= a)
      yb = a - eps;

    const double lnratio = std::log(yb) - std::log(a - yb);
    const double x = c * std::exp(lnratio / b);
    return std::isfinite(x) ? domain.clamp(x)
                            : std::numeric_limits<double>::quiet_NaN();
  }

  bool valid(const Coefficients &c) const override {
    return scalars_valid(c, 3) && c.scalars[0] > 0.0f && c.scalars[1] > 0.0f &&
           c.scalars[2] > 0.0f;
  }

  bool valid_on_domain(const Coefficients &c,
                       const Domain &domain) const override {
    return ICalibModel::valid_on_domain(c, domain) && domain.low >= 0.0;
  }

private:
  struct HillResidual {
    const double *x;
    const double *y;
    std::size_t n;
    double yscale;
    double logXscale;

    // Parameters are log(a/yscale), log(b), log(c/xscale). Reject extreme
    // trials instead of silently clamping parameters and corrupting Jacobians.
    bool operator()(const double p[3], double *residual,
                    double (*jac)[3]) const {
      if (!residual || !std::isfinite(p[0]) || !std::isfinite(p[1]) ||
          !std::isfinite(p[2]) || std::fabs(p[0]) > 25.0 ||
          std::fabs(p[1]) > 7.0 || std::fabs(p[2]) > 25.0)
        return false;
      const double ratioA = std::exp(p[0]);
      const double b = std::exp(p[1]);
      const double logC = logXscale + p[2];
      for (std::size_t i = 0; i < n; ++i) {
        if (x[i] == 0.0) {
          residual[i] = -y[i] / yscale;
          if (jac)
            for (int j = 0; j < 3; ++j)
              jac[i][j] = 0.0;
          continue;
        }
        const double raw = b * (logC - std::log(x[i]));
        const double clipped = clamp_value(raw, -50.0, 50.0);
        const double sigmoid = 1.0 / (1.0 + std::exp(clipped));
        const double predicted = ratioA * sigmoid;
        residual[i] = predicted - y[i] / yscale;
        if (jac) {
          const double derivative = raw > -50.0 && raw < 50.0
                                        ? ratioA * sigmoid * (1.0 - sigmoid)
                                        : 0.0;
          jac[i][0] = predicted;
          jac[i][1] = -derivative * raw;
          jac[i][2] = -derivative * b;
        }
        if (!std::isfinite(residual[i]))
          return false;
      }
      return true;
    }
  };

  static double curve(double a, double b, double c, double x) {
    if (!(x >= 0.0) || !(a > 0.0) || !(b > 0.0) || !(c > 0.0))
      return std::numeric_limits<double>::quiet_NaN();
    if (x == 0.0)
      return 0.0; // Zero-concentration limit.
    const double t = clamp_value(b * (std::log(c) - std::log(x)), -50.0, 50.0);
    return a * (1.0 / (1.0 + std::exp(t)));
  }
};

} // namespace calibfit

#pragma once

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <limits>

#include "../iface/ICalibModel.hpp"
#include "../core/StableMath.hpp"
#include "../solvers/TrustRegionLM.hpp"
#include "../solvers/ElisaHillFit.hpp"
#include "../solvers/SortSamples.hpp"
#include "../solvers/ConcentrationResolution.hpp"

namespace calibfit {

// y = a / (1 + (c/x)^b). Scalars: a, b, c.
// a,c > 0; b > 0 increases and b < 0 decreases. At zero use the
// continuous right-hand limit (0 for positive b, a for negative b).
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
    double xmin = DBL_MAX, xmax = 0.0, ymax = 0.0, ymin = DBL_MAX;
    for (std::size_t i = 0; i < n; ++i) {
      if (!std::isfinite(x[i]) || !std::isfinite(y[i]) || x[i] < 0.0)
        return false;
      if (x[i] > 0.0) {
        xmin = std::min(xmin, x[i]);
        xmax = std::max(xmax, x[i]);
      }
      ymax = std::max(ymax, y[i]);
      ymin = std::min(ymin, y[i]);
    }
    if (!(xmin < xmax) || !(ymax > 0.0))
      return false;
    if (!(ymax > ymin)) {
      diagnostics.status = FitStatus::NonInvertible;
      return false;
    }

    // Trust-region QR and residual-cost reductions are floating-point
    // order-sensitive. A calibration is an unordered set of measured pairs;
    // use one canonical order for every initialization and LM iteration.
    double sortedX[Limits::max_points], sortedY[Limits::max_points];
    solvers::sort_samples(x, y, n, sortedX, sortedY);
    x = sortedX;
    y = sortedY;

    // A constant response cannot identify a nonzero Hill exponent. Use the
    // whole sample trend, rather than only two noisy endpoints, to select the
    // sign of the exponent. Scaling avoids unit-dependent trend decisions.
    double meanX = 0, meanY = 0;
    for (std::size_t i = 0; i < n; ++i) {
      if (i && !(x[i] > x[i - 1]))
        return false;
      const double normalizedY = y[i] / ymax;
      if (!std::isfinite(normalizedY)) {
        diagnostics.status = FitStatus::NumericalFailure;
        return false;
      }
      meanX += (x[i] / xmax) / double(n);
      meanY += normalizedY / double(n);
    }
    double trend = 0;
    for (std::size_t i = 0; i < n; ++i)
      trend += (x[i] / xmax - meanX) * (y[i] / ymax - meanY);
    if (!std::isfinite(trend)) {
      diagnostics.status = FitStatus::NumericalFailure;
      return false;
    }
    if (trend == 0.0) {
      diagnostics.status = FitStatus::NonInvertible;
      return false;
    }
    const double direction = trend > 0.0 ? 1.0 : -1.0;

    // Match the original standard-software path when its actual serialized
    // curve is legal. Its stopping rule is intentionally different from the
    // multistart residual minimizer below; lowest SSE is not the compatibility
    // selection rule. Unusable numerical/domain results retain the robust path.
    solvers::ElisaHillFit compatibility;
    const solvers::ElisaHillResult standard = compatibility.solve(x, y, n);
    diagnostics.iterations = standard.iterations;
    if (standard.status == 0) {
      const double scalars[] = {standard.parameters[0], standard.parameters[2],
                                standard.parameters[1]};
      bool representable = true;
      for (double value : scalars)
        representable = representable && std::isfinite(value) &&
                        std::fabs(value) <= double(FLT_MAX);
      representable = representable && scalars[0] > 0.0 &&
                      scalars[1] * direction > 0.0 && scalars[2] > 0.0;
      if (representable) {
        Coefficients candidate = {};
        set_scalars(candidate, scalars, 3);
        const Domain domain(x[0], x[n - 1]);
        const bool usable =
            solvers::resolves_concentration(*this, candidate, domain, x, n);
        if (usable) {
          out = candidate;
          diagnostics.status = FitStatus::Success;
          return true;
        }
      }
    }

    diagnostics.status = FitStatus::NumericalFailure;
    const double logXscale = 0.5 * (std::log(xmin) + std::log(xmax));
    const HillResidual function = {x, y, n, ymax, logXscale, direction};
    // Multi-start minimizes dependence on the initial asymptote estimate.
    const double seeds[6][3] = {
        {std::log(1.5), 0.0, 0.0},
        {std::log(3.0), std::log(2.0), std::log(xmax) - logXscale},
        {std::log(1.1), std::log(0.7), std::log(xmin) - logXscale},
        {std::log(1.5), std::log(3.0), 0.0},
        {std::log(3.0), std::log(0.01), std::log(xmax) - logXscale},
        {std::log(1.5), std::log(0.1), 0.0}};
    double best[3] = {};
    double bestCost = std::numeric_limits<double>::infinity();
    bool solved = false;
    bool unresolvedConcentration = false;
    for (int start = 0; start < 6; ++start) {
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
      const double b = direction * std::exp(parameters[1]);
      const double c = std::exp(logXscale + parameters[2]);
      if (!std::isfinite(a) || !std::isfinite(b) || !std::isfinite(c) ||
          !(a > 0.0 && b * direction > 0.0 && c > 0.0) || a > double(FLT_MAX) ||
          std::fabs(b) > double(FLT_MAX) || c > double(FLT_MAX))
        continue;
      const float fa = static_cast<float>(a);
      const float fb = static_cast<float>(b);
      const float fc = static_cast<float>(c);
      if (!(fa > 0.0f && fb * direction > 0.0 && fc > 0.0f) ||
          !std::isfinite(fa) || !std::isfinite(fb) || !std::isfinite(fc))
        continue;

      const double scalars[] = {a, b, c};
      Coefficients candidate = {};
      set_scalars(candidate, scalars, 3);
      if (!solvers::resolves_concentration(*this, candidate,
                                           Domain(x[0], x[n - 1]), x, n)) {
        unresolvedConcentration = true;
        continue;
      }
      double sse = 0.0;
      for (std::size_t i = 0; i < n; ++i) {
        const double prediction = forward(candidate, x[i]);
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
    if (!solved) {
      if (unresolvedConcentration)
        diagnostics.status = FitStatus::NonInvertible;
      return false;
    }
    set_scalars(out, best, 3);
    diagnostics.status = FitStatus::Success;
    return true;
  }

  double forward(const Coefficients &p, double x) const override {
    const double a = p.scalars[0], b = p.scalars[1], c = p.scalars[2];
    if (!(a > 0.0 && b != 0.0 && c > 0.0) || !std::isfinite(a) ||
        !std::isfinite(b) || !std::isfinite(c) || !(x >= 0.0))
      return std::numeric_limits<double>::quiet_NaN();
    if (x == 0.0)
      return b > 0.0 ? 0.0 : a;
    return a * logistic_fraction(b * (std::log(c) - std::log(x)));
  }

  // x = c*(y/(a-y))^(1/b). A configured range takes priority over
  // asymptote regularization, including for steep curves near saturation.
  double inverse(const Coefficients &p, double y,
                 const Domain &domain) const override {
    if (!std::isfinite(y))
      return std::numeric_limits<double>::quiet_NaN();
    const double a = p.scalars[0], b = p.scalars[1], c = p.scalars[2];
    if (!(a > 0 && b != 0 && c > 0) || !std::isfinite(a) || !std::isfinite(b) ||
        !std::isfinite(c))
      return std::numeric_limits<double>::quiet_NaN();

    if (domain.valid()) {
      if (!valid_on_domain(p, domain))
        return std::numeric_limits<double>::quiet_NaN();
      const double low = forward(p, domain.low);
      const double high = forward(p, domain.high);
      if ((b > 0 && y <= low) || (b < 0 && y >= low))
        return domain.low;
      if ((b > 0 && y >= high) || (b < 0 && y <= high))
        return domain.high;
    }

    const double eps = std::max(1e-12, 1e-12 * a);
    double yb = y;
    if (yb <= 0.0)
      yb = eps;
    if (yb >= a)
      yb = a - eps;

    const double lnratio = std::log(yb) - std::log(a - yb);
    // Keep the concentration scale inside the exponent: exp(lnratio/b)
    // alone may overflow or underflow even when the final x is finite.
    const double x = std::exp(std::log(c) + lnratio / b);
    return std::isfinite(x) ? domain.clamp(x)
                            : std::numeric_limits<double>::quiet_NaN();
  }

  bool valid(const Coefficients &c) const override {
    return scalars_valid(c, 3) && c.scalars[0] > 0.0f && c.scalars[1] != 0.0f &&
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
    double direction;

    // Parameters are log(a/yscale), log(abs(b)), log(c/xscale). Reject extreme
    // trials instead of silently clamping parameters and corrupting Jacobians.
    bool operator()(const double p[3], double *residual,
                    double (*jac)[3]) const {
      if (!residual || !std::isfinite(p[0]) || !std::isfinite(p[1]) ||
          !std::isfinite(p[2]) || std::fabs(p[0]) > 25.0 ||
          std::fabs(p[1]) > 7.0 || std::fabs(p[2]) > 25.0)
        return false;
      const double ratioA = std::exp(p[0]);
      const double b = direction * std::exp(p[1]);
      const double logC = logXscale + p[2];
      for (std::size_t i = 0; i < n; ++i) {
        if (x[i] == 0.0) {
          const double prediction = direction > 0.0 ? 0.0 : ratioA;
          residual[i] = prediction - y[i] / yscale;
          if (jac) {
            jac[i][0] = prediction;
            jac[i][1] = jac[i][2] = 0.0;
          }
          continue;
        }
        const double raw = b * (logC - std::log(x[i]));
        const double sigmoid = logistic_fraction(raw);
        const double predicted = ratioA * sigmoid;
        residual[i] = predicted - y[i] / yscale;
        if (jac) {
          const double derivative = ratioA * sigmoid * logistic_fraction(-raw);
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
};

} // namespace calibfit

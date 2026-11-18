#pragma once

#include <algorithm>
#include <cmath>
#include <limits>

#include "../iface/ICalibModel.hpp"
#include "../core/StableMath.hpp"
#include "../solvers/ConcentrationResolution.hpp"
#include "../solvers/ElisaLogistic3Fit.hpp"
#include "../solvers/LeastSquaresQR.hpp"
#include "../solvers/SortSamples.hpp"

namespace calibfit {

// y = a / (1 + b*exp(-c*x)). Scalars and wire order: a, b, c.
// The production model intentionally represents increasing curves (c>0).
class Logist3PModel final : public ICalibModel {
public:
  constexpr Logist3PModel() {}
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
    for (std::size_t i = 0; i < n; ++i)
      if (!std::isfinite(x[i]) || !std::isfinite(y[i]) || x[i] < 0.0)
        return false;
    double X[Limits::max_points], Y[Limits::max_points];
    solvers::sort_samples(x, y, n, X, Y);
    for (std::size_t i = 1; i < n; ++i)
      if (!(X[i] > X[i - 1]))
        return false;
    const double xmin = X[0], span = X[n - 1] - xmin;
    const double ymax = *std::max_element(Y, Y + n);
    if (!(span > 0) || !(ymax > 0))
      return false;
    // The stored c is strictly positive: this model cannot fit a falling
    // response. Reject a decreasing overall trend instead of publishing a
    // superficially converged, nearly-flat increasing calibration.
    if (!(Y[n - 1] > Y[0])) {
      diagnostics.status = FitStatus::Failure;
      return false;
    }
    solvers::ElisaLogistic3Fit compatibility;
    const solvers::ElisaFitResult<3> standard = compatibility.solve(X, Y, n);
    diagnostics.iterations = standard.iterations;
    if (standard.status == 0 && std::fabs(standard.parameters[2]) <= 80.0) {
      const double scalars[] = {standard.parameters[0],
                                std::exp(standard.parameters[2]),
                                standard.parameters[1]};
      if (representable(scalars)) {
        Coefficients candidate{};
        set_scalars(candidate, scalars, 3);
        if (solvers::resolves_concentration(*this, candidate,
                                            Domain(xmin, X[n - 1]), X, n)) {
          out = candidate;
          diagnostics.status = FitStatus::Success;
          return true;
        }
      }
    }
    const double yscale = std::max(ymax, 1e-12);
    const Residual evaluator = {X, Y, n, xmin, span, yscale};
    diagnostics.status = FitStatus::NumericalFailure;
    const double amplitude[] = {1.05, 1.5, 4.0};
    double best[3] = {};
    double bestCost = std::numeric_limits<double>::infinity();
    bool solved = false;
    bool unresolved = false;
    for (unsigned seed = 0; seed < 3; ++seed) {
      const double a = ymax * amplitude[seed];
      const double first = clamp_value(Y[0] / a, 1e-5, 1.0 - 1e-5);
      const double last = clamp_value(Y[n - 1] / a, 1e-5, 1.0 - 1e-5);
      const double firstLogit = std::log(first) - std::log(1 - first);
      const double lastLogit = std::log(last) - std::log(1 - last);
      const double slope = std::max(1e-4, lastLogit - firstLogit);
      double p[5] = {std::log(a / yscale), firstLogit,
                     std::log(seed == 2 ? 0.5 * slope : slope), 0, 0};
      const solvers::QrLmResult result =
          solvers::least_squares_qr(evaluator, p, n, 3);
      diagnostics.iterations += result.iterations;
      if (result.status == solvers::QrLmStatus::MaxIterations)
        diagnostics.status = FitStatus::IterationLimit;
      else if (result.status == solvers::QrLmStatus::NoProgress &&
               diagnostics.status != FitStatus::IterationLimit)
        diagnostics.status = FitStatus::Stalled;
      if (result.status != solvers::QrLmStatus::Converged)
        continue;
      const double fittedA = yscale * std::exp(p[0]);
      const double fittedC = std::exp(p[2]) / span;
      const double logB = fittedC * xmin - p[1];
      if (!(fittedA > 0 && fittedC > 0) || !std::isfinite(logB) ||
          std::fabs(logB) > 80.0)
        continue;
      const double fittedB = std::exp(logB);
      const double candidate[] = {fittedA, fittedB, fittedC};
      if (!representable(candidate))
        continue;
      Coefficients stored{};
      set_scalars(stored, candidate, 3);
      double storedCost = 0.0;
      for (std::size_t i = 0; i < n; ++i) {
        const double residual = (forward(stored, X[i]) - Y[i]) / yscale;
        storedCost += residual * residual;
      }
      if (storedCost < bestCost) {
        if (!solvers::resolves_concentration(*this, stored,
                                            Domain(xmin, X[n - 1]), X, n)) {
          unresolved = true;
          continue;
        }
        bestCost = storedCost;
        for (int j = 0; j < 3; ++j)
          best[j] = candidate[j];
        solved = true;
      }
      if (bestCost < 1e-24)
        break;
    }
    if (!solved) {
      if (unresolved)
        diagnostics.status = FitStatus::NonInvertible;
      return false;
    }
    set_scalars(out, best, 3);
    diagnostics.status = FitStatus::Success;
    return true;
  }

  double forward(const Coefficients &p, double x) const override {
    const double a = p.scalars[0], b = p.scalars[1], c = p.scalars[2];
    if (!(a > 0.0 && b > 0.0 && c > 0.0))
      return std::numeric_limits<double>::quiet_NaN();
    return a * logistic_fraction(std::log(b) - c * x);
  }

  double inverse(const Coefficients &p, double y,
                 const Domain &d) const override {
    if (!std::isfinite(y))
      return std::numeric_limits<double>::quiet_NaN();
    const double a = p.scalars[0], b = p.scalars[1], c = p.scalars[2];
    if (!(a > 0.0 && b > 0.0 && c > 0.0))
      return std::numeric_limits<double>::quiet_NaN();
    if (y <= 0.0)
      return d.low;
    if (y >= a)
      return d.high;
    const double v = std::log(a - y) - std::log(y);
    const double x = (v - std::log(b)) / (-c);
    return std::isfinite(x) ? x
                            : std::numeric_limits<double>::quiet_NaN();
  }

  bool valid(const Coefficients &c) const override {
    return scalars_valid(c, 3);
  }
  bool valid_on_domain(const Coefficients &c, const Domain &d) const override {
    // The fitted calibrators are nonnegative, but previously stored curves
    // may intentionally be evaluated over a negative concentration domain.
    // Logistic3P is algebraically defined on the whole real x axis.
    return ICalibModel::valid_on_domain(c, d) && c.scalars[0] > 0.0f &&
           c.scalars[1] > 0.0f && c.scalars[2] > 0.0f;
  }

private:
  static bool representable(const double (&scalars)[3]) {
    for (double value : scalars)
      if (!(value > 0.0 && value <= std::numeric_limits<float>::max()) ||
          static_cast<float>(value) == 0.0f)
        return false;
    return true;
  }

  struct Residual {
    const double *x;
    const double *y;
    std::size_t n;
    double xmin, span, yscale;
    // p=(ln(a/yscale), logit(xmin), ln(c*span)).
    bool operator()(const double p[5], double *residual,
                    double (*jac)[5]) const {
      if (!std::isfinite(p[0]) || !std::isfinite(p[1]) ||
          !std::isfinite(p[2]) || std::fabs(p[0]) > 30 ||
          std::fabs(p[1]) > 80 || std::fabs(p[2]) > 20)
        return false;
      const double a = std::exp(p[0]);
      const double slope = std::exp(p[2]);
      for (std::size_t i = 0; i < n; ++i) {
        const double t = (x[i] - xmin) / span;
        const double s = logistic_fraction(-p[1] - slope * t);
        const double predicted = a * s;
        residual[i] = predicted - y[i] / yscale;
        if (!std::isfinite(residual[i]))
          return false;
        if (jac) {
          const double derivative = predicted * (1.0 - s);
          jac[i][0] = predicted;
          jac[i][1] = derivative;
          jac[i][2] = derivative * slope * t;
          jac[i][3] = jac[i][4] = 0;
        }
      }
      return true;
    }
  };
};

} // namespace calibfit

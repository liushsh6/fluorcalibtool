#pragma once

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <limits>

#include "../core/StableMath.hpp"
#include "../iface/ICalibModel.hpp"
#include "LeastSquaresQR.hpp"
#include "Elisa4Fit.hpp"
#include "SortSamples.hpp"

namespace calibfit {
namespace solvers {

// 4PL and MMF are the same positive-slope sigmoid family, with independently
// signed asymptotes. Fit in centered log(x) and normalized response coordinates:
// y = a + (d-a)*sigmoid(b*(log(x)-log(c))), b = exp(logB).
// Uniform response normalization multiplies the original SSE by one constant;
// it does not change observation weights or fit a log-response objective.
struct Sigmoid4Residual {
  const double *logX;
  const double *y;
  std::size_t n;

  // The asymptotes are linear for fixed log(c), log(b). Profile them out at
  // every trial instead of asking LM to follow their strongly correlated
  // directions when the calibration does not cover a plateau.
  bool evaluate(const double p[5], double *residual, double (*jac)[5],
                double *asymptotes = nullptr) const {
    if (!std::isfinite(p[0]) || !std::isfinite(p[1]))
      return false;
    const double b = std::exp(p[1]);
    if (!(b > 0.0) || !std::isfinite(b))
      return false;
    // Use the smaller tail as the linear basis. Centering values near one
    // would discard the variation before linear elimination even starts.
    const bool leftTail = p[0] < 0.0;
    double fractions[Limits::max_points] = {};
    double derivatives[Limits::max_points][2] = {};
    double meanS = 0.0, meanY = 0.0, meanDerivative[2] = {};
    for (std::size_t i = 0; i < n; ++i) {
      if (std::isfinite(logX[i])) {
        const double z = b * (logX[i] - p[0]);
        if (!std::isfinite(z))
          return false;
        const double tail = std::exp(-std::fabs(z));
        const double denominator = 1.0 + tail;
        fractions[i] = leftTail ? (z >= 0.0 ? tail : 1.0) / denominator
                                : (z >= 0.0 ? 1.0 : tail) / denominator;
        const double derivative = tail / (denominator * denominator);
        derivatives[i][0] = (leftTail ? b : -b) * derivative;
        derivatives[i][1] = (leftTail ? -z : z) * derivative;
      } else {
        fractions[i] = leftTail ? 1.0 : 0.0;
      }
      meanS += fractions[i] / double(n);
      meanY += y[i] / double(n);
      for (int j = 0; j < 2; ++j)
        meanDerivative[j] += derivatives[i][j] / double(n);
    }
    double variance = 0.0, covariance = 0.0;
    double varianceDerivative[2] = {}, covarianceDerivative[2] = {};
    for (std::size_t i = 0; i < n; ++i) {
      const double ds = fractions[i] - meanS;
      variance += ds * ds;
      covariance += ds * (y[i] - meanY);
      for (int j = 0; j < 2; ++j) {
        const double centeredDerivative = derivatives[i][j] - meanDerivative[j];
        varianceDerivative[j] += 2.0 * ds * centeredDerivative;
        covarianceDerivative[j] += (y[i] - meanY) * centeredDerivative;
      }
    }
    if (!(variance > 0.0) || !std::isfinite(variance))
      return false;
    const double amplitude = covariance / variance;
    if (!std::isfinite(amplitude))
      return false;
    if (asymptotes) {
      asymptotes[leftTail ? 1 : 0] = meanY - amplitude * meanS;
      asymptotes[leftTail ? 0 : 1] = meanY + amplitude * (1.0 - meanS);
    }
    double amplitudeDerivative[2] = {};
    for (int j = 0; j < 2; ++j)
      amplitudeDerivative[j] =
          (covarianceDerivative[j] - amplitude * varianceDerivative[j]) /
          variance;
    for (std::size_t i = 0; i < n; ++i) {
      const double value = meanY + amplitude * (fractions[i] - meanS) - y[i];
      if (!std::isfinite(value))
        return false;
      if (residual)
        residual[i] = value;
      if (jac) {
        // Differentiate the refitted linear coefficients too. Freezing the
        // asymptotes here would not be the Jacobian of the profiled residual.
        for (int j = 0; j < 2; ++j) {
          jac[i][j] = amplitudeDerivative[j] * (fractions[i] - meanS) +
                      amplitude * (derivatives[i][j] - meanDerivative[j]);
          if (!std::isfinite(jac[i][j]))
            return false;
        }
      }
    }
    return true;
  }

  bool operator()(const double p[5], double *residual, double (*jac)[5]) const {
    return evaluate(p, residual, jac);
  }
};

// Optimize the logarithm of the scale which is actually serialized. In 4PL
// that scale is c; in MMF it is c^b. A smooth transform keeps otherwise useful
// tail fits from escaping to a scale that cannot be saved in a float.
struct StoredSigmoid4Residual {
  Sigmoid4Residual profile;
  double logCenter;
  bool mmf;

  static double low() {
    return std::log(double(std::numeric_limits<float>::denorm_min()));
  }
  static double high() { return std::log(double(FLT_MAX)); }

  bool decode(const double p[5], double q[5], double &midpointDerivative,
              double &slopeCrossDerivative) const {
    if (!std::isfinite(p[0]) || !std::isfinite(p[1]))
      return false;
    const double t = std::exp(-std::fabs(p[0]));
    const double fraction = p[0] >= 0.0 ? 1.0 / (1.0 + t) : t / (1.0 + t);
    const double logScale = low() + (high() - low()) * fraction;
    const double b = std::exp(p[1]);
    if (!(b > 0.0) || !std::isfinite(b))
      return false;
    q[0] = (mmf ? logScale / b : logScale) - logCenter;
    q[1] = p[1];
    midpointDerivative = (high() - low()) * t / ((1.0 + t) * (1.0 + t));
    if (mmf)
      midpointDerivative /= b;
    // With MMF's log(c^b) fixed, changing log(b) also changes log(c).
    slopeCrossDerivative = mmf ? -logScale / b : 0.0;
    return std::isfinite(q[0]) && std::isfinite(midpointDerivative) &&
           std::isfinite(slopeCrossDerivative);
  }

  void initialize(double midpoint, double slope, double p[5]) const {
    const double target =
        mmf ? slope * (logCenter + midpoint) : logCenter + midpoint;
    const double fraction = std::max(
        1e-10, std::min(1.0 - 1e-10, (target - low()) / (high() - low())));
    p[0] = std::log(fraction / (1.0 - fraction));
    p[1] = std::log(slope);
  }

  bool operator()(const double p[5], double *residual, double (*jac)[5]) const {
    double q[5] = {}, midpointDerivative, slopeCrossDerivative;
    if (!decode(p, q, midpointDerivative, slopeCrossDerivative) ||
        !profile.evaluate(q, residual, jac))
      return false;
    if (jac) {
      for (std::size_t i = 0; i < profile.n; ++i) {
        const double midpointJacobian = jac[i][0];
        jac[i][0] = midpointJacobian * midpointDerivative;
        jac[i][1] += midpointJacobian * slopeCrossDerivative;
        if (!std::isfinite(jac[i][0]) || !std::isfinite(jac[i][1]))
          return false;
      }
    }
    return true;
  }

  bool preserve_response(double q[5], const double *solvedResidual,
                         double asymptotes[2]) const {
    // A converged power-tail limit can have an uncovered asymptote beyond
    // float range, or lose its response when asymptotes are rounded separately.
    // Choose the midpoint nearest the data whose refitted response still
    // agrees with that converged solution at float precision. This reduces
    // unnecessary extrapolation without accepting a different fitted curve.
    const auto preserved = [&](double midpoint) {
      const double trial[5] = {midpoint, q[1], 0.0, 0.0, 0.0};
      double residual[Limits::max_points];
      if (!profile.evaluate(trial, residual, nullptr))
        return false;
      for (std::size_t i = 0; i < profile.n; ++i) {
        const double tolerance =
            16.0 * FLT_EPSILON *
            std::max(1.0, std::fabs(solvedResidual[i] + profile.y[i]));
        if (std::fabs(residual[i] - solvedResidual[i]) > tolerance)
          return false;
      }
      return true;
    };
    const double b = std::exp(q[1]);
    const double lo = (mmf ? low() / b : low()) - logCenter;
    const double hi = (mmf ? high() / b : high()) - logCenter;
    const double anchor = std::max(lo, std::min(0.0, hi));
    double good = q[0], bad = anchor;
    if (preserved(anchor)) {
      good = anchor;
    } else {
      for (int iteration = 0; iteration < 60; ++iteration) {
        const double midpoint = 0.5 * (good + bad);
        if (preserved(midpoint))
          good = midpoint;
        else
          bad = midpoint;
      }
    }
    q[0] = good;
    return profile.evaluate(q, nullptr, nullptr, asymptotes);
  }
};

// Mathematical monotonicity does not imply that the stored floating-point
// curve retains concentration information. In particular a finite step limit
// can round an entire tail to one asymptote. Use the same concentration
// resolution as the portable inverse audit, on actual forward/inverse calls.
inline bool sigmoid4_resolves_concentration(const ICalibModel &model,
                                            const Coefficients &candidate,
                                            const Domain &domain) {
  const double span = domain.high - domain.low;
  if (!(span > 0.0) || !std::isfinite(span))
    return false;
  const double delta = 1e-4 * span;
  const double low = model.forward(candidate, domain.low);
  const double high = model.forward(candidate, domain.high);
  if (!std::isfinite(low) || !std::isfinite(high) || low == high)
    return false;
  const double responseRoundoff = 128.0 *
                                  std::numeric_limits<double>::epsilon() *
                                  std::max(std::fabs(low), std::fabs(high));
  if ((domain.low + delta > domain.low &&
       std::fabs(model.forward(candidate, domain.low + delta) - low) <=
           responseRoundoff) ||
      (domain.high - delta < domain.high &&
       std::fabs(model.forward(candidate, domain.high - delta) - high) <=
           responseRoundoff))
    return false;
  const double tolerance =
      delta + 32.0 * std::numeric_limits<double>::epsilon() *
                  std::max(std::fabs(domain.low), std::fabs(domain.high));
  for (int spacing = 0; spacing < (domain.low > 0.0 ? 2 : 1); ++spacing) {
    const double logLow = domain.low > 0.0 ? std::log(domain.low) : 0.0;
    const double logSpan =
        domain.low > 0.0 ? std::log(domain.high) - logLow : 0.0;
    for (int i = 1; i < 32; ++i) {
      const double fraction = double(i) / 32.0;
      const double x = spacing == 0 ? domain.low + fraction * span
                                    : std::exp(logLow + fraction * logSpan);
      const double response = model.forward(candidate, x);
      const double recovered = model.inverse(candidate, response, domain);
      if (!std::isfinite(response) || !std::isfinite(recovered) ||
          std::fabs(recovered - x) > tolerance)
        return false;
    }
  }
  return true;
}

// Closed-form stationary step limits of the sigmoid family. One observation
// may carry the transition value; the other observations occupy two plateaus.
// Their means solve the linear normal equations. Matching the transition
// observation makes the two nonlinear limiting gradients vanish as well.
// Accept only finite stored curves that preserve this limit, its saturated
// derivatives and its normal equations to float precision.
inline bool consider_sigmoid4_step_boundaries(
    const ICalibModel &model, bool mmf, const double *x, const double *y,
    const Sigmoid4Residual &profile, double logCenter, double yCenter,
    double yScale, Coefficients &best, double &bestCost,
    bool &unresolvedConcentration) {
  bool improved = false;
  const std::size_t n = profile.n;
  for (std::size_t k = 0; k < n; ++k) {
    if (!(x[k] > 0.0))
      continue;
    double left = 0.0, right = 0.0;
    for (std::size_t i = 0; i < k; ++i)
      left += profile.y[i] / double(k);
    for (std::size_t i = k + 1; i < n; ++i)
      right += profile.y[i] / double(n - k - 1);
    double fraction = 0.5;
    if (k != 0 && k + 1 != n && left != right)
      fraction = (profile.y[k] - left) / (right - left);
    if (!(fraction > 0.0 && fraction < 1.0))
      continue;
    if (k == 0)
      left = 2.0 * profile.y[k] - right;
    if (k + 1 == n)
      right = 2.0 * profile.y[k] - left;
    double gap = std::numeric_limits<double>::infinity();
    if (k != 0 && x[k - 1] > 0.0 && x[k] > x[k - 1])
      gap = std::min(gap, std::log(x[k]) - std::log(x[k - 1]));
    if (k + 1 < n && x[k + 1] > x[k])
      gap = std::min(gap, std::log(x[k + 1]) - std::log(x[k]));
    if (!std::isfinite(gap))
      continue;
    double logit = std::log(fraction / (1.0 - fraction));
    const double logPivot = std::log(x[k]);
    double b = 2.0 * std::log(1.0 / FLT_EPSILON) / gap;
    if (mmf) {
      const double low = StoredSigmoid4Residual::low();
      const double high = StoredSigmoid4Residual::high();
      const double wire = b * logPivot - logit;
      // An endpoint has an unobserved plateau. At MMF's scale boundary that
      // plateau can absorb the pivot fraction, allowing a steeper representable
      // tail. Reserve float headroom for the following exact linear refit.
      if (k == 0 && logPivot > 0.0 && wire > high && profile.y[k] != right) {
        left = (std::copysign(double(FLT_MAX) / 4.0, profile.y[k] - right) -
                yCenter) /
               yScale;
        logit = std::log(std::fabs(left - profile.y[k])) -
                std::log(std::fabs(profile.y[k] - right));
      } else if (k + 1 == n && logPivot < 0.0 && wire < low &&
                 profile.y[k] != left) {
        right = (std::copysign(double(FLT_MAX) / 4.0, profile.y[k] - left) -
                 yCenter) /
                yScale;
        logit = std::log(std::fabs(profile.y[k] - left)) -
                std::log(std::fabs(right - profile.y[k]));
      }
      if (wire < low || wire > high) {
        if (logPivot == 0.0)
          continue;
        const double edge =
            wire < low ? std::nextafter(low, high) : std::nextafter(high, low);
        b = (edge + logit) / logPivot;
      }
    }
    if (!(b > 0.0) || !std::isfinite(b) || b > FLT_MAX)
      continue;
    float storedSlope = static_cast<float>(b);
    double logC = logPivot - logit / b;
    const double logScale =
        mmf ? std::max(StoredSigmoid4Residual::low(),
                       std::min(StoredSigmoid4Residual::high(), b * logC))
            : logC;
    const double scale = std::exp(logScale);
    if (!(scale > 0.0) || !std::isfinite(scale) || scale > FLT_MAX)
      continue;
    const float storedScale = static_cast<float>(scale);
    if (!(storedScale > 0.0f))
      continue;
    if (!mmf && logit != 0.0) {
      // Round c first, then compensate its rounding in the pivot fraction.
      const double delta = logPivot - std::log(double(storedScale));
      if (delta != 0.0) {
        const double exactSlope = logit / delta;
        if (exactSlope > 0.0 && exactSlope <= FLT_MAX)
          storedSlope = static_cast<float>(exactSlope);
      }
    }
    b = storedSlope;
    logC =
        mmf ? std::log(double(storedScale)) / b : std::log(double(storedScale));
    const double q[5] = {logC - logCenter, std::log(b), 0.0, 0.0, 0.0};
    double asymptotes[2], residual[Limits::max_points];
    if (!profile.evaluate(q, residual, nullptr, asymptotes))
      continue;
    double gradients[4] = {};
    bool saturated = true;
    for (std::size_t i = 0; i < n; ++i) {
      const double ideal = i < k ? left : i > k ? right : profile.y[k];
      const double tolerance =
          64.0 * FLT_EPSILON * std::max(1.0, std::fabs(ideal));
      if (std::fabs(residual[i] + profile.y[i] - ideal) > tolerance) {
        saturated = false;
        break;
      }
      const double z = std::isfinite(profile.logX[i])
                           ? b * (profile.logX[i] - q[0])
                           : -std::numeric_limits<double>::infinity();
      const double tail = std::exp(-std::fabs(z)), denominator = 1.0 + tail;
      const double s = (z >= 0.0 ? 1.0 : tail) / denominator;
      const double derivative = tail / (denominator * denominator);
      const double jac[4] = {1.0 - s, s, -b * (right - left) * derivative,
                             std::isfinite(z) ? z * (right - left) * derivative
                                              : 0.0};
      for (int j = 0; j < 4; ++j)
        gradients[j] += (ideal - profile.y[i]) * jac[j];
      if (i != k && (std::fabs(jac[2]) > tolerance / double(n) ||
                     std::fabs(jac[3]) > tolerance / double(n)))
        saturated = false;
    }
    for (double gradient : gradients)
      if (!std::isfinite(gradient) || std::fabs(gradient) > 64.0 * FLT_EPSILON)
        saturated = false;
    if (!saturated)
      continue;
    const double a = yCenter + yScale * asymptotes[0];
    const double d = yCenter + yScale * asymptotes[1];
    const double values[] = {a, mmf ? double(storedScale) : b,
                             mmf ? d : double(storedScale), mmf ? b : d};
    bool representable = true;
    for (double value : values)
      representable =
          representable && std::isfinite(value) && std::fabs(value) <= FLT_MAX;
    if (!representable)
      continue;
    Coefficients candidate = {};
    set_scalars(candidate, values, 4);
    if (!model.valid(candidate) ||
        !model.valid_on_domain(candidate, Domain(x[0], x[n - 1])))
      continue;
    bool preserved = true;
    double cost = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
      const double r = (model.forward(candidate, x[i]) - y[i]) / yScale;
      const double ideal = i < k ? left : i > k ? right : profile.y[k];
      preserved =
          preserved && std::isfinite(r) &&
          std::fabs(r - residual[i]) <=
              64.0 * FLT_EPSILON *
                  std::max(1.0, std::fabs(residual[i] + profile.y[i])) &&
          std::fabs(r + profile.y[i] - ideal) <=
              64.0 * FLT_EPSILON * std::max(1.0, std::fabs(ideal));
      cost += r * r;
    }
    if (preserved && std::isfinite(cost) && cost < bestCost) {
      if (sigmoid4_resolves_concentration(model, candidate,
                                          Domain(x[0], x[n - 1]))) {
        bestCost = cost;
        best = candidate;
        improved = true;
      } else {
        unresolvedConcentration = true;
      }
    }
  }
  return improved;
}

// Uses the public model to validate and score the float coefficients that will
// actually be stored, rather than selecting a double-only or unrepresentable
// optimum. Existing coefficient order and saved-curve evaluation stay intact.
inline bool fit_sigmoid4(const ICalibModel &model, bool mmf, const double *x,
                         const double *y, std::size_t n, Coefficients &out,
                         FitDiagnostics &diagnostics) {
  diagnostics = FitDiagnostics();
  diagnostics.status = FitStatus::InvalidInput;
  if (!x || !y || n < 4 || n > Limits::max_points)
    return false;
  double xmin = DBL_MAX, xmax = 0.0, ymin = DBL_MAX, ymax = -DBL_MAX;
  unsigned positive = 0;
  for (std::size_t i = 0; i < n; ++i) {
    if (!std::isfinite(x[i]) || !std::isfinite(y[i]) || x[i] < 0.0)
      return false;
    if (x[i] > 0.0) {
      xmin = std::min(xmin, x[i]);
      xmax = std::max(xmax, x[i]);
      ++positive;
    }
    ymin = std::min(ymin, y[i]);
    ymax = std::max(ymax, y[i]);
  }
  if (positive < 3 || !(xmin < xmax))
    return false;
  diagnostics.status = FitStatus::NumericalFailure;
  // A positive-slope sigmoid is a convex blend of its float asymptotes.
  // Such responses cannot be represented by any stored member of this family.
  if (ymin < -FLT_MAX || ymax > FLT_MAX)
    return false;
  if (ymin == ymax) {
    // Keep the direct-model exact-flat contract; CalibEngine separately rejects
    // this structurally valid draft because it has no unique inverse.
    const double scalars[] = {ymin, 1.0, mmf ? ymin : 1.0, mmf ? 1.0 : ymin};
    Coefficients candidate = {};
    set_scalars(candidate, scalars, 4);
    if (!model.valid(candidate))
      return false;
    out = candidate;
    diagnostics.status = FitStatus::Success;
    return true;
  }

  double orderedX[Limits::max_points], orderedY[Limits::max_points];
  sort_samples(x, y, n, orderedX, orderedY);
  x = orderedX;
  y = orderedY;
  const Domain sampleDomain(x[0], x[n - 1]);
  double logX[Limits::max_points], normalizedY[Limits::max_points];
  const double logCenter = 0.5 * (std::log(xmin) + std::log(xmax));
  const double logSpan = std::log(xmax) - std::log(xmin);
  const double yCenter = 0.5 * (ymin + ymax), yScale = ymax - ymin;
  for (std::size_t i = 0; i < n; ++i) {
    logX[i] = x[i] == 0.0 ? -std::numeric_limits<double>::infinity()
                          : std::log(x[i]) - logCenter;
    normalizedY[i] = (y[i] - yCenter) / yScale;
  }
  const Sigmoid4Residual profile = {logX, normalizedY, n};
  // These are changes in log odds across the observed log concentration span.
  // The same twelve starts cover broad and steep transitions in any x units.
  const double slopes[] = {0.5, 2.0, 8.0, 32.0};
  std::size_t first = 0;
  while (x[first] == 0.0)
    ++first;
  std::size_t second = first + 1, penultimate = n - 2;
  while (second < n - 1 && x[second] == x[first])
    ++second;
  while (penultimate > first && x[penultimate] == x[n - 1])
    --penultimate;
  // Balance the internal start by observation count. With uneven log spacing,
  // the midpoint of the extreme concentrations can fall in a sparse gap and
  // send every internal transition start into the same power-tail basin.
  const double middle =
      0.5 * (logX[first + (n - first - 1) / 2] + logX[first + (n - first) / 2]);
  const double centers[] = {0.5 * (logX[first] + logX[second]), middle,
                            0.5 * (logX[penultimate] + logX[n - 1])};
  double bestCost = std::numeric_limits<double>::infinity();
  Coefficients best = {};
  bool solved = false;
  bool unresolvedConcentration = false;
  // The two equivalent wire coordinates have different local numerical basins.
  // Search both, then evaluate every candidate in the requested wire format.
  // This retains finite solutions found by the other parameterization without
  // changing the public formula, observation weights, or coefficient order.
  for (int coordinates = 0; coordinates < 2; ++coordinates) {
    const StoredSigmoid4Residual function = {profile, logCenter,
                                             coordinates == 0 ? mmf : !mmf};
    for (double slope : slopes) {
      for (double center : centers) {
        const double midpoint = center;
        double p[5] = {};
        function.initialize(midpoint, slope / logSpan, p);
        const QrLmResult result = least_squares_qr(function, p, n, 2);
        diagnostics.iterations += result.iterations;
        if (result.status == QrLmStatus::MaxIterations)
          diagnostics.status = FitStatus::IterationLimit;
        else if (result.status == QrLmStatus::NoProgress &&
                 diagnostics.status != FitStatus::IterationLimit)
          diagnostics.status = FitStatus::Stalled;
        if (result.status != QrLmStatus::Converged ||
            !std::isfinite(result.cost))
          continue;
        double q[5] = {}, midpointDerivative, slopeCrossDerivative;
        if (!function.decode(p, q, midpointDerivative, slopeCrossDerivative))
          continue;
        double asymptotes[2] = {}, profileResidual[Limits::max_points] = {};
        if (!profile.evaluate(q, profileResidual, nullptr, asymptotes))
          continue;
        bool stored = false;
        for (int storagePass = 0; storagePass < 2; ++storagePass) {
          if (storagePass != 0) {
            if (stored ||
                !function.preserve_response(q, profileResidual, asymptotes))
              break;
          }
          const double a = yCenter + yScale * asymptotes[0];
          const double d = yCenter + yScale * asymptotes[1];
          const double b = std::exp(q[1]);
          if (!(b > 0.0) || b > FLT_MAX || !std::isfinite(b))
            continue;
          const float storedSlope = static_cast<float>(b);
          if (!(storedSlope > 0.0f))
            continue;
          const double logC = logCenter + q[0];
          for (int mapping = 0; mapping < 2; ++mapping) {
            double scale;
            if (mapping == 0) {
              scale = std::exp(mmf ? b * logC : logC);
            } else {
              // The two equivalent wire parameterizations round differently.
              // A log(c) outside float range can still have a representable c^b;
              // round that alternate wire first, then map it back using its stored
              // exponent. Always validate the resulting actual model and SSE.
              const double alternate = std::exp(mmf ? logC : b * logC);
              if (!(alternate > 0.0) || alternate > FLT_MAX ||
                  !std::isfinite(alternate))
                continue;
              const float storedAlternate = static_cast<float>(alternate);
              if (!(storedAlternate > 0.0f))
                continue;
              scale = std::exp(
                  mmf ? double(storedSlope) * std::log(storedAlternate)
                      : std::log(storedAlternate) / double(storedSlope));
            }
            const double scalars[] = {a, mmf ? scale : b, mmf ? d : scale,
                                      mmf ? b : d};
            bool representable = true;
            for (int j = 0; j < 4; ++j)
              representable = representable && std::isfinite(scalars[j]) &&
                              std::fabs(scalars[j]) <= FLT_MAX;
            if (!representable)
              continue;
            Coefficients candidate = {};
            set_scalars(candidate, scalars, 4);
            if (!model.valid(candidate) ||
                !model.valid_on_domain(candidate, sampleDomain))
              continue;
            double storedCost = 0.0;
            bool preserved = true;
            for (std::size_t i = 0; i < n; ++i) {
              const double residual =
                  (model.forward(candidate, x[i]) - y[i]) / yScale;
              // A stored candidate must preserve the solved response to float
              // precision. Finite coefficients alone do not protect against large
              // asymptotes cancelling after their independent float rounding.
              const double tolerance =
                  64.0 * FLT_EPSILON *
                  std::max(1.0, std::fabs(profileResidual[i] + normalizedY[i]));
              preserved = preserved && std::isfinite(residual) &&
                          std::fabs(residual - profileResidual[i]) <= tolerance;
              storedCost += residual * residual;
            }
            bool usable = preserved && std::isfinite(storedCost);
            if (usable && storedCost < bestCost) {
              if (sigmoid4_resolves_concentration(model, candidate,
                                                  sampleDomain)) {
                bestCost = storedCost;
                best = candidate;
                solved = true;
              } else {
                unresolvedConcentration = true;
                usable = false;
              }
            }
            stored = stored || usable;
          }
        }
      }
    }
  }
  solved = consider_sigmoid4_step_boundaries(
               model, mmf, x, y, profile, logCenter, yCenter, yScale, best,
               bestCost, unresolvedConcentration) ||
           solved;
  if (!solved) {
    if (unresolvedConcentration)
      diagnostics.status = FitStatus::NonInvertible;
    return false;
  }
  // A same-quality standard-software path is preferred for numerical
  // compatibility. The robust search above establishes both a quality floor
  // and a usable fallback; a poor or unidentifiable original stationary point
  // never overrides it. This does not change either stored curve formula.
  Elisa4Fit compatibility;
  const Elisa4Result standard = compatibility.solve(x, y, n);
  diagnostics.iterations += standard.iterations;
  if (standard.status == 0) {
    const double a = standard.parameters[0], b = standard.parameters[1],
                 c = standard.parameters[2], d = standard.parameters[3];
    const double exponent = std::fabs(b) * std::log(c);
    const double scale = mmf ? std::exp(exponent) : c;
    const double scalars[] = {
        mmf && b < 0.0 ? d : a,
        mmf ? scale : b,
        mmf ? (b < 0.0 ? a : d) : c,
        mmf ? std::fabs(b) : d};
    bool representable = true;
    for (int j = 0; j < 4; ++j)
      representable = representable && std::isfinite(scalars[j]) &&
          std::fabs(scalars[j]) <= FLT_MAX;
    if (representable) {
      Coefficients candidate = {};
      set_scalars(candidate, scalars, 4);
      bool usable = model.valid(candidate) &&
          model.valid_on_domain(candidate, sampleDomain) &&
          sigmoid4_resolves_concentration(model, candidate, sampleDomain);
      double cost = 0.0, mean = 0.0, constantCost = 0.0;
      for (std::size_t i = 0; i < n; ++i)
        mean += normalizedY[i] / double(n);
      for (std::size_t i = 0; usable && i < n; ++i) {
        const double response = model.forward(candidate, x[i]);
        const double residual = (response - y[i]) / yScale;
        // A small SSE window alone can hide response shifts between equivalent
        // measurement units. Keep the compatible candidate within half of the
        // existing unit-invariance response tolerance of the robust curve.
        const double responseTolerance =
            5e-5 * std::max(std::fabs(y[i]), 1e-8 * yScale);
        usable = std::isfinite(residual) &&
            std::fabs(response - model.forward(best, x[i])) <= responseTolerance;
        cost += residual * residual;
        const double centered = normalizedY[i] - mean;
        constantCost += centered * centered;
      }
      // Compare the fitted curves inside sparse calibration gaps as well.
      // Uniform and logarithmic probes keep near-standard selection within
      // 1e-5 of the observed response span, independently of x/y units.
      for (int spacing = 0; usable && spacing < (sampleDomain.low > 0.0 ? 2 : 1);
           ++spacing) {
        for (int i = 0; usable && i <= 32; ++i) {
          const double fraction = double(i) / 32.0;
          const double probe = spacing == 0
              ? sampleDomain.low + fraction * (sampleDomain.high - sampleDomain.low)
              : std::exp(std::log(sampleDomain.low) + fraction *
                  (std::log(sampleDomain.high) - std::log(sampleDomain.low)));
          const double response = model.forward(candidate, probe);
          usable = std::isfinite(response) &&
              std::fabs(response - model.forward(best, probe)) <= 1e-5 * yScale;
        }
      }
      if (usable && std::isfinite(cost) && cost < constantCost &&
          cost <= bestCost * 1.001 + 1e-6 * constantCost)
        best = candidate;
    }
  }
  out = best;
  diagnostics.status = FitStatus::Success;
  return true;
}

} // namespace solvers
} // namespace calibfit

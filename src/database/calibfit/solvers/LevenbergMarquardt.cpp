#include "LevenbergMarquardt.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "../core/Limits.hpp"

namespace calibfit {
namespace solvers {

namespace {

constexpr int MaxParameters = 5;
constexpr int MaxSamples = int(Limits::max_points);

struct Problem {
  Curve curve;
  int m;
  const double *x;
  const double *y;
  int n;
};

double evaluate(const Problem &p, const double *parameters, double *residual) {
  double cost = 0.0;
  if (residual)
    std::fill(residual, residual + p.n, 0.0);
  for (int i = 0; i < p.n; ++i) {
    const double f = p.curve(parameters, p.m, p.x[i]);
    if (!std::isfinite(f))
      return std::numeric_limits<double>::infinity();
    const double r = p.y[i] - f;
    cost += r * r;
    if (residual)
      residual[i] = r;
  }
  return cost;
}

// Gaussian elimination with partial pivoting; overwrites matrix and rhs.
bool solve(double *matrix, double *rhs, int m, double *delta) {
  for (int k = 0; k < m; ++k) {
    int pivot = k;
    for (int row = k + 1; row < m; ++row)
      if (std::abs(matrix[row * m + k]) > std::abs(matrix[pivot * m + k]))
        pivot = row;
    if (!(std::abs(matrix[pivot * m + k]) > 1e-24) ||
        !std::isfinite(matrix[pivot * m + k]))
      return false;
    for (int col = k; col < m; ++col)
      std::swap(matrix[k * m + col], matrix[pivot * m + col]);
    std::swap(rhs[k], rhs[pivot]);
    const double inv = 1.0 / matrix[k * m + k];
    for (int row = k + 1; row < m; ++row) {
      const double factor = matrix[row * m + k] * inv;
      for (int col = k + 1; col < m; ++col)
        matrix[row * m + col] -= factor * matrix[k * m + col];
      rhs[row] -= factor * rhs[k];
    }
  }
  std::fill(delta, delta + m, 0.0);
  for (int k = m - 1; k >= 0; --k) {
    double v = rhs[k];
    for (int col = k + 1; col < m; ++col)
      v -= matrix[k * m + col] * delta[col];
    delta[k] = v / matrix[k * m + k];
    if (!std::isfinite(delta[k]))
      return false;
  }
  return true;
}

// Central differences, falling back to one side next to a singularity.
bool jacobian(const Problem &p, const double *current, const double *residual,
              double *jac) {
  double plus[MaxParameters], minus[MaxParameters];
  for (int j = 0; j < p.m; ++j) {
    const double step = 1e-6 * std::max(1.0, std::abs(current[j]));
    std::copy(current, current + p.m, plus);
    std::copy(current, current + p.m, minus);
    plus[j] += step;
    minus[j] -= step;
    for (int i = 0; i < p.n; ++i) {
      const double fPlus = p.curve(plus, p.m, p.x[i]);
      const double fMinus = p.curve(minus, p.m, p.x[i]);
      const double f0 = p.y[i] - residual[i];
      if (std::isfinite(fPlus) && std::isfinite(fMinus))
        jac[i * p.m + j] = (fPlus - fMinus) / (2 * step);
      else if (std::isfinite(fPlus))
        jac[i * p.m + j] = (fPlus - f0) / step;
      else if (std::isfinite(fMinus))
        jac[i * p.m + j] = (f0 - fMinus) / step;
      else
        return false;
    }
  }
  return true;
}

} // namespace

bool levenberg_marquardt(Curve curve, double *parameters, int count,
                         const double *x, const double *y, int n,
                         FitDiagnostics *diagnostics) {
  if (diagnostics)
    *diagnostics = FitDiagnostics();
  const auto finish = [diagnostics](FitStatus status) -> bool {
    if (diagnostics)
      diagnostics->status = status;
    return status == FitStatus::Success;
  };
  if (!curve || !parameters || !x || !y || count < 1 || n < count ||
      count > MaxParameters || n > MaxSamples)
    return finish(FitStatus::InvalidInput);
  for (int i = 0; i < n; ++i)
    if (!std::isfinite(x[i]) || !std::isfinite(y[i]))
      return finish(FitStatus::InvalidInput);

  const int m = count;
  const Problem problem = {curve, m, x, y, n};
  double current[MaxParameters], trial[MaxParameters], delta[MaxParameters];
  double residual[MaxSamples];
  std::copy(parameters, parameters + m, current);
  for (int i = 0; i < m; ++i)
    if (!std::isfinite(current[i]))
      return finish(FitStatus::InvalidInput);

  double cost = evaluate(problem, current, residual);
  if (!std::isfinite(cost))
    return finish(FitStatus::NumericalFailure);
  if (cost <= 1e-24)
    return finish(FitStatus::Success);
  double lambda = 1e-3;
  bool converged = false;
  FitStatus stopReason = FitStatus::IterationLimit;

  for (int iter = 0; iter < 200; ++iter) {
    if (diagnostics)
      diagnostics->iterations = unsigned(iter + 1);
    double jac[MaxSamples * MaxParameters];
    if (!jacobian(problem, current, residual, jac))
      return finish(FitStatus::NumericalFailure);

    double normal[MaxParameters * MaxParameters] = {0.0};
    double gradient[MaxParameters] = {0.0};
    for (int row = 0; row < n; ++row)
      for (int i = 0; i < m; ++i) {
        gradient[i] += jac[row * m + i] * residual[row];
        for (int j = 0; j < m; ++j)
          normal[i * m + j] += jac[row * m + i] * jac[row * m + j];
      }
    double gInfinity = 0.0, normP = 0.0;
    for (int i = 0; i < m; ++i) {
      gInfinity = std::max(gInfinity, std::abs(gradient[i]));
      normP = std::max(normP, std::abs(current[i]));
    }
    if (!std::isfinite(gInfinity))
      return finish(FitStatus::NumericalFailure);
    if (gInfinity <= 1e-10 * (1.0 + std::sqrt(cost))) {
      converged = true;
      break;
    }

    bool accepted = false;
    for (int tries = 0; tries < 20; ++tries) {
      double damped[MaxParameters * MaxParameters];
      double rhs[MaxParameters];
      std::copy(normal, normal + m * m, damped);
      std::copy(gradient, gradient + m, rhs);
      for (int i = 0; i < m; ++i)
        damped[i * m + i] += lambda * std::max(1.0, normal[i * m + i]);
      if (!solve(damped, rhs, m, delta))
        return finish(FitStatus::NumericalFailure);

      double stepNorm = 0.0;
      for (int i = 0; i < m; ++i) {
        trial[i] = current[i] + delta[i];
        stepNorm = std::max(stepNorm, std::abs(delta[i]));
      }
      const double trialCost = evaluate(problem, trial, nullptr);
      if (std::isfinite(trialCost) && trialCost < cost) {
        const double relativeGain = (cost - trialCost) / std::max(1.0, cost);
        std::copy(trial, trial + m, current);
        cost = evaluate(problem, current, residual);
        lambda = std::max(1e-12, lambda * 0.3);
        accepted = true;
        if (relativeGain < 1e-11 || stepNorm < 1e-9 * (1.0 + normP))
          converged = true;
        break;
      }
      lambda *= 10.0;
      if (lambda > 1e16)
        break;
    }
    if (converged)
      break;
    if (!accepted) {
      stopReason = FitStatus::Stalled;
      break;
    }
  }
  if (!std::isfinite(cost))
    return finish(FitStatus::NumericalFailure);
  if (!converged)
    return finish(stopReason);
  std::copy(current, current + m, parameters);
  return finish(FitStatus::Success);
}

} // namespace solvers
} // namespace calibfit

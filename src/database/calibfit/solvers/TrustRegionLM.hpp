#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

#include "../core/Limits.hpp"

namespace calibfit {
namespace solvers {

// Small, allocation-free trust-region Levenberg-Marquardt solver for 3
// parameters and at most Limits::max_points residuals. The damped least-squares
// subproblem is solved with column-pivoted Householder QR, never normal
// equations (J^T J).
enum class Lm3Status { Converged, Invalid, NoProgress, MaxIterations };

struct Lm3Result {
  Lm3Status status;
  double cost; // sum of squared residuals
  int iterations;
};

// QR of [J; sqrt(lambda)*diag(scale)], with column pivoting.
// Returns the step that minimizes ||J*step+r||^2 + lambda||D*step||^2.
inline bool solve_damped_qr3(const double jac[Limits::max_points][3],
                             const double residual[Limits::max_points],
                             std::size_t n, const double scale[3],
                             double lambda, double step[3]) {
  const int m = static_cast<int>(n) + 3;
  double a[Limits::max_points + 3][3] = {};
  double rhs[Limits::max_points + 3] = {};
  for (int i = 0; i < static_cast<int>(n); ++i) {
    rhs[i] = -residual[i];
    for (int j = 0; j < 3; ++j)
      a[i][j] = jac[i][j];
  }
  const double weight = std::sqrt(lambda);
  for (int j = 0; j < 3; ++j)
    a[static_cast<int>(n) + j][j] = weight * scale[j];

  int perm[3] = {0, 1, 2};
  for (int k = 0; k < 3; ++k) {
    // Choose the largest remaining column to avoid poor rank decisions.
    int best = k;
    double largest = -1.0;
    for (int j = k; j < 3; ++j) {
      double norm2 = 0.0;
      for (int i = k; i < m; ++i)
        norm2 += a[i][j] * a[i][j];
      if (norm2 > largest) {
        largest = norm2;
        best = j;
      }
    }
    if (!(largest > 1e-28) || !std::isfinite(largest))
      return false;
    if (best != k) {
      for (int i = 0; i < m; ++i)
        std::swap(a[i][k], a[i][best]);
      std::swap(perm[k], perm[best]);
    }

    double norm2 = 0.0;
    for (int i = k; i < m; ++i)
      norm2 += a[i][k] * a[i][k];
    const double alpha = -std::copysign(std::sqrt(norm2), a[k][k]);
    double v[Limits::max_points + 3] = {};
    v[k] = a[k][k] - alpha;
    for (int i = k + 1; i < m; ++i)
      v[i] = a[i][k];
    double v2 = 0.0;
    for (int i = k; i < m; ++i)
      v2 += v[i] * v[i];
    if (!(v2 > 0.0) || !std::isfinite(v2))
      return false;
    const double beta = 2.0 / v2;

    for (int j = k + 1; j < 3; ++j) {
      double projection = 0.0;
      for (int i = k; i < m; ++i)
        projection += v[i] * a[i][j];
      projection *= beta;
      for (int i = k; i < m; ++i)
        a[i][j] -= projection * v[i];
    }
    double projection = 0.0;
    for (int i = k; i < m; ++i)
      projection += v[i] * rhs[i];
    projection *= beta;
    for (int i = k; i < m; ++i)
      rhs[i] -= projection * v[i];

    a[k][k] = alpha;
    for (int i = k + 1; i < m; ++i)
      a[i][k] = 0.0;
  }

  double permutedStep[3] = {};
  for (int i = 2; i >= 0; --i) {
    double value = rhs[i];
    for (int j = i + 1; j < 3; ++j)
      value -= a[i][j] * permutedStep[j];
    if (!(std::fabs(a[i][i]) > 1e-14))
      return false;
    permutedStep[i] = value / a[i][i];
    if (!std::isfinite(permutedStep[i]))
      return false;
  }
  for (int i = 0; i < 3; ++i)
    step[perm[i]] = permutedStep[i];
  return true;
}

template <typename Evaluate>
Lm3Result levenberg_marquardt_qr3(Evaluate evaluate, double parameters[3],
                                  std::size_t n) {
  const Lm3Result invalid = {Lm3Status::Invalid, 0.0, 0};
  if (n < 3 || n > Limits::max_points || !parameters)
    return invalid;
  double residual[Limits::max_points] = {};
  double jac[Limits::max_points][3] = {};
  if (!evaluate(parameters, residual, jac))
    return invalid;

  const auto costOf = [n](const double r[Limits::max_points]) -> double {
    double total = 0.0;
    for (std::size_t i = 0; i < n; ++i)
      total += r[i] * r[i];
    return total;
  };

  double cost = costOf(residual);
  if (!std::isfinite(cost))
    return invalid;
  double lambda = 1e-3;
  for (int iteration = 0; iteration < 200; ++iteration) {
    if (cost < 1e-24)
      return {Lm3Status::Converged, cost, iteration};

    double gradient[3] = {}, scale[3] = {};
    for (int j = 0; j < 3; ++j) {
      double norm2 = 0.0;
      for (std::size_t i = 0; i < n; ++i) {
        gradient[j] += jac[i][j] * residual[i];
        norm2 += jac[i][j] * jac[i][j];
      }
      scale[j] = std::max(1e-6, std::sqrt(norm2));
    }
    double maxScaledGradient = 0.0;
    for (int j = 0; j < 3; ++j)
      maxScaledGradient =
          std::max(maxScaledGradient, std::fabs(gradient[j]) / scale[j]);
    if (maxScaledGradient <= 1e-10 * (1.0 + std::sqrt(cost)))
      return {Lm3Status::Converged, cost, iteration};

    bool accepted = false;
    for (int trial = 0; trial < 24; ++trial) {
      double step[3] = {};
      if (!solve_damped_qr3(jac, residual, n, scale, lambda, step))
        return {Lm3Status::Invalid, cost, iteration};
      double candidate[3];
      double stepNorm = 0.0, parameterNorm = 0.0;
      for (int j = 0; j < 3; ++j) {
        candidate[j] = parameters[j] + step[j];
        stepNorm = std::max(stepNorm, std::fabs(step[j]));
        parameterNorm = std::max(parameterNorm, std::fabs(parameters[j]));
      }

      double trialResidual[Limits::max_points] = {};
      const bool valid = evaluate(candidate, trialResidual, nullptr);
      const double newCost = valid ? costOf(trialResidual)
                                   : std::numeric_limits<double>::infinity();
      double predicted = 0.0;
      for (int j = 0; j < 3; ++j)
        predicted -= gradient[j] * step[j];
      double linearResidual = 0.0;
      for (std::size_t i = 0; i < n; ++i) {
        double delta = 0.0;
        for (int j = 0; j < 3; ++j)
          delta += jac[i][j] * step[j];
        linearResidual += delta * delta;
      }
      predicted = 2.0 * predicted - linearResidual;
      const double actual = cost - newCost;
      const double ratio =
          predicted > 0.0 && std::isfinite(newCost) ? actual / predicted : -1.0;
      if (ratio > 1e-4 && actual > 0.0) {
        for (int j = 0; j < 3; ++j)
          parameters[j] = candidate[j];
        const double priorCost = cost;
        cost = newCost;
        if (ratio > 0.75)
          lambda = std::max(1e-14, lambda * 0.3);
        else if (ratio < 0.25)
          lambda = std::min(1e14, lambda * 4.0);
        accepted = true;
        if (!evaluate(parameters, residual, jac))
          return {Lm3Status::Invalid, cost, iteration + 1};
        if (stepNorm <= 1e-10 * (1.0 + parameterNorm) ||
            (actual <= 1e-12 * (1.0 + priorCost) &&
             predicted <= 1e-12 * (1.0 + priorCost)))
          return {Lm3Status::Converged, cost, iteration + 1};
        break;
      }
      lambda *= ratio < 0.25 ? 4.0 : 2.0;
      if (lambda > 1e14)
        break;
    }
    if (!accepted)
      return {Lm3Status::NoProgress, cost, iteration + 1};
  }
  return {Lm3Status::MaxIterations, cost, 200};
}

} // namespace solvers
} // namespace calibfit

#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

#include "../core/Limits.hpp"

namespace calibfit {
namespace solvers {

// Bounded-size, allocation-free nonlinear least squares for 3..5 transformed
// parameters. The caller supplies residuals AND their analytic Jacobian.
// Unlike normal equations, the LM subproblem uses a column-pivoted QR on
// [J*D^-1; sqrt(lambda)*I], with D scaling each Jacobian column.
// The residual/Jacobian callback returns false for an illegal trial instead
// of clipping parameters and invalidating the derivative.
enum class QrLmStatus { Converged, Invalid, NoProgress, MaxIterations };
struct QrLmResult {
  QrLmStatus status;
  double cost;
  unsigned iterations;
};

inline bool damped_qr_step(const double jac[Limits::max_points][5],
                           const double residual[Limits::max_points],
                           std::size_t n, int m, const double scale[5],
                           double lambda, double step[5]) {
  double a[Limits::max_points + 5][5] = {};
  double rhs[Limits::max_points + 5] = {};
  const int rows = int(n) + m;
  const double damping = std::sqrt(lambda);
  for (int i = 0; i < int(n); ++i) {
    rhs[i] = -residual[i];
    for (int j = 0; j < m; ++j)
      a[i][j] = jac[i][j] / scale[j];
  }
  for (int j = 0; j < m; ++j)
    a[int(n) + j][j] = damping;

  int perm[5] = {0, 1, 2, 3, 4};
  for (int k = 0; k < m; ++k) {
    int best = k;
    double largest = -1.0;
    for (int j = k; j < m; ++j) {
      double norm = 0.0;
      for (int i = k; i < rows; ++i)
        norm += a[i][j] * a[i][j];
      if (norm > largest) {
        largest = norm;
        best = j;
      }
    }
    if (!(largest > 1e-28) || !std::isfinite(largest))
      return false;
    if (best != k) {
      for (int i = 0; i < rows; ++i)
        std::swap(a[i][k], a[i][best]);
      std::swap(perm[k], perm[best]);
    }
    const double alpha = -std::copysign(std::sqrt(largest), a[k][k]);
    double v[Limits::max_points + 5] = {};
    v[k] = a[k][k] - alpha;
    for (int i = k + 1; i < rows; ++i)
      v[i] = a[i][k];
    double v2 = 0.0;
    for (int i = k; i < rows; ++i)
      v2 += v[i] * v[i];
    if (!(v2 > 0.0) || !std::isfinite(v2))
      return false;
    const double beta = 2.0 / v2;
    for (int j = k + 1; j < m; ++j) {
      double proj = 0.0;
      for (int i = k; i < rows; ++i)
        proj += v[i] * a[i][j];
      proj *= beta;
      for (int i = k; i < rows; ++i)
        a[i][j] -= proj * v[i];
    }
    double proj = 0.0;
    for (int i = k; i < rows; ++i)
      proj += v[i] * rhs[i];
    proj *= beta;
    for (int i = k; i < rows; ++i)
      rhs[i] -= proj * v[i];
    a[k][k] = alpha;
    for (int i = k + 1; i < rows; ++i)
      a[i][k] = 0.0;
  }

  double z[5] = {};
  for (int k = m - 1; k >= 0; --k) {
    double value = rhs[k];
    for (int j = k + 1; j < m; ++j)
      value -= a[k][j] * z[j];
    if (!(std::fabs(a[k][k]) > 1e-14))
      return false;
    z[k] = value / a[k][k];
    if (!std::isfinite(z[k]))
      return false;
  }
  for (int j = 0; j < m; ++j)
    step[perm[j]] = z[j] / scale[perm[j]];
  return true;
}

template <typename Evaluate>
inline QrLmResult least_squares_qr(Evaluate evaluate, double p[5],
                                    std::size_t n, int m,
                                    unsigned maxIterations = 200) {
  if (!p || n < std::size_t(m) || n > Limits::max_points || m < 3 || m > 5)
    return {QrLmStatus::Invalid, 0.0, 0};
  double residual[Limits::max_points] = {};
  double jac[Limits::max_points][5] = {};
  if (!evaluate(p, residual, jac))
    return {QrLmStatus::Invalid, 0.0, 0};
  const auto sumsq = [n](const double *r) {
    double total = 0.0;
    for (std::size_t i = 0; i < n; ++i)
      total += r[i] * r[i];
    return total;
  };
  double cost = sumsq(residual);
  if (!std::isfinite(cost))
    return {QrLmStatus::Invalid, cost, 0};
  double lambda = 1e-3;
  for (unsigned iteration = 0; iteration < maxIterations; ++iteration) {
    if (cost <= 1e-24)
      return {QrLmStatus::Converged, cost, iteration};
    double scale[5] = {}, gradient[5] = {};
    double maxScaledGradient = 0.0;
    for (int j = 0; j < m; ++j) {
      double norm2 = 0.0;
      for (std::size_t i = 0; i < n; ++i) {
        norm2 += jac[i][j] * jac[i][j];
        gradient[j] += jac[i][j] * residual[i];
      }
      scale[j] = std::max(1e-8, std::sqrt(norm2));
      maxScaledGradient =
          std::max(maxScaledGradient, std::abs(gradient[j]) / scale[j]);
    }
    if (!std::isfinite(maxScaledGradient))
      return {QrLmStatus::Invalid, cost, iteration};
    if (maxScaledGradient <= 1e-10 * (1.0 + std::sqrt(cost)))
      return {QrLmStatus::Converged, cost, iteration};

    bool accepted = false;
    for (int trial = 0; trial < 24; ++trial) {
      double delta[5] = {};
      if (!damped_qr_step(jac, residual, n, m, scale, lambda, delta))
        return {QrLmStatus::Invalid, cost, iteration + 1};
      double candidate[5] = {};
      double stepNorm = 0.0, paramNorm = 0.0;
      for (int j = 0; j < m; ++j) {
        candidate[j] = p[j] + delta[j];
        stepNorm = std::max(stepNorm, std::abs(delta[j]));
        paramNorm = std::max(paramNorm, std::abs(p[j]));
      }
      double newResidual[Limits::max_points] = {};
      const bool usable = evaluate(candidate, newResidual, nullptr);
      const double newCost = usable ? sumsq(newResidual)
                                    : std::numeric_limits<double>::infinity();
      double predicted = 0.0, linearSquared = 0.0;
      for (int j = 0; j < m; ++j)
        predicted -= 2.0 * gradient[j] * delta[j];
      for (std::size_t i = 0; i < n; ++i) {
        double d = 0.0;
        for (int j = 0; j < m; ++j)
          d += jac[i][j] * delta[j];
        linearSquared += d * d;
      }
      predicted -= linearSquared;
      const double actual = cost - newCost;
      const double ratio = (predicted > 0.0 && std::isfinite(newCost))
                               ? actual / predicted
                               : -1.0;
      if (ratio > 1e-4 && actual > 0.0) {
        for (int j = 0; j < m; ++j)
          p[j] = candidate[j];
        const double previous = cost;
        cost = newCost;
        accepted = true;
        if (ratio > 0.75)
          lambda = std::max(1e-14, lambda * 0.3);
        else if (ratio < 0.25)
          lambda = std::min(1e14, lambda * 4.0);
        if (!evaluate(p, residual, jac))
          return {QrLmStatus::Invalid, cost, iteration + 1};
        if (stepNorm < 1e-11 * (1.0 + paramNorm) ||
            (actual < 1e-13 * (1.0 + previous) &&
             predicted < 1e-13 * (1.0 + previous)))
          return {QrLmStatus::Converged, cost, iteration + 1};
        break;
      }
      lambda = std::min(1e15, lambda * (ratio < 0.25 ? 4.0 : 2.0));
      if (lambda >= 1e15)
        break;
    }
    if (!accepted)
      return {QrLmStatus::NoProgress, cost, iteration + 1};
  }
  return {QrLmStatus::MaxIterations, cost, maxIterations};
}

} // namespace solvers
} // namespace calibfit

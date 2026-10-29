#pragma once
// Fixed-capacity arithmetic equivalent of the legacy 4/5-parameter LM solver.
// At most five parameters and 16 calibration points; no dynamic allocation.
// Larger legacy callers remain on Scale.cpp's existing vector-based fallback.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <limits>
#include <utility>
namespace calibfit { namespace bounded {

template <std::size_t Capacity> class FixedBuffer {
public:
  FixedBuffer()=default;
  FixedBuffer(std::size_t count,double value) { assign(count,value); }
  FixedBuffer(const double* first,const double* last) {
    const auto count=std::size_t(last-first);
    if(count>Capacity) std::abort();
    count_=count;
    for(std::size_t i=0;i<count_;++i) data_[i]=first[i];
  }
  void assign(std::size_t count,double value) {
    if(count>Capacity) std::abort();
    count_=count;
    for(std::size_t i=0;i<count_;++i) data_[i]=value;
  }
  double& operator[](std::size_t i) { return data_[i]; }
  const double& operator[](std::size_t i) const { return data_[i]; }
  double* data() { return data_.data(); }
  double* begin() { return data_.data(); }
  double* end() { return data_.data()+count_; }
  const double* begin() const { return data_.data(); }
  const double* end() const { return data_.data()+count_; }
  void swap(FixedBuffer& other) {
    data_.swap(other.data_);
    std::swap(count_,other.count_);
  }
private:
  std::array<double,Capacity> data_{};
  std::size_t count_=0;
};

inline bool nlinfit(double (*fun)(double *a, int m, double x), double *a, int m,
             double *x, double *y, int n) {
  if (!fun || !a || !x || !y || m < 1 || n < m || m > 5 || n > 16)
    return false;
  for (int i = 0; i < n; ++i)
    if (!std::isfinite(x[i]) || !std::isfinite(y[i])) return false;

  FixedBuffer<5> current(a, a + m);
  for (double v : current) if (!std::isfinite(v)) return false;

  auto evaluate = [&](FixedBuffer<5> &params,
                      FixedBuffer<16> *residual) -> double {
    double cost = 0.0;
    if (residual) residual->assign(n, 0.0);
    for (int i = 0; i < n; ++i) {
      const double f = fun(params.data(), m, x[i]);
      if (!std::isfinite(f)) return std::numeric_limits<double>::infinity();
      const double r = y[i] - f;
      cost += r * r;
      if (residual) (*residual)[i] = r;
    }
    return cost;
  };

  auto solve = [&](FixedBuffer<25> matrix,
                   FixedBuffer<5> rhs,
                   FixedBuffer<5> &delta) -> bool {
    for (int k = 0; k < m; ++k) {
      int pivot = k;
      for (int row = k + 1; row < m; ++row)
        if (std::abs(matrix[row*m+k]) >
            std::abs(matrix[pivot*m+k])) pivot = row;
      if (!(std::abs(matrix[pivot*m+k]) > 1e-24) ||
          !std::isfinite(matrix[pivot*m+k])) return false;
      for (int col = k; col < m; ++col)
        std::swap(matrix[k*m+col], matrix[pivot*m+col]);
      std::swap(rhs[k], rhs[pivot]);
      const double inv = 1.0 / matrix[k*m+k];
      for (int row = k + 1; row < m; ++row) {
        const double factor = matrix[row*m+k]*inv;
        for (int col = k + 1; col < m; ++col)
          matrix[row*m+col] -= factor*matrix[k*m+col];
        rhs[row] -= factor*rhs[k];
      }
    }
    delta.assign(m, 0.0);
    for (int k = m-1; k >= 0; --k) {
      double v = rhs[k];
      for (int col = k+1; col < m; ++col) v -= matrix[k*m+col]*delta[col];
      delta[k] = v / matrix[k*m+k];
      if (!std::isfinite(delta[k])) return false;
    }
    return true;
  };

  FixedBuffer<16> residual;
  FixedBuffer<5> trial = current, delta;
  double cost = evaluate(current, &residual);
  if (!std::isfinite(cost)) return false;
  if (cost <= 1e-24) return true;
  double lambda = 1e-3;
  bool converged = false;

  for (int iter = 0; iter < 200; ++iter) {
    FixedBuffer<80> jac(n*m, 0.0);
    for (int j = 0; j < m; ++j) {
      const double step = 1e-6 * std::max(1.0, std::abs(current[j]));
      auto plus = current, minus = current;
      plus[j] += step;
      minus[j] -= step;
      for (int i = 0; i < n; ++i) {
        const double fPlus = fun(plus.data(), m, x[i]);
        const double fMinus = fun(minus.data(), m, x[i]);
        const double f0 = y[i] - residual[i];
        if (std::isfinite(fPlus) && std::isfinite(fMinus))
          jac[i*m+j] = (fPlus-fMinus)/(2*step);
        else if (std::isfinite(fPlus))
          jac[i*m+j] = (fPlus-f0)/step;
        else if (std::isfinite(fMinus))
          jac[i*m+j] = (f0-fMinus)/step;
        else return false;
      }
    }
    FixedBuffer<25> normal(m*m, 0.0);
    FixedBuffer<5> gradient(m, 0.0);
    for (int row = 0; row < n; ++row)
      for (int i = 0; i < m; ++i) {
        gradient[i] += jac[row*m+i]*residual[row];
        for (int j = 0; j < m; ++j)
          normal[i*m+j] += jac[row*m+i]*jac[row*m+j];
      }
    double gInfinity = 0.0, normP = 0.0;
    for (int i = 0; i < m; ++i) {
      gInfinity = std::max(gInfinity, std::abs(gradient[i]));
      normP = std::max(normP, std::abs(current[i]));
    }
    if (!std::isfinite(gInfinity)) return false;
    if (gInfinity <= 1e-10*(1.0 + std::sqrt(cost))) {
      converged = true;
      break;
    }

    bool accepted = false;
    for (int tries = 0; tries < 20; ++tries) {
      auto damped = normal;
      for (int i = 0; i < m; ++i)
        damped[i*m+i] += lambda*std::max(1.0, normal[i*m+i]);
      if (!solve(damped, gradient, delta)) return false;
      trial = current;
      double stepNorm = 0.0;
      for (int i = 0; i < m; ++i) {
        trial[i] += delta[i];
        stepNorm = std::max(stepNorm, std::abs(delta[i]));
      }
      const double trialCost = evaluate(trial, nullptr);
      if (std::isfinite(trialCost) && trialCost < cost) {
        const double relativeGain = (cost-trialCost) / std::max(1.0, cost);
        current.swap(trial);
        cost = evaluate(current, &residual);
        lambda = std::max(1e-12, lambda * 0.3);
        accepted = true;
        if (relativeGain < 1e-11 ||
            stepNorm < 1e-9*(1.0+normP)) converged = true;
        break;
      }
      lambda *= 10.0;
      if (lambda > 1e16) break;
    }
    if (converged) break;
    if (!accepted) break;
  }
  if (!converged || !std::isfinite(cost)) return false;
  for (int i = 0; i < m; ++i) a[i] = current[i];
  return true;
}


} } // namespace calibfit::bounded

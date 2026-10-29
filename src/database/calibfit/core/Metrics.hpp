#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

namespace calibfit {
namespace core {

struct FitMetrics {
  double r2 = std::numeric_limits<double>::quiet_NaN();
  double rmse = std::numeric_limits<double>::quiet_NaN();
  double mae = std::numeric_limits<double>::quiet_NaN();
  double sse = std::numeric_limits<double>::quiet_NaN();
  double sst = std::numeric_limits<double>::quiet_NaN();
  std::size_t count = 0;
};

// Pure numeric evaluation. Bad points are excluded here only for compatibility
// with the existing deviation-R display. Fitting never silently drops points.
template <class Forward>
inline bool evaluate_metrics(const double* x, const double* y, std::size_t n,
                             Forward forward, FitMetrics& out) {
  if (!x || !y || n < 2) return false;
  double sum = 0.;
  std::size_t count = 0;
  for (std::size_t i=0;i<n;++i) {
    if (!std::isfinite(x[i]) || !std::isfinite(y[i])) continue;
    const double prediction = forward(x[i]);
    if (!std::isfinite(prediction)) continue;
    sum += y[i];
    ++count;
  }
  if (count < 2 || !std::isfinite(sum)) return false;
  const double mean = sum/double(count);
  double sse=0., sst=0., mae=0.;
  for (std::size_t i=0;i<n;++i) {
    if (!std::isfinite(x[i]) || !std::isfinite(y[i])) continue;
    const double prediction = forward(x[i]);
    if (!std::isfinite(prediction)) continue;
    const double residual=y[i]-prediction;
    const double delta=y[i]-mean;
    sse += residual*residual;
    sst += delta*delta;
    mae += std::abs(residual);
  }
  if (!(sst>0.) || !std::isfinite(sse) || !std::isfinite(sst)) return false;
  const double r2=1.-sse/sst;
  if (!std::isfinite(r2)) return false;
  out.r2=r2; // Preserve negative R^2 for proper diagnostics.
  out.rmse=std::sqrt(sse/double(count));
  out.mae=mae/double(count);
  out.sse=sse;
  out.sst=sst;
  out.count=count;
  return true;
}

template <class Forward>
inline bool deviation_r(const double* x, const double* y, std::size_t n,
                        Forward forward, double& out) {
  FitMetrics m{};
  if (!evaluate_metrics(x,y,n,forward,m)) return false;
  // Match pre-refactor display semantics, including the 0..1 clamp.
  out=std::sqrt(std::max(0., std::min(1., m.r2)));
  return std::isfinite(out);
}
} // namespace core
} // namespace calibfit

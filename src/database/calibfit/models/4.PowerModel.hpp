// ==== PowerModel.hpp ====
#pragma once
#include "../iface/ModelCRTP.hpp"
#include "../legacy/Scale.h"
#include "../core/ModelParameters.hpp"
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>

namespace calibfit {

// 4. 幂函数拟合  y = a * x^b
class PowerModel final
    : public ModelCRTP<PowerModel, calibfit::FittingAlgo::Power,
                       core::ParamsPower> {
public:
  size_t min_points() const override { return 2; }
  size_t max_points() const override { return Limits::max_points; }

  bool do_fit(const double *x, const double *y, size_t n) {
    if (!x || !y || n < 2 || n > Limits::max_points)
      return false;

    std::array<double, Limits::max_points> U{}; // ln(x)
    std::array<double, Limits::max_points> V{}; // ln(y)
    size_t m = 0;

    double xmin = DBL_MAX, xmax = -DBL_MAX;

    // The log-log transformation requires every calibrator to be positive.
    // Previously invalid rows were silently omitted from the regression.
    for (size_t i = 0; i < n; ++i) {
      const double xi = x[i], yi = y[i];
      if (!(xi > 0.0 && yi > 0.0)) return false;
      U[m] = std::log(xi);
      V[m] = std::log(yi);
      ++m;
    }
    if (m < 2)
      return false;

    // 线性拟合：V = k*U + b0
    double ab[2] = {0.0, 0.0}; // ab[0]=k(→b), ab[1]=b0(→ln a)
    if (!linefit(ab, U.data(), V.data(), static_cast<int>(m)))
      return false;

    const double b = ab[0];
    const double a = std::exp(ab[1]);
    if (!(std::isfinite(a) && std::isfinite(b)) || a <= 0.0 ||
        std::fabs(b) < 1e-14)
      return false;

    auto &p = params();
    CF_PB_SET(p, a, static_cast<float>(a));
    CF_PB_SET(p, b, static_cast<float>(b));

    return true;
  }

  // 正算：y = a * x^b
  double eval_forward(double x) const {
    const auto &p = params();
    if (x <= 0.0) {
      if (static_cast<double>(CF_PB_GET(p, b)) > 0.0)
        return 0.0;
      return std::numeric_limits<double>::quiet_NaN();
    }
    return static_cast<double>(CF_PB_GET(p, a)) *
           std::pow(x, static_cast<double>(CF_PB_GET(p, b)));
  }

  // 反算：x = (y/a)^(1/b)
  double eval_inverse(double y) const {
    const auto &p = params();
    const double a = static_cast<double>(CF_PB_GET(p, a));
    const double b = static_cast<double>(CF_PB_GET(p, b));
    if (y <= 0.0 || a <= 0.0 || std::fabs(b) < 1e-18)
      return std::numeric_limits<double>::quiet_NaN();

    const double ratio = y / a;
    if (ratio <= 0.0 || !std::isfinite(ratio))
      return std::numeric_limits<double>::quiet_NaN();

    double x = std::pow(ratio, 1.0 / b);
    if (!std::isfinite(x))
      return std::numeric_limits<double>::quiet_NaN();

    // 按旧版做法，夹取到拟合的线性域
    const double lo = domain_low(), hi = domain_high();
    if (std::isfinite(lo) && std::isfinite(hi)) {
      if (x < lo)
        x = lo;
      if (x > hi)
        x = hi;
    }
    return x;
  }

  bool format_params(char *out, size_t cap) const {
    char *ptr = out;
    std::size_t remain = cap;
    const auto &p = params();

    if (!detail::append_format(ptr, remain, "Power [%.6g ~ %.6g]",
                               domain_low(), domain_high()))
      return false;
    if (!detail::append_format(ptr, remain, "\na=%.6g",
                               double(CF_PB_GET(p, a))))
      return false;
    if (!detail::append_format(ptr, remain, "\nb=%.6g",
                               double(CF_PB_GET(p, b))))
      return false;
    return true;
  }
};

} // namespace calibfit

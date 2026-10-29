// ==== Exp5PModel.hpp ====
#pragma once
#include "../iface/ModelCRTP.hpp"
#include "../legacy/Scale.h"
#include "../core/ModelParameters.hpp"
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>

namespace calibfit {

// 9. 指数5参数  y = e + a · exp( b·ln x + c·(ln x)^2 + d·(ln x)^3 )
class Exp5PModel final
    : public ModelCRTP<Exp5PModel, calibfit::FittingAlgo::Exp5P,
                       core::ParamsExp5P> {
public:
  size_t min_points() const override { return 5; }
  size_t max_points() const override { return Limits::max_points; }

  // 拟合：直接使用现有的 GetReferParasVal_Exponential5p
  bool do_fit(const double *x, const double *y, size_t n) {
    if (!x || !y || n < 5 || n > Limits::max_points)
      return false;

    // The legacy fitter uses the first concentration as its baseline.
    // Sort explicitly to make results independent of the table row order.
    std::array<std::pair<double,double>, Limits::max_points> sorted{};
    for (size_t i=0;i<n;++i) {
      if (!std::isfinite(x[i]) || !std::isfinite(y[i])) return false;
      sorted[i]={x[i],y[i]};
    }
    std::sort(sorted.begin(),sorted.begin()+n);
    std::array<double,Limits::max_points> X{},Y{};
    for (size_t i=0;i<n;++i) {
      X[i]=sorted[i].first;Y[i]=sorted[i].second;
      if (i && (X[i]<=X[i-1] || !(X[i]>0))) return false;
    }

    // Legacy five-parameter family: baseline plus cubic in ln(x).
    // This is not an unconstrained five-parameter nonlinear regression.
    std::array<double, 5> abcde{{0.0, 0.0, 0.0, 0.0, 0.0}};
    if (!GetReferParasVal_Exponential5p(
            abcde.data(), 4, X.data(), Y.data(), static_cast<int>(n))) {
      return false;
    }

    for (double v : abcde) {
      if (!std::isfinite(v))
        return false;
    }

    auto &p = params();
    CF_PB_SET(p, a, static_cast<float>(abcde[0]));
    CF_PB_SET(p, b, static_cast<float>(abcde[1]));
    CF_PB_SET(p, c, static_cast<float>(abcde[2]));
    CF_PB_SET(p, d, static_cast<float>(abcde[3]));
    CF_PB_SET(p, e, static_cast<float>(abcde[4]));

    return true;
  }

  // 正算： y = e + a · exp( b·ln x + c·(ln x)^2 + d·(ln x)^3 )
  double eval_forward(double x) const {
    const auto &p = params();
    const double a = static_cast<double>(CF_PB_GET(p, a));
    const double b = static_cast<double>(CF_PB_GET(p, b));
    const double c = static_cast<double>(CF_PB_GET(p, c));
    const double d = static_cast<double>(CF_PB_GET(p, d));
    const double e = static_cast<double>(CF_PB_GET(p, e));

    if (!(std::isfinite(a) && std::isfinite(b) && std::isfinite(c) &&
          std::isfinite(d) && std::isfinite(e))) {
      return std::numeric_limits<double>::quiet_NaN();
    }
    // This legacy calibration family explicitly uses the blank at x=0
    // as the fixed baseline e and excludes it from the log polynomial.
    if (x == 0.0) return e;
    if (!(x > 0.0))
      return std::numeric_limits<double>::quiet_NaN();

    const double L = std::log(x);
    const double ex = std::exp(b * L + c * L * L + d * L * L * L);
    return e + a * ex;
  }

  // 反算：调用现有的 calcons_exp5p_WithLinit（带区间初始化）
  double eval_inverse(double y) const {
    const auto &p = params();
    double par[5] = {static_cast<double>(CF_PB_GET(p, a)),
                     static_cast<double>(CF_PB_GET(p, b)),
                     static_cast<double>(CF_PB_GET(p, c)),
                     static_cast<double>(CF_PB_GET(p, d)),
                     static_cast<double>(CF_PB_GET(p, e))};
    for (double v : par) {
      if (!std::isfinite(v))
        return std::numeric_limits<double>::quiet_NaN();
    }

    double x = 0.0;
    calcons_exp5p_WithLinit(par, &x, y, domain_low(), domain_high());
    return x;
  }

  bool format_params(char *out, size_t cap) const {
    char *ptr = out;
    std::size_t remain = cap;
    const auto &p = params();

    if (!detail::append_format(ptr, remain, "Exp5P [%.6g ~ %.6g]",
                               domain_low(), domain_high()))
      return false;
    if (!detail::append_format(ptr, remain, "\na=%.6g",
                               double(CF_PB_GET(p, a))))
      return false;
    if (!detail::append_format(ptr, remain, "\nb=%.6g",
                               double(CF_PB_GET(p, b))))
      return false;
    if (!detail::append_format(ptr, remain, "\nc=%.6g",
                               double(CF_PB_GET(p, c))))
      return false;
    if (!detail::append_format(ptr, remain, "\nd=%.6g",
                               double(CF_PB_GET(p, d))))
      return false;
    if (!detail::append_format(ptr, remain, "\ne=%.6g",
                               double(CF_PB_GET(p, e))))
      return false;
    return true;
  }
};

} // namespace calibfit

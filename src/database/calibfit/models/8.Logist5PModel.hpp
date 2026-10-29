// ==== Logist5PModel.hpp ====
#pragma once
#include "../iface/ModelCRTP.hpp"
#include "../core/ModelParameters.hpp"
#include "../legacy/Scale.h" // 声明: bool mainlinefit5p(...); void calcons_log5p_WithLinit(...); double log5p(...);
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>

namespace calibfit {

// 8. 逻辑斯蒂5参数 y = R + K / ( 1 + exp( -(A + B*ln(x) + C*x) ) )
class Logist5PModel final
    : public ModelCRTP<Logist5PModel, calibfit::FittingAlgo::Logist5P,
                       core::ParamsLogist5P> {
public:
  size_t min_points() const override { return 5; }
  size_t max_points() const override { return Limits::max_points; }

  bool do_fit(const double *x, const double *y, size_t n) {
    if (!x || !y || n < 5 || n > Limits::max_points)
      return false;

    double xmin = DBL_MAX, xmax = -DBL_MAX;
    for (size_t i = 0; i < n; ++i) {
      xmin = std::min(xmin, x[i]);
      xmax = std::max(xmax, x[i]);
    }

    // 旧函数的参数顺序：K A B C R
    std::array<double, 5> KABCR{{0.0, 0.0, 0.0, 0.0, 0.0}};
    if (!mainlinefit5p(KABCR.data(), (double *)x, (double *)y,
                       static_cast<int>(n)))
      return false;

    // 基本检查
    for (double v : KABCR) {
      if (!std::isfinite(v))
        return false;
    }

    auto &p = params();
    CF_PB_SET(p, k, static_cast<float>(KABCR[0]));
    CF_PB_SET(p, a, static_cast<float>(KABCR[1]));
    CF_PB_SET(p, b, static_cast<float>(KABCR[2]));
    CF_PB_SET(p, c, static_cast<float>(KABCR[3]));
    CF_PB_SET(p, r, static_cast<float>(KABCR[4]));

    return true;
  }

  // 正算：y = R + K / (1 + exp( -(A + B ln x + C x) ))
  double eval_forward(double x) const {
    const auto &p = params();
    const double K = static_cast<double>(CF_PB_GET(p, k));
    const double A = static_cast<double>(CF_PB_GET(p, a));
    const double B = static_cast<double>(CF_PB_GET(p, b));
    const double C = static_cast<double>(CF_PB_GET(p, c));
    const double R = static_cast<double>(CF_PB_GET(p, r));

    if (!(std::isfinite(K) && std::isfinite(A) && std::isfinite(B) &&
          std::isfinite(C) && std::isfinite(R))) {
      return std::numeric_limits<double>::quiet_NaN();
    }

    // Legacy log5p() defines the blank (x=0) response as R.
    if (x == 0.0) return R;
    if (!(x > 0.0))
      return std::numeric_limits<double>::quiet_NaN();

    const double s = A + B * std::log(x) + C * x;
    const double e = std::exp(-s); // e = exp(-s)
    const double y = R + K / (1.0 + e);
    return y;
  }

  // 反算：调用现有的 calcons_log5p_WithLinit
  double eval_inverse(double y) const {
    const auto &p = params();
    std::array<double, 5> KABCR{
        {static_cast<double>(CF_PB_GET(p, k)),
         static_cast<double>(CF_PB_GET(p, a)),
         static_cast<double>(CF_PB_GET(p, b)),
         static_cast<double>(CF_PB_GET(p, c)),
         static_cast<double>(CF_PB_GET(p, r))}};

    for (double v : KABCR) {
      if (!std::isfinite(v))
        return std::numeric_limits<double>::quiet_NaN();
    }

    double x = 0.0;
    calcons_log5p_WithLinit(KABCR.data(), &x, y, domain_low(), domain_high());
    return x; // 旧函数内部已做区间/收敛处理
  }

  bool format_params(char *out, size_t cap) const {
    char *ptr = out;
    std::size_t remain = cap;
    const auto &p = params();

    if (!detail::append_format(ptr, remain, "Logistic5P [%.6g ~ %.6g]",
                               domain_low(), domain_high()))
      return false;
    if (!detail::append_format(ptr, remain, "\nk=%.6g",
                               double(CF_PB_GET(p, k))))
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
    if (!detail::append_format(ptr, remain, "\nr=%.6g",
                               double(CF_PB_GET(p, r))))
      return false;
    return true;
  }
};

} // namespace calibfit

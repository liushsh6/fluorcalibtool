// ==== Logist5PModel.hpp ====
#pragma once
#include "../iface/ModelCRTP.hpp"
#include "../iface/PbAdapters.hpp" // 需要 GenericPbAdapter；下方有别名 using Logist5PPbAdapter = ...
#include "../legacy/Scale.h" // 声明: bool mainlinefit5p(...); void calcons_log5p_WithLinit(...); double log5p(...);
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>

namespace calibfit {

// 若未在公共位置定义过，启用这一行别名：
using Logist5PPbAdapter = GenericPbAdapter<fluor::ParamsLogist5P>;

// 8. 逻辑斯蒂5参数
// y = R + K / ( 1 + exp( -(A + B*ln(x) + C*x) ) )
// 旧工程里参数内部顺序为 {K, A, B, C, R}（见你贴的 Logist5PModel.h），proto
// 则是 {k, a, b, c, r}。
class Logist5PModel final
    : public ModelCRTP<Logist5PModel, calibfit::FittingAlgo::Logist5P,
                       Logist5PPbAdapter> {
public:
  size_t min_points() const override { return 5; }
  size_t max_points() const override { return Limits::max_points; }

  // 直接用你现成的 mainlinefit5p 做拟合；不分配动态内存
  bool do_fit(const double *x, const double *y, size_t n) {
    if (!x || !y || n < 5 || n > Limits::max_points)
      return false;

    // 域记录（供兜底反算范围）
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

    // 写入 proto：ParamsLogist5P { k, a, b, c, r }
    auto &p = params();
    p.set_k(static_cast<float>(KABCR[0]));
    p.set_a(static_cast<float>(KABCR[1]));
    p.set_b(static_cast<float>(KABCR[2]));
    p.set_c(static_cast<float>(KABCR[3]));
    p.set_r(static_cast<float>(KABCR[4]));

    // if (xmin <= xmax)
    // set_linear_domain(xmin, xmax);
    return true;
  }

  // 正算：y = R + K / (1 + exp( -(A + B ln x + C x) ))
  double eval_forward(double x) const {
    const auto &p = params();
    const double K = static_cast<double>(p.k());
    const double A = static_cast<double>(p.a());
    const double B = static_cast<double>(p.b());
    const double C = static_cast<double>(p.c());
    const double R = static_cast<double>(p.r());

    if (!(std::isfinite(K) && std::isfinite(A) && std::isfinite(B) &&
          std::isfinite(C) && std::isfinite(R))) {
      return std::numeric_limits<double>::quiet_NaN();
    }

    // 需要 ln(x)：x>0
    if (!(x > 0.0))
      return std::numeric_limits<double>::quiet_NaN();

    const double s = A + B * std::log(x) + C * x;
    const double e = std::exp(-s); // e = exp(-s)
    const double y = R + K / (1.0 + e);
    return y;
    // 若你更想完全复用旧函数，可替换为：
    // std::array<double,5> kabcr{{K,A,B,C,R}};
    // return log5p(kabcr.data(), 5, x);
  }

  // 反算：调用你现有的 calcons_log5p_WithLinit（与旧工程一致）
  double eval_inverse(double y) const {
    const auto &p = params();
    std::array<double, 5> KABCR{
        {static_cast<double>(p.k()), static_cast<double>(p.a()),
         static_cast<double>(p.b()), static_cast<double>(p.c()),
         static_cast<double>(p.r())}};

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

    // Logistic 5-parameter fit
    if (!detail::append_format(
            ptr, remain,
            "Logistic5P: y = %.6g + (%.6g-%.6g)/(1+(x/%.6g)^%.6g)^%.6g",
            double(p.k()), double(p.a()), double(p.k()), double(p.c()),
            double(p.b()), double(p.r())))
      return false;

    // Parameters
    if (!detail::append_format(
            ptr, remain, "\nParams: k=%.6g, a=%.6g, b=%.6g, c=%.6g, r=%.6g",
            double(p.k()), double(p.a()), double(p.b()), double(p.c()),
            double(p.r())))
      return false;

    return detail::append_format(ptr, remain, "\nDomain: [%.6g, %.6g]",
                                 domain_low(), domain_high());
  }
};

} // namespace calibfit

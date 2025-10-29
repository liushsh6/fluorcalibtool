// ==== Exp5PModel.hpp ====
#pragma once
#include "../iface/ModelCRTP.hpp"
#include "../iface/PbAdapters.hpp" // 需要 GenericPbAdapter
#include "../legacy/Scale.h" // 声明: GetReferParasVal_Exponential5p / exp5p / calcons_exp5p_WithLinit
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>

namespace calibfit {

// 若全局尚未定义，启用这一行别名：
// using Exp5PPbAdapter = GenericPbAdapter<fluor::ParamsExp5P>;

class Exp5PModel final
    : public ModelCRTP<Exp5PModel, calibfit::FittingAlgo::Exp5P,
                       Exp5PPbAdapter> {
public:
  size_t min_points() const override { return 5; }
  size_t max_points() const override { return Limits::max_points; }

  // 拟合：直接使用你现成的 GetReferParasVal_Exponential5p（无需动态内存）
  // 旧公式： y = e + a · exp( b·ln x + c·(ln x)^2 + d·(ln x)^3 )
  bool do_fit(const double *x, const double *y, size_t n) {
    if (!x || !y || n < 5 || n > Limits::max_points)
      return false;

    // 记录 x 域
    double xmin = DBL_MAX, xmax = -DBL_MAX;
    for (size_t i = 0; i < n; ++i) {
      xmin = std::min(xmin, x[i]);
      xmax = std::max(xmax, x[i]);
    }

    // 拟合参数顺序（与旧实现一致）：a, b, c, d, e
    std::array<double, 5> abcde{{0.0, 0.0, 0.0, 0.0, 0.0}};
    // 第2个参数“4”为你旧接口中的模型标识/阶数参数（保持不改）
    if (!GetReferParasVal_Exponential5p(
            abcde.data(), 4,
            const_cast<double *>(x), // 旧接口是非const指针
            const_cast<double *>(y), static_cast<int>(n))) {
      return false;
    }

    // 基本数值检查
    for (double v : abcde) {
      if (!std::isfinite(v))
        return false;
    }

    // 写入 proto：ParamsExp5P { a,b,c,d,e }
    auto &p = params();
    p.set_a(static_cast<float>(abcde[0]));
    p.set_b(static_cast<float>(abcde[1]));
    p.set_c(static_cast<float>(abcde[2]));
    p.set_d(static_cast<float>(abcde[3]));
    p.set_e(static_cast<float>(abcde[4]));

    // if (xmin <= xmax)
    // set_linear_domain(xmin, xmax);
    return true;
  }

  // 正算： y = e + a · exp( b·ln x + c·(ln x)^2 + d·(ln x)^3 )
  double eval_forward(double x) const {
    const auto &p = params();
    const double a = static_cast<double>(p.a());
    const double b = static_cast<double>(p.b());
    const double c = static_cast<double>(p.c());
    const double d = static_cast<double>(p.d());
    const double e = static_cast<double>(p.e());

    if (!(std::isfinite(a) && std::isfinite(b) && std::isfinite(c) &&
          std::isfinite(d) && std::isfinite(e))) {
      return std::numeric_limits<double>::quiet_NaN();
    }
    if (!(x > 0.0))
      return std::numeric_limits<double>::quiet_NaN();

    const double L = std::log(x);
    const double ex = std::exp(b * L + c * L * L + d * L * L * L);
    return e + a * ex;

    // 若想完全复用旧函数，也可：
    // double par[5] = {a,b,c,d,e};
    // return exp5p(par, 5, x);
  }

  // 反算：调用你现成的 calcons_exp5p_WithLinit（带区间初始化）
  double eval_inverse(double y) const {
    const auto &p = params();
    double par[5] = {static_cast<double>(p.a()), static_cast<double>(p.b()),
                     static_cast<double>(p.c()), static_cast<double>(p.d()),
                     static_cast<double>(p.e())};
    for (double v : par) {
      if (!std::isfinite(v))
        return std::numeric_limits<double>::quiet_NaN();
    }

    double x = 0.0;
    calcons_exp5p_WithLinit(par, &x, y, domain_low(), domain_high());
    return x; // 旧求解器内部已处理收敛与夹取
  }

  bool format_params(char *out, size_t cap) const {
    char *ptr = out;
    std::size_t remain = cap;
    const auto &p = params();

    // Exponential 5-parameter fit
    if (!detail::append_format(
            ptr, remain,
            "Exponential5P: y = %.6g + %.6g*e^(%.6g*x) + %.6g*e^(%.6g*x)",
            double(p.a()), double(p.b()), double(p.c()), double(p.d()),
            double(p.e())))
      return false;

    // Parameters
    if (!detail::append_format(
            ptr, remain, "\nParams: a=%.6g, b=%.6g, c=%.6g, d=%.6g, e=%.6g",
            double(p.a()), double(p.b()), double(p.c()), double(p.d()),
            double(p.e())))
      return false;

    return detail::append_format(ptr, remain, "\nDomain: [%.6g, %.6g]",
                                 domain_low(), domain_high());
  }
};

} // namespace calibfit

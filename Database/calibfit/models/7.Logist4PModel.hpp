// ==== Logist4PModel.hpp ====
#pragma once
#include "../iface/ModelCRTP.hpp"
#include "../iface/PbAdapters.hpp" // 需要 GenericPbAdapter + Logist4PPbAdapter 别名
#include "../legacy/Scale.h" // 声明: bool mainlinefit(...); void calcons_l4p_WithLinit(...);
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>

namespace calibfit {

// 7. 逻辑斯蒂4参数  y = (a-d)/(1+(x/c)^b)+d
class Logist4PModel final
    : public ModelCRTP<Logist4PModel, calibfit::FittingAlgo::Logist4P,
                       Logist4PPbAdapter> {
public:
  explicit Logist4PModel(bool forceR0 = false) : m_forceR0(forceR0) {}

  // 拟合：直接使用你已有的 mainlinefit（与旧版一致）
  bool do_fit(const double *x, const double *y, size_t n) {
    if (!x || !y || n < 4 || n > Limits::max_points)
      return false;

    // 记录域（供兜底反算区间、与旧版一致）
    double xmin = DBL_MAX, xmax = -DBL_MAX;
    for (size_t i = 0; i < n; ++i) {
      xmin = std::min(xmin, x[i]);
      xmax = std::max(xmax, x[i]);
    }

    // 旧实现的参数顺序：m_para = { a, c, b, d }
    std::array<double, 4> pcbd{{0.0, 0.0, 0.0, 0.0}};
    const bool ok =
        mainlinefit(pcbd.data(), (double *)x, (double *)y, static_cast<int>(n));
    if (!ok)
      return false;

    if (m_forceR0)
      pcbd[3] = 0.0; // d=0

    // 映射到 proto：ParamsLogist4P { a,b,c,d }
    auto &p = params();
    p.set_a(static_cast<float>(pcbd[0])); // a
    p.set_b(static_cast<float>(pcbd[2])); // b  (来自旧顺序的第3个)
    p.set_c(static_cast<float>(pcbd[1])); // c  (来自旧顺序的第2个)
    p.set_d(static_cast<float>(pcbd[3])); // d

    // 数值检查
    if (!(p.a() == p.a() && p.b() == p.b() && p.c() == p.c() && p.d() == p.d()))
      return false;

    // if (xmin <= xmax)
    // set_linear_domain(xmin, xmax);
    return true;
  }

  // 正算：y = (a-d)/(1+(x/c)^b)+d
  double eval_forward(double x) const {
    const auto &p = params();
    const double a = static_cast<double>(p.a());
    const double b = static_cast<double>(p.b());
    const double c = static_cast<double>(p.c());
    const double d = static_cast<double>(p.d());

    if (!(std::isfinite(a) && std::isfinite(b) && std::isfinite(c) &&
          std::isfinite(d)))
      return std::numeric_limits<double>::quiet_NaN();
    if (!(c > 0.0) || !(b > 0.0))
      return std::numeric_limits<double>::quiet_NaN();

    const double xc = x / c;
    const double term =
        std::pow(std::fabs(xc),
                 b); // 允许 x<0 时使用 |x/c|^b（若你不希望，可改为 x<0→NaN）
    const double y = (a - d) / (1.0 + term) + d;
    return y;
  }

  // 反算：
  // - forceR0=true（d=0）走解析：x = c * (a / y - 1)^{1/b}
  // - 否则调用你已有的 calcons_l4p_WithLinit，与旧版保持一致
  double eval_inverse(double y) const {
    const auto &p = params();
    const double a = static_cast<double>(p.a());
    const double b = static_cast<double>(p.b());
    const double c = static_cast<double>(p.c());
    const double d = static_cast<double>(p.d());

    if (!(a > d && b > 0.0 && c > 0.0))
      return std::numeric_limits<double>::quiet_NaN();

    if (m_forceR0) {
      // 旧版特殊分支：d=0 时的解析反算
      if (y <= 0.0 || y >= a) {
        // 旧版这里直接返回 0（不抛异常）
        return 0.0;
      }
      // x = c * (a / y - 1)^{1/b}
      const double t = a / y - 1.0;
      if (!(t > 0.0) || !std::isfinite(t))
        return std::numeric_limits<double>::quiet_NaN();
      const double x = c * std::pow(t, 1.0 / b);
      return std::isfinite(x) ? x : std::numeric_limits<double>::quiet_NaN();
    } else {
      // 一般情形：调用旧有求解器（需要旧顺序 {a,c,b,d}）
      std::array<double, 4> pcbd{{a, c, b, d}};
      double x = 0.0;
      calcons_l4p_WithLinit(pcbd.data(), &x, y, domain_low(), domain_high());
      return x; // 旧函数内部已做区间/收敛处理
    }
  }

  bool format_params(char *out, size_t cap) const {
    char *ptr = out;
    std::size_t remain = cap;
    const auto &p = params();

    // Logistic 4-parameter fit: y = (a-d)/(1+(x/c)^b) + d
    if (!detail::append_format(
            ptr, remain, "Logistic4P: y = (%.6g-%.6g)/(1+(x/%.6g)^%.6g) + %.6g",
            double(p.a()), double(p.d()), double(p.c()), double(p.b()),
            double(p.d())))
      return false;

    // Parameters
    if (!detail::append_format(
            ptr, remain, "\nParams: a=%.6g, b=%.6g, c=%.6g, d=%.6g",
            double(p.a()), double(p.b()), double(p.c()), double(p.d())))
      return false;

    // Special flag
    if (m_forceR0 &&
        !detail::append_format(ptr, remain, "\nSpecial: force d=0"))
      return false;

    // Domain
    return detail::append_format(ptr, remain, "\nDomain: [%.6g, %.6g]",
                                 domain_low(), domain_high());
  }

private:
  bool m_forceR0;
};

} // namespace calibfit

// ==== Logist3PModel.hpp ====
#pragma once
#include "Iface/ModelCRTP.hpp"
#include "Iface/PbAdapters.hpp" // 需已有: template<class T> using GenericPbAdapter = ...
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>

// 若尚未在公共位置定义，放一行别名即可：
// using Logist3PPbAdapter = GenericPbAdapter<fluor::ParamsLogist3P>;

namespace fitting {

// 6. 逻辑斯蒂3参数  y = a / (1 + b * exp(-c x))
class Logist3PModel final
    : public ModelCRTP<Logist3PModel, calib::FiitingAlgo::Logist3P,
                       Logist3PPbAdapter> {
public:
  // 无堆拟合：线性化估计 b,c；再闭式解 a
  bool do_fit(const double *x, const double *y, size_t n) {
    if (!x || !y || n < 3 || n > Limits::max_points)
      return false;

    // 1) 初值 a0 = 1.05 * max(y)
    double ymax = -DBL_MAX;
    for (size_t i = 0; i < n; ++i)
      ymax = std::max(ymax, y[i]);
    const double a0 = std::max(1.05 * ymax, ymax + 1e-6);
    if (!(a0 > 0.0))
      return false;

    // 2) 线性化：v = ln(a0/y - 1) = ln b - c x
    std::array<double, Limits::max_points> X{}; // x
    std::array<double, Limits::max_points> V{}; // v
    size_t m = 0;
    double xmin = DBL_MAX, xmax = -DBL_MAX;

    for (size_t i = 0; i < n; ++i) {
      const double yi = y[i];
      if (yi > 0.0 && yi < a0 * (1.0 - 1e-9)) {
        const double t = a0 / yi - 1.0;
        if (t > 0.0 && std::isfinite(t)) {
          if (m >= Limits::max_points)
            break; // 冗余保护
          X[m] = x[i];
          V[m] = std::log(t);
          ++m;
          xmin = std::min(xmin, x[i]);
          xmax = std::max(xmax, x[i]);
        }
      }
    }
    if (m < 2)
      return false;

    // 3) 用你的 linefit：V = k*X + b0  →  c = -k,  b = exp(b0)
    double kb[2] = {0.0, 0.0}; // kb[0]=k, kb[1]=b0
    if (!linefit(kb, X.data(), V.data(), static_cast<int>(m)))
      return false;

    double c = -kb[0];
    if (c < 1e-6)
      c = 1e-6; // 下限避免退化
    const double b = std::exp(kb[1]);
    if (!(std::isfinite(b) && std::isfinite(c)) || b <= 0.0)
      return false;

    // 4) 固定 b,c 后闭式最小二乘解 a：y ≈ a * s,  s = 1/(1 + b*exp(-c x))
    double num = 0.0, den = 0.0;
    for (size_t i = 0; i < n; ++i) {
      const double si = 1.0 / (1.0 + b * std::exp(-c * x[i]));
      if (std::isfinite(si)) {
        num += si * y[i];
        den += si * si;
      }
    }
    if (!(den > 0.0))
      return false;
    const double a = num / den;
    if (!(std::isfinite(a) && a > 0.0))
      return false;

    // 写入参数 & 线性域（供兜底反算策略使用）
    auto &p = params();
    p.set_a(static_cast<float>(a));
    p.set_b(static_cast<float>(b));
    p.set_c(static_cast<float>(c));

    // if (xmin <= xmax)
      // set_linear_domain(xmin, xmax);
    return true;
  }

  // 正算：y = a / (1 + b * exp(-c x))
  double eval_forward(double x) const {
    const auto &p = params();
    const double a = static_cast<double>(p.a());
    const double b = static_cast<double>(p.b());
    const double c = static_cast<double>(p.c());
    if (!(a > 0.0 && b > 0.0 && c > 0.0))
      return std::numeric_limits<double>::quiet_NaN();
    const double ex = std::exp(-c * x);
    return a / (1.0 + b * ex);
  }

  // 解析反算：x = (ln b − ln(a/y − 1)) / c，要求 0<y<a
  double eval_inverse(double y) const {
    const auto &p = params();
    const double a = static_cast<double>(p.a());
    const double b = static_cast<double>(p.b());
    const double c = static_cast<double>(p.c());
    if (!(a > 0.0 && b > 0.0 && c != 0.0))
      return std::numeric_limits<double>::quiet_NaN();

    if (y <= 0.0)
      return domain_low();
    if (y >= a)
      return domain_high();

    const double t = a / y - 1.0; // >0
    if (!(t > 0.0))
      return std::numeric_limits<double>::quiet_NaN();
    const double x = (std::log(b) - std::log(t)) / c;
    if (!std::isfinite(x))
      return std::numeric_limits<double>::quiet_NaN();

    // 夹取到拟合区间
    const double lo = domain_low(), hi = domain_high();
    if (std::isfinite(lo) && x < lo)
      return lo;
    if (std::isfinite(hi) && x > hi)
      return hi;
    return x;
  }

  bool format_params(char *out, size_t cap) const {
    char *ptr = out;
    std::size_t remain = cap;
    const auto &p = params();

    // Logistic 3-parameter fit
    if (!detail::append_format(ptr, remain,
                               "Logistic3P: y = %.6g/(1+(x/%.6g)^%.6g)",
                               double(p.a()), double(p.c()), double(p.b())))
      return false;

    // Parameters
    if (!detail::append_format(ptr, remain, "\nParams: a=%.6g, b=%.6g, c=%.6g",
                               double(p.a()), double(p.b()), double(p.c())))
      return false;

    return detail::append_format(ptr, remain, "\nDomain: [%.6g, %.6g]",
                                 domain_low(), domain_high());
  }
};

} // namespace fitting

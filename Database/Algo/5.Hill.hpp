// ==== HillModel.hpp ====
#pragma once
#include "Iface/ModelCRTP.hpp"
#include "Iface/PbAdapters.hpp" // 确保已有: template<class T> using GenericPbAdapter = ...
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>

// 如未在别处定义，启用这一行别名：

namespace fitting {

// 5. 希尔曲线  y = a * x^b / (c^b + x^b)
class HillModel final
    : public ModelCRTP<HillModel, calib::FiitingAlgo::Hill, HillPbAdapter> {
public:
  // 拟合：无堆实现（使用固定容量数组），步骤见上方说明
  bool do_fit(const double *x, const double *y, size_t n) {
    if (!x || !y || n < 3 || n > Limits::max_points)
      return false;

    // 1) a0 取 y 的最大值（避免额外存储/选择开销）
    double a0 = 0.0;
    for (size_t i = 0; i < n; ++i)
      a0 = std::max(a0, y[i]);
    if (!(a0 > 0.0))
      return false;

    // 2) 线性化样本收集：u=ln(x), v=ln(y/(a0-y))
    std::array<double, Limits::max_points> U{}; // ln(x)
    std::array<double, Limits::max_points> V{}; // ln(y/(a0-y))
    size_t m = 0;
    double xmin = DBL_MAX, xmax = -DBL_MAX;

    for (size_t i = 0; i < n; ++i) {
      const double xi = x[i], yi = y[i];
      if (xi > 0.0 && yi > 0.0 && yi < a0 * (1.0 - 1e-9)) {
        if (m >= Limits::max_points)
          break; // 冗余保护
        U[m] = std::log(xi);
        V[m] = std::log(yi / (a0 - yi));
        ++m;
        xmin = std::min(xmin, xi);
        xmax = std::max(xmax, xi);
      }
    }
    if (m < 2)
      return false;

    // 3) 使用你现有的 linefit：V ≈ (b)*U + k
    double ab[2] = {0.0, 0.0}; // ab[0]=b(斜率), ab[1]=k(截距)
    if (!linefit(ab, U.data(), V.data(), static_cast<int>(m)))
      return false;

    double b = (ab[0] > 0.1) ? ab[0] : 0.1;  // b 下限避免退化
    const double c = std::exp(-(ab[1]) / b); // c = exp(-k/b)
    if (!(std::isfinite(b) && std::isfinite(c)) || c <= 0.0)
      return false;

    // 4) 固定 b,c 后，闭式最小二乘解 a
    //    y ≈ a * s，s = x^b/(c^b + x^b)，a = Σ(s*y)/Σ(s^2)（仅在有效点累积）
    const double cb = std::exp(b * std::log(c));
    double num = 0.0, den = 0.0;
    for (size_t i = 0; i < n; ++i) {
      const double xi = x[i], yi = y[i];
      if (xi > 0.0) {
        const double xb = std::exp(b * std::log(xi));
        const double s = xb / (cb + xb);
        if (std::isfinite(s)) {
          num += s * yi;
          den += s * s;
        }
      }
    }
    if (!(den > 0.0))
      return false;
    double a = num / den;
    if (!(std::isfinite(a) && a > 0.0))
      return false;

    // 写入参数
    auto &p = params();
    p.set_a(static_cast<float>(a));
    p.set_b(static_cast<float>(b));
    p.set_c(static_cast<float>(c));

    // if (xmin <= xmax)
      // set_linear_domain(xmin, xmax);
    return true;
  }

  // 正算：y = a * x^b / (c^b + x^b)
  double eval_forward(double x) const {
    const auto &p = params();
    const double a = static_cast<double>(p.a());
    const double b = static_cast<double>(p.b());
    const double c = static_cast<double>(p.c());
    if (!(a > 0.0 && b > 0.0 && c > 0.0))
      return std::numeric_limits<double>::quiet_NaN();

    if (x <= 0.0)
      return 0.0; // 与旧实现对齐：x<=0 返回 0
    const double xb = std::exp(b * std::log(x));
    const double cb = std::exp(b * std::log(c));
    return (a * xb) / (cb + xb);
  }

  // 解析反算：x = c * ( y / (a - y) )^{1/b}
  double eval_inverse(double y) const {
    const auto &p = params();
    const double a = static_cast<double>(p.a());
    const double b = static_cast<double>(p.b());
    const double c = static_cast<double>(p.c());
    if (!(a > 0.0 && b > 0.0 && c > 0.0))
      return std::numeric_limits<double>::quiet_NaN();

    if (y <= 0.0)
      return domain_low();
    if (y >= a)
      return domain_high();

    const double ratio = y / (a - y);
    if (!(ratio > 0.0))
      return std::numeric_limits<double>::quiet_NaN();

    const double x = c * std::pow(ratio, 1.0 / b);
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

    // Hill equation fit
    if (!detail::append_format(ptr, remain,
                               "Hill: y = %.6g*x^%.6g/(%.6g^%.6g + x^%.6g)",
                               double(p.a()), double(p.b()), double(p.c()),
                               double(p.b()), double(p.b())))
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

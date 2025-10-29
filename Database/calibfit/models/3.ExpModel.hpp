#pragma once
#include "../iface/ModelCRTP.hpp"
#include "../iface/PbAdapters.hpp" // 若其中还未提供 ExpPbAdapter，可用下方内联版本
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>

namespace calibfit {

// 3. 指数拟合  y = a * exp(b * x)
// 拟合方法：仅使用 y>0 的样本，令 L = ln(y) = ln(a) + b*x ，对 (x, L)
// 做线性回归。 为保持与你旧版一致，这里使用**手写最小二乘**（不是
// linefit），并做奇异/数值检查。
class ExpModel final
    : public ModelCRTP<ExpModel, calibfit::FittingAlgo::Exp, ExpPbAdapter> {
public:
  size_t min_points() const override { return 2; }
  size_t max_points() const override { return Limits::max_points; }

  // 拟合：对 y>0 的样本做对数线性化 L=ln(y)，再最小二乘求 ln(a), b
  bool do_fit(const double *x, const double *y, size_t n) {
    if (!x || !y || n < 2 || n > Limits::max_points)
      return false;

    double Sx = 0.0, SL = 0.0, Sxx = 0.0, SxL = 0.0;
    std::size_t m = 0;

    // 统计用于拟合的样本的 x 范围（只统计 y>0 的样本，保持与旧实现一致）
    double xmin = DBL_MAX, xmax = -DBL_MAX;

    for (size_t i = 0; i < n; ++i) {
      const double yi = y[i];
      if (yi > 0.0) {
        const double xi = x[i];
        const double Li = std::log(yi); // ln y
        Sx += xi;
        SL += Li;
        Sxx += xi * xi;
        SxL += xi * Li;
        ++m;

        if (xi < xmin)
          xmin = xi;
        if (xi > xmax)
          xmax = xi;
      }
    }
    if (m < 2)
      return false;

    const double M = static_cast<double>(m);
    const double D = M * Sxx - Sx * Sx;
    if (std::fabs(D) < 1e-15)
      return false; // 奇异

    const double b = (M * SxL - Sx * SL) / D; // 斜率
    const double ln_a = (SL - b * Sx) / M;    // 截距
    const double a = std::exp(ln_a);

    if (!(std::isfinite(a) && std::isfinite(b)) || a <= 0.0)
      return false;

    auto &p = params();
    p.set_a(static_cast<float>(a));
    p.set_b(static_cast<float>(b));

    // 给兜底反算策略一个合理的搜索区间
    // if (xmin <= xmax)
    // set_linear_domain(xmin, xmax);

    return true;
  }

  // 正算：y = a * exp(b*x)
  double eval_forward(double x) const {
    const auto &p = params();
    return static_cast<double>(p.a()) *
           std::exp(static_cast<double>(p.b()) * x);
  }

  // 解析反算：x = (ln(y/a)) / b
  double eval_inverse(double y) const {
    const auto &p = params();
    const double a = static_cast<double>(p.a());
    const double b = static_cast<double>(p.b());
    if (y <= 0.0 || a <= 0.0 || std::fabs(b) < 1e-18)
      return std::numeric_limits<double>::quiet_NaN();
    const double t = std::log(y / a) / b;
    return std::isfinite(t) ? t : std::numeric_limits<double>::quiet_NaN();
  }

  bool format_params(char *out, size_t cap) const {
    char *ptr = out;
    std::size_t remain = cap;
    const auto &p = params();

    // Exponential fit: y = a * e^(bx)
    if (!detail::append_format(ptr, remain, "Exponential: y = %.6g*e^(%.6gx)",
                               double(p.a()), double(p.b())))
      return false;

    // Parameters
    if (!detail::append_format(ptr, remain, "\nParams: a=%.6g, b=%.6g",
                               double(p.a()), double(p.b())))
      return false;

    // Domain
    return detail::append_format(ptr, remain, "\nDomain: [%.6g, %.6g]",
                                 domain_low(), domain_high());
  }
};

} // namespace calibfit

// ==== PowerModel.hpp ====
#pragma once
#include "../iface/ModelCRTP.hpp"
#include "../iface/PbAdapters.hpp"
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>

// 你的 linefit 声明头（与旧工程一致）
#include "../legacy/Scale.h" // bool linefit(double* ab, const double* x, const double* y, int n);

namespace calibfit {

// 如果 PbAdapters.hpp 中尚未定义 PowerPbAdapter，可启用这行别名：

// 4. 幂函数拟合  y = a * x^b
// 拟合方法：仅使用 x>0 & y>0 的样本；令 U=ln(x), V=ln(y) → V = (b)*U +
// ln(a)，对 (U,V) 用 linefit。
class PowerModel final
    : public ModelCRTP<PowerModel, calibfit::FittingAlgo::Power,
                       PowerPbAdapter> {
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

    // 只保留 x>0 且 y>0 的样本
    for (size_t i = 0; i < n; ++i) {
      const double xi = x[i], yi = y[i];
      if (xi > 0.0 && yi > 0.0) {
        if (m >= Limits::max_points)
          break; // 冗余保护
        U[m] = std::log(xi);
        V[m] = std::log(yi);
        ++m;
        xmin = std::min(xmin, xi);
        xmax = std::max(xmax, xi);
      }
    }
    if (m < 2)
      return false;

    // 线性拟合：V = k*U + b0
    double ab[2] = {0.0, 0.0}; // ab[0]=k(→b), ab[1]=b0(→ln a)
    if (!linefit(ab, U.data(), V.data(), static_cast<int>(m)))
      return false;

    const double b = ab[0];
    const double a = std::exp(ab[1]);
    if (!(std::isfinite(a) && std::isfinite(b)) || a <= 0.0)
      return false;

    auto &p = params();
    p.set_a(static_cast<float>(a));
    p.set_b(static_cast<float>(b));

    // if (xmin <= xmax)
    // set_linear_domain(xmin, xmax);
    return true;
  }

  // 正算：y = a * x^b
  double eval_forward(double x) const {
    const auto &p = params();
    // 与旧实现一致：x<=0 时根据 b 进行最基本保护
    if (x <= 0.0) {
      if (static_cast<double>(p.b()) > 0.0)
        return 0.0;
      return std::numeric_limits<double>::quiet_NaN();
    }
    return static_cast<double>(p.a()) * std::pow(x, static_cast<double>(p.b()));
  }

  // 解析反算：x = (y/a)^(1/b)
  double eval_inverse(double y) const {
    const auto &p = params();
    const double a = static_cast<double>(p.a());
    const double b = static_cast<double>(p.b());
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

    // Power function fit: y = a * x^b
    if (!detail::append_format(ptr, remain, "Power: y = %.6g*x^%.6g",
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

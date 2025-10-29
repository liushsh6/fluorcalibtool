// ==== Logist4PModel.hpp ====
#pragma once
#include "../iface/ModelCRTP.hpp"
#include "../iface/PbAdapters.hpp"
#include "../legacy/Scale.h"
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
  size_t min_points() const override { return 4; }
  size_t max_points() const override { return Limits::max_points; }

  explicit Logist4PModel() : m_forceR0(false) {}

  // —— 拟合：直接调用 Scale 的 mainlinefit4p（LM + 经过验证的初值）——
  bool do_fit(const double *x, const double *y, size_t n) {
    if (!x || !y || n < 4 || n > Limits::max_points)
      return false;

    // 拷贝到可写缓冲（Scale 接口是非 const）
    std::array<double, Limits::max_points> X{};
    std::array<double, Limits::max_points> Y{};
    for (size_t i = 0; i < n; ++i) {
      X[i] = x[i];
      Y[i] = y[i];
    }

    double para[4] = {0, 0, 0, 0}; // a,c,b,d
    const bool ok = mainlinefit(para, X.data(), Y.data(), static_cast<int>(n));
    if (!ok)
      return false;

    // 若要求强制 R=0（与老版行为兼容）
    if (m_forceR0)
      para[3] = 0.0;

    auto &p = params();
    p.set_a(static_cast<float>(para[0])); // a
    p.set_b(static_cast<float>(para[1])); // c
    p.set_c(static_cast<float>(para[2])); // b
    p.set_d(static_cast<float>(para[3])); // d

    // 设定线性域（用于反算二分的初始区间；B策略仅越界时软截断）
    double xmin = X[0], xmax = X[0];
    for (size_t i = 1; i < n; ++i) {
      xmin = std::min(xmin, X[i]);
      xmax = std::max(xmax, X[i]);
    }
    set_linear_domain(xmin, xmax);
    return true;
  }

  // —— 正算：与 Scale 的 log4p 完全一致 ——
  double eval_forward(double x) const {
    // 软截断：仅当越界才夹域（B策略）
    if (std::isfinite(domain_low()) && x < domain_low())
      x = domain_low();
    if (std::isfinite(domain_high()) && x > domain_high())
      x = domain_high();

    const auto &p = params();
    double para[4] = {(double)p.a(), (double)p.b(), (double)p.c(),
                      (double)p.d()}; // a,c,b,d
    if (!(std::isfinite(para[0]) && std::isfinite(para[1]) &&
          std::isfinite(para[2]) && std::isfinite(para[3])))
      return std::numeric_limits<double>::quiet_NaN();

    if (!(x > 0.0))
      return std::numeric_limits<double>::quiet_NaN();
    return l4p(para, 4, x);
  }

  // —— 反算：优先解析解；失败再用 Scale 风格的二分兜底 ——
  double eval_inverse(double y) const {
    const auto &p = params();
    const double a = (double)p.a(); // 上平台
    const double c = (double)p.b(); // 尺度 c
    const double b = (double)p.c(); // 斜率 b
    const double d = (double)p.d(); // 下平台 R
    if (!(std::isfinite(a) && std::isfinite(b) && std::isfinite(c) &&
          std::isfinite(d)))
      return std::numeric_limits<double>::quiet_NaN();

    // 若强制R=0（或确实 d==0），走解析解： x = c * ( (a/y) - 1 )^{1/b}
    if (m_forceR0 || std::fabs(d) < 1e-18) {
      if (!(b != 0.0 && c > 0.0 && a > 0.0))
        return std::numeric_limits<double>::quiet_NaN();
      if (!(y > 0.0 && y < a))
        return std::numeric_limits<double>::quiet_NaN();
      const double t = a / y - 1.0;
      if (!(t > 0.0) || !std::isfinite(t))
        return std::numeric_limits<double>::quiet_NaN();
      const double x = c * std::pow(t, 1.0 / b);
      if (!std::isfinite(x) || !(x > 0.0))
        return std::numeric_limits<double>::quiet_NaN();
      // 仅越界时软截断
      if (std::isfinite(domain_low()) && x < domain_low())
        return domain_low();
      if (std::isfinite(domain_high()) && x > domain_high())
        return domain_high();
      return x;
    }

    // 一般情形：用老版数值反算（带线性域初始化）
    double para[4] = {a, c, b, d};
    double x = 0.0;
    calcons_l4p_WithLinit(para, &x, y, domain_low(), domain_high());
    // 老接口本身就会在域内求解；这里再做一层保护
    if (std::isfinite(domain_low()) && x < domain_low())
      x = domain_low();
    if (std::isfinite(domain_high()) && x > domain_high())
      x = domain_high();
    return x;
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

    // Domain
    return detail::append_format(ptr, remain, "\nDomain: [%.6g, %.6g]",
                                 domain_low(), domain_high());
  }

private:
  bool m_forceR0 = false;
};

} // namespace calibfit

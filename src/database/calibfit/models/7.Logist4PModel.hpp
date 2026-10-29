// ==== Logist4PModel.hpp ====
#pragma once
#include "../iface/ModelCRTP.hpp"
#include "../core/ModelParameters.hpp"
#include "../legacy/Scale.h"
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>

namespace calibfit {

// 7. 逻辑斯蒂4参数  y = (a-d)/(1+(x/c)^b)+d
class Logist4PModel final
    : public ModelCRTP<Logist4PModel, calibfit::FittingAlgo::Logist4P,
                       core::ParamsLogist4P> {
public:
  size_t min_points() const override { return 4; }
  size_t max_points() const override { return Limits::max_points; }

  explicit Logist4PModel() : m_forceR0(false) {}

  bool do_fit(const double *x, const double *y, size_t n) {
    if (!x || !y || n < 4 || n > Limits::max_points)
      return false;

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
    CF_PB_SET(p, a, static_cast<float>(para[0])); // a
    CF_PB_SET(p, b, static_cast<float>(para[1])); // c
    CF_PB_SET(p, c, static_cast<float>(para[2])); // b
    CF_PB_SET(p, d, static_cast<float>(para[3])); // d

    // 设定线性域
    double xmin = X[0], xmax = X[0];
    for (size_t i = 1; i < n; ++i) {
      xmin = std::min(xmin, X[i]);
      xmax = std::max(xmax, X[i]);
    }
    set_linear_domain(xmin, xmax);
    return true;
  }

  double eval_forward(double x) const {
    if (std::isfinite(domain_low()) && x < domain_low())
      x = domain_low();
    if (std::isfinite(domain_high()) && x > domain_high())
      x = domain_high();

    const auto &p = params();
    double para[4] = {static_cast<double>(CF_PB_GET(p, a)),
                      static_cast<double>(CF_PB_GET(p, b)),
                      static_cast<double>(CF_PB_GET(p, c)),
                      static_cast<double>(CF_PB_GET(p, d))}; // a,c,b,d
    if (!(std::isfinite(para[0]) && std::isfinite(para[1]) &&
          std::isfinite(para[2]) && std::isfinite(para[3])))
      return std::numeric_limits<double>::quiet_NaN();

    // x=0 is a valid blank calibrator when the Hill exponent is positive.
    if (!(x >= 0.0) || !(para[1] > 0.0) ||
        (x == 0.0 && !(para[2] > 0.0)))
      return std::numeric_limits<double>::quiet_NaN();
    return l4p(para, 4, x);
  }

  double eval_inverse(double y) const {
    const auto &p = params();
    const double a = static_cast<double>(CF_PB_GET(p, a)); // 上平台
    const double c = static_cast<double>(CF_PB_GET(p, b)); // 尺度 c
    const double b = static_cast<double>(CF_PB_GET(p, c)); // 斜率 b
    const double d = static_cast<double>(CF_PB_GET(p, d)); // 下平台 R
    if (!(std::isfinite(a) && std::isfinite(b) && std::isfinite(c) &&
          std::isfinite(d)))
      return std::numeric_limits<double>::quiet_NaN();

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
      if (std::isfinite(domain_low()) && x < domain_low())
        return domain_low();
      if (std::isfinite(domain_high()) && x > domain_high())
        return domain_high();
      return x;
    }

    double para[4] = {a, c, b, d};
    double x = 0.0;
    calcons_l4p_WithLinit(para, &x, y, domain_low(), domain_high());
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

    if (!detail::append_format(ptr, remain, "Logistic4P [%.6g ~ %.6g]",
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
    return true;
  }

private:
  bool m_forceR0 = false;
};

} // namespace calibfit

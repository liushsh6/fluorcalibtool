// ==== Logist3PModel.hpp ====
#pragma once
#include "../iface/ModelCRTP.hpp"
#include "../legacy/Scale.h"
#include "../core/ModelParameters.hpp"
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>

namespace calibfit {

// 6. 逻辑斯蒂3参数  y = a / (1 + b * exp(-c x))
class Logist3PModel final
    : public ModelCRTP<Logist3PModel, calibfit::FittingAlgo::Logist3P,
                       core::ParamsLogist3P> {
public:
  size_t min_points() const override { return 3; }
  size_t max_points() const override { return Limits::max_points; }

  // 两轮线性化 + 闭式 a
  bool do_fit(const double *x, const double *y, size_t n) {
    if (!x || !y || n < 3 || n > Limits::max_points)
      return false;

    // 统计
    double ymax = -DBL_MAX, xmin = DBL_MAX, xmax = -DBL_MAX;
    for (size_t i = 0; i < n; ++i) {
      if (std::isfinite(y[i]))
        ymax = std::max(ymax, y[i]);
      if (x[i] > 0.0) {
        xmin = std::min(xmin, x[i]);
        xmax = std::max(xmax, x[i]);
      }
    }
    if (!(ymax > 0.0) || !(xmin < xmax))
      return false;

    // 初始 a（略高于最大观测，防止 log(a-y) 奇异）
    double a = std::nextafter(std::max(ymax, 1e-12),
                              std::numeric_limits<double>::infinity());

    // 线性化缓存：v = ln(a/yi - 1) = ln(a-yi) - ln(yi) = ln b - c * x
    std::array<double, Limits::max_points> X{};
    std::array<double, Limits::max_points> V{};

    // s(x; b,c) = 1/(1 + b*exp(-c x)) = 1/(1 + exp(ln b - c x))
    auto stable_s = [](double b, double c, double xi) -> double {
      if (!(xi >= 0.0) || !(b > 0.0) || !(c > 0.0))
        return std::numeric_limits<double>::quiet_NaN();
      double u = std::log(b) - c * xi;
      u = clamp_value(u, -50.0, 50.0);
      return 1.0 / (1.0 + std::exp(u));
    };

    constexpr double kBMin = 1e-12, kBMax = 1e12;
    constexpr double kCMin = 1e-6, kCMax = 1e6;

    // 给定 a 做线性化，自动判别 linefit 的斜/截返回顺序；输出 b,c
    auto fit_bc_one_shot = [&](double a_lin, double &b_out,
                               double &c_out) -> bool {
      const double eps = std::max(1e-12, 1e-12 * a_lin);
      size_t m = 0;
      for (size_t i = 0; i < n; ++i) {
        const double xi = x[i], yi = y[i];
        if (xi >= 0.0 && yi > eps && yi < a_lin - eps) {
          if (m >= Limits::max_points)
            break;
          X[m] = xi;
          V[m] = std::log(a_lin - yi) - std::log(yi); // 比 ln(a/yi - 1) 更稳
          ++m;
        }
      }
      if (m < 2)
        return false;

      double kb[2] = {0.0, 0.0}; // 线性回归 V = k * X + b0
      if (!linefit(kb, X.data(), V.data(), static_cast<int>(m)))
        return false;

      auto try_map = [&](bool swap, double &b, double &c, double &sse) -> bool {
        const double slope = swap ? kb[1] : kb[0];
        const double interc = swap ? kb[0] : kb[1];
        double cc = -slope; // V = ln b - c X
        if (!std::isfinite(cc))
          return false;
        cc = clamp_value(cc, kCMin, kCMax);
        double bb = std::exp(interc);
        if (!std::isfinite(bb))
          return false;
        bb = clamp_value(bb, kBMin, kBMax);

        // 线性化残差
        sse = 0.0;
        for (size_t i = 0; i < m; ++i) {
          const double pred = std::log(bb) - cc * X[i];
          const double r = V[i] - pred;
          sse += r * r;
        }
        b = bb;
        c = cc;
        return true;
      };

      double b1, c1, e1, b2, c2, e2;
      bool ok1 = try_map(false, b1, c1, e1), ok2 = try_map(true, b2, c2, e2);
      if (ok1 && ok2) {
        if (e1 <= e2) {
          b_out = b1;
          c_out = c1;
        } else {
          b_out = b2;
          c_out = c2;
        }
        return true;
      }
      if (ok1) {
        b_out = b1;
        c_out = c1;
        return true;
      }
      if (ok2) {
        b_out = b2;
        c_out = c2;
        return true;
      }
      return false;
    };

    // 固定 b,c 后闭式 a： a = Σ(s*y)/Σ(s^2)
    auto closed_form_a = [&](double b, double c) -> double {
      double num = 0.0, den = 0.0;
      for (size_t i = 0; i < n; ++i) {
        const double si = stable_s(b, c, x[i]);
        num += si * y[i];
        den += si * si;
      }
      if (!(den > 0.0))
        return std::numeric_limits<double>::quiet_NaN();
      double aa = num / den;
      if (!(aa > ymax)) // 不要被锁死在 ymax
        aa = std::nextafter(ymax, std::numeric_limits<double>::infinity());
      return aa;
    };

    // —— 第1轮：a0 线性化 → (b,c) → 闭式 a ——
    double b = 1.0, c = 1.0;
    if (!fit_bc_one_shot(a, b, c))
      return false;
    {
      double a1 = closed_form_a(b, c);
      if (!(a1 > 0.0) || !std::isfinite(a1))
        return false;
      a = a1;
    }
    // —— 第2轮：用新 a 再线性化 → (b,c) → 闭式 a ——
    if (!fit_bc_one_shot(a, b, c))
      return false;
    {
      double a2 = closed_form_a(b, c);
      if (!(a2 > 0.0) || !std::isfinite(a2))
        return false;
      a = a2;
    }

    // 写回
    auto &p = params();
    CF_PB_SET(p, a, static_cast<float>(a));
    CF_PB_SET(p, b, static_cast<float>(b));
    CF_PB_SET(p, c, static_cast<float>(c));

    // 设置线性域（1% padding，与你的 B 软策略配合）
    double pad = 0.01 * (xmax - xmin);
    if (!(pad > 0.0))
      pad = 0.0;
    set_linear_domain(std::max(std::nextafter(0.0, 1.0), xmin - pad),
                      xmax + pad);

    return true;
  }

  // 正算：y = a / (1 + b * exp(-c x))
  double eval_forward(double x) const {
    const auto &p = params();
    const double a = static_cast<double>(CF_PB_GET(p, a));
    const double b = static_cast<double>(CF_PB_GET(p, b));
    const double c = static_cast<double>(CF_PB_GET(p, c));
    if (!(a > 0.0 && b > 0.0 && c > 0.0))
      return std::numeric_limits<double>::quiet_NaN();

    // 软截断：仅当越界才夹到域内
    if (std::isfinite(domain_low()) && x < domain_low())
      x = domain_low();
    if (std::isfinite(domain_high()) && x > domain_high())
      x = domain_high();

    double u = std::log(b) - c * x; // ln(b) - c x
    u = clamp_value(u, -50.0, 50.0);
    return a / (1.0 + std::exp(u));
  }

  // 反算：x = (ln b − ln(a/y − 1)) / c，要求 0<y<a
  double eval_inverse(double y) const {
    const auto &p = params();
    const double a = static_cast<double>(CF_PB_GET(p, a));
    const double b = static_cast<double>(CF_PB_GET(p, b));
    const double c = static_cast<double>(CF_PB_GET(p, c));
    if (!(a > 0.0 && b > 0.0 && c > 0.0))
      return std::numeric_limits<double>::quiet_NaN();

    if (y <= 0.0)
      return domain_low(); // B 策略：下溢 → 下限
    if (y >= a)
      return domain_high(); // 上溢 → 上限

    const double eps = std::max(1e-12, 1e-12 * a);
    const double yb = clamp_value(y, eps, a - eps);
    const double v = std::log(a - yb) - std::log(yb); // ln(a/y - 1)
    const double lnB = std::log(b);
    const double x = (v - lnB) / (-c);

    if (!std::isfinite(x))
      return std::numeric_limits<double>::quiet_NaN();

    // 仅当越界时截到域内
    if (std::isfinite(domain_low()) && x < domain_low())
      return domain_low();
    if (std::isfinite(domain_high()) && x > domain_high())
      return domain_high();
    return x;
  }

  bool format_params(char *out, size_t cap) const {
    char *ptr = out;
    std::size_t remain = cap;
    const auto &p = params();

    if (!detail::append_format(ptr, remain, "Logistic3P [%.6g ~ %.6g]",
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
    return true;
  }
};

} // namespace calibfit

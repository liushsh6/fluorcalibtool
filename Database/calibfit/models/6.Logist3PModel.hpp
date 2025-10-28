// ==== Logist3PModel.hpp ====
#pragma once
#include "../iface/ModelCRTP.hpp"
#include "../iface/PbAdapters.hpp" // 需已有: template<class T> using GenericPbAdapter = ...
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>

// 若尚未在公共位置定义，放一行别名即可：
// using Logist3PPbAdapter = GenericPbAdapter<fluor::ParamsLogist3P>;

namespace calibfit {

// 6. 逻辑斯蒂3参数  y = a / (1 + b * exp(-c x))
class Logist3PModel final
    : public ModelCRTP<Logist3PModel, calibfit::FittingAlgo::Logist3P,
                       Logist3PPbAdapter> {
public:
  // 无堆拟合：线性化估计 b,c；再闭式解 a
  bool do_fit(const double *x, const double *y, size_t n) {
    if (!x || !y || n < 3 || n > Limits::max_points)
      return false;

    // 基本统计
    double ymax = -DBL_MAX;
    double xmin = DBL_MAX, xmax = -DBL_MAX;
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

    // 初始 a（略高于最大观测，避免 log(a-y) 奇异）
    double a = std::max(ymax, 1e-12);
    a = std::nextafter(a, std::numeric_limits<double>::infinity());

    // 线性化缓存
    std::array<double, Limits::max_points> X{}; // x
    std::array<double, Limits::max_points>
        V{}; // ln(a/yi - 1) = ln(a-yi) - ln(yi)

    // 稳定 s： s = 1/(1 + b*e^{-c x}) = 1/(1 + exp(ln b - c x))
    auto stable_s = [](double b, double c, double xi) -> double {
      if (!(xi > 0.0) || !(b > 0.0) || !(c > 0.0))
        return 0.0;
      double u = std::log(b) - c * xi;
      u = std::clamp(u, -50.0, 50.0);
      return 1.0 / (1.0 + std::exp(u));
    };

    constexpr double kCMin = 1e-6;
    constexpr double kCMax = 1e3;   // 依据业务可调
    constexpr double kBMin = 1e-12; // b>0
    constexpr double kBMax = 1e12;

    // 给定 a 做线性化，自动判别 linefit 斜截顺序；求 b,c
    auto fit_bc_one_shot = [&](double a_lin, double &b_out,
                               double &c_out) -> bool {
      const double eps = std::max(1e-12, 1e-12 * a_lin);
      size_t m = 0;
      for (size_t i = 0; i < n; ++i) {
        const double xi = x[i], yi = y[i];
        if (xi > 0.0 && yi > eps && yi < a_lin - eps) {
          if (m >= Limits::max_points)
            break;
          X[m] = xi;
          // v = ln(a/yi - 1) = ln(a-yi) - ln(yi)  —— 比 ln(a/yi - 1) 更稳
          V[m] = std::log(a_lin - yi) - std::log(yi);
          ++m;
        }
      }
      if (m < 2)
        return false;

      double kb[2] = {0.0, 0.0};
      if (!linefit(kb, X.data(), V.data(), static_cast<int>(m)))
        return false;

      auto try_map = [&](bool swap, double &b, double &c, double &sse) -> bool {
        // 理论：V = ln b - c * X
        double slope = swap ? kb[1] : kb[0];
        double interc = swap ? kb[0] : kb[1];
        double cc = -slope; // c = -slope
        if (!(std::isfinite(cc)))
          return false;
        cc = std::clamp(cc, kCMin, kCMax);
        double bb = std::exp(interc); // b = exp(intercept)
        if (!(std::isfinite(bb)))
          return false;
        bb = std::clamp(bb, kBMin, kBMax);

        // 线性化残差
        sse = 0.0;
        for (size_t i = 0; i < m; ++i) {
          const double pred = (std::log(bb) - cc * X[i]);
          const double r = V[i] - pred;
          sse += r * r;
        }
        b = bb;
        c = cc;
        return true;
      };

      double b1, c1, e1, b2, c2, e2;
      bool ok1 = try_map(false, b1, c1, e1);
      bool ok2 = try_map(true, b2, c2, e2);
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
      // 避免被锁死在 ymax 以下，留极小裕量
      if (!(aa > ymax))
        aa = std::nextafter(ymax, std::numeric_limits<double>::infinity());
      return aa;
    };

    // —— 第 1 轮：a0 线性化 → (b,c) → 闭式 a ——
    double b = 1.0, c = 1.0;
    if (!fit_bc_one_shot(a, b, c))
      return false;
    {
      double a1 = closed_form_a(b, c);
      if (!(a1 > 0.0) || !std::isfinite(a1))
        return false;
      a = a1;
    }

    // —— 第 2 轮（用新 a 再线性化一次）→ (b,c) → 闭式 a ——
    if (!fit_bc_one_shot(a, b, c))
      return false;
    {
      double a2 = closed_form_a(b, c);
      if (!(a2 > 0.0) || !std::isfinite(a2))
        return false;
      a = a2;
    }

    // 写回参数
    auto &p = params();
    p.set_a(static_cast<float>(a));
    p.set_b(static_cast<float>(b)); // 注意：这是 “乘子 b”
    p.set_c(static_cast<float>(c)); // 这是 “斜率 c”

    // 线性域（供 forward/inverse 软策略使用）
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

} // namespace calibfit

// ==== MMFModel.hpp ====
#pragma once
#include "../iface/ModelCRTP.hpp"
#include "../iface/PbAdapters.hpp" // 需要 GenericPbAdapter；若未定义别名，请添加 using MMFPbAdapter = GenericPbAdapter<fluor::ParamsMMF>;
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>

namespace calibfit {

// 10. 四参数增长模型： y = (a*b + c*x^d) / (b + x^d)
// 约束：b > 0, d > 0；x 拟合期望 x ≥ 0（负数会退化为 0 处理）
class MMFModel final
    : public ModelCRTP<MMFModel, calibfit::FittingAlgo::MMF, MMFPbAdapter> {
public:
  // 无堆拟合：两层小网格 (b,d) + 闭式线性最小二乘(a,c)
  bool do_fit(const double *x, const double *y, size_t n) {
    if (!x || !y || n < 4 || n > Limits::max_points)
      return false;

    // 检查 x 域并记录拟合区间
    double xmin = DBL_MAX, xmax = -DBL_MAX;
    for (size_t i = 0; i < n; ++i) {
      if (!(x[i] >= 0.0))
        return false; // 按旧版约束：需要非负 x
      xmin = std::min(xmin, x[i]);
      xmax = std::max(xmax, x[i]);
    }

    // ---- 预估 a,c 基线（用于网格范围设定），取端点 y 值的稳健近似 ----
    double y_min = DBL_MAX, y_max = -DBL_MAX;
    for (size_t i = 0; i < n; ++i) {
      y_min = std::min(y_min, y[i]);
      y_max = std::max(y_max, y[i]);
    }
    if (!std::isfinite(y_min) || !std::isfinite(y_max))
      return false;

    // ---- 网格：d ∈ {0.5, 0.8, 1.0, 1.2, 1.5, 2.0}；b 在 log10 均匀：10^β,
    // β∈{-3,-2,-1,0,1,2}
    // 你可按需调整集合大小；它们是小尺寸、嵌入式可承受的扫描。
    const double d_grid[] = {0.5, 0.8, 1.0, 1.2, 1.5, 2.0};
    const double lb_grid[] = {1e-3, 1e-2, 1e-1, 1.0, 10.0, 100.0};

    // 缓存 x^d 不行（每个 d 不同），直接当场算；n ≤ max_points，代价很小。
    double best_sse = DBL_MAX;
    double best_a = 0.0, best_b = 0.0, best_c = 0.0, best_d = 0.0;

    for (size_t id = 0; id < sizeof(d_grid) / sizeof(d_grid[0]); ++id) {
      const double d = d_grid[id];
      if (!(d > 0.0) || !std::isfinite(d))
        continue;

      // 预先算一遍 t_i=x_i^d，避免在 b 网格内重复 pow（小优化）
      std::array<double, Limits::max_points> T{}; // t_i = x_i^d
      for (size_t i = 0; i < n; ++i) {
        const double xi = x[i];
        T[i] = (xi <= 0.0) ? 0.0 : std::exp(d * std::log(xi)); // pow(xi,d)
      }

      for (size_t ib = 0; ib < sizeof(lb_grid) / sizeof(lb_grid[0]); ++ib) {
        const double b = lb_grid[ib];
        if (!(b > 0.0) || !std::isfinite(b))
          continue;

        // 线性最小二乘：y ≈ a*s1 + c*s2
        // s1 = b / (b + t), s2 = t / (b + t)
        double S11 = 0.0, S12 = 0.0, S22 = 0.0, Sy1 = 0.0, Sy2 = 0.0;
        for (size_t i = 0; i < n; ++i) {
          const double t = T[i];
          const double den = b + t;
          if (!(den > 0.0) || !std::isfinite(den))
            continue;
          const double s1 = b / den;
          const double s2 = t / den;
          const double yi = y[i];
          S11 += s1 * s1;
          S12 += s1 * s2;
          S22 += s2 * s2;
          Sy1 += s1 * yi;
          Sy2 += s2 * yi;
        }
        // 解 2x2: [S11 S12; S12 S22] [a;c] = [Sy1; Sy2]
        const double D = S11 * S22 - S12 * S12;
        if (std::fabs(D) < 1e-18)
          continue;
        const double invD = 1.0 / D;
        const double a = (Sy1 * S22 - S12 * Sy2) * invD;
        const double c = (S11 * Sy2 - S12 * Sy1) * invD;
        if (!std::isfinite(a) || !std::isfinite(c))
          continue;

        // 计算 SSE
        double sse = 0.0;
        for (size_t i = 0; i < n; ++i) {
          const double t = T[i];
          const double den = b + t;
          if (!(den > 0.0))
            continue;
          const double yi_hat = (a * b + c * t) / den;
          const double r = yi_hat - y[i];
          sse += r * r;
        }

        // 记录最优
        if (sse < best_sse) {
          best_sse = sse;
          best_a = a;
          best_b = b;
          best_c = c;
          best_d = d;
        }
      }
    }

    if (!(best_sse < DBL_MAX))
      return false;
    if (!(best_b > 0.0 && best_d > 0.0))
      return false;

    // 写入参数
    auto &p = params();
    p.set_a(static_cast<float>(best_a));
    p.set_b(static_cast<float>(best_b));
    p.set_c(static_cast<float>(best_c));
    p.set_d(static_cast<float>(best_d));

    // if (xmin <= xmax)
    //   set_linear_domain(xmin, xmax);
    return std::isfinite(best_a) && std::isfinite(best_b) &&
           std::isfinite(best_c) && std::isfinite(best_d);
  }

  // 正算：y = (a*b + c*x^d) / (b + x^d)
  double eval_forward(double x) const {
    const auto &p = params();
    const double a = static_cast<double>(p.a());
    const double b = static_cast<double>(p.b());
    const double c = static_cast<double>(p.c());
    const double d = static_cast<double>(p.d());

    if (!(b > 0.0 && d > 0.0))
      return std::numeric_limits<double>::quiet_NaN();
    if (x < 0.0)
      x = 0.0; // 与旧版保持一致的保护
    const double xd = (x <= 0.0) ? 0.0 : std::exp(d * std::log(x));
    const double den = b + xd;
    if (!(den > 0.0))
      return std::numeric_limits<double>::quiet_NaN();
    return (a * b + c * xd) / den;
  }

  // 反算（解析）：x = [ b * (a - y) / (y - c) ]^(1/d)
  double eval_inverse(double y) const {
    const auto &p = params();
    const double a = static_cast<double>(p.a());
    const double b = static_cast<double>(p.b());
    const double c = static_cast<double>(p.c());
    const double d = static_cast<double>(p.d());

    if (!(b > 0.0 && d > 0.0))
      return std::numeric_limits<double>::quiet_NaN();

    const double num = b * (a - y);
    const double den = (y - c);
    if (std::fabs(den) < 1e-15) {
      // y==c → x→+∞，返回上界
      return domain_high();
    }

    const double ratio = num / den;
    if (!(ratio > 0.0) || !std::isfinite(ratio))
      return domain_low(); // 或者
                           // NaN，看你旧版约定；这里与旧版“夹取返回”保持一致

    double x = std::pow(ratio, 1.0 / d);
    if (!std::isfinite(x))
      return std::numeric_limits<double>::quiet_NaN();

    // 夹取到拟合区间
    const double lo = domain_low(), hi = domain_high();
    if (std::isfinite(lo) && x < lo)
      x = lo;
    if (std::isfinite(hi) && x > hi)
      x = hi;
    return x;
  }

  bool format_params(char *out, size_t cap) const {
    char *ptr = out;
    std::size_t remain = cap;
    const auto &p = params();

    // MMF (Morgan-Mercer-Flodin) fit
    if (!detail::append_format(ptr, remain,
                               "MMF: y = %.6g - (%.6g-%.6g)/(1+(%.6g*x)^%.6g)",
                               double(p.a()), double(p.a()), double(p.d()),
                               double(p.b()), double(p.c())))
      return false;

    // Parameters
    if (!detail::append_format(
            ptr, remain, "\nParams: a=%.6g, b=%.6g, c=%.6g, d=%.6g",
            double(p.a()), double(p.b()), double(p.c()), double(p.d())))
      return false;

    return detail::append_format(ptr, remain, "\nDomain: [%.6g, %.6g]",
                                 domain_low(), domain_high());
  }
};

} // namespace calibfit

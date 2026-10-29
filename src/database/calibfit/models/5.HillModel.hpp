// ==== HillModel.hpp ====
#pragma once
#include "../iface/ModelCRTP.hpp"
#include "../core/ModelParameters.hpp"
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>

namespace calibfit {

// 5. 希尔曲线  y = a * x^b / (c^b + x^b)
class HillModel final
    : public ModelCRTP<HillModel, calibfit::FittingAlgo::Hill, core::ParamsHill> {
public:
  size_t min_points() const override { return 3; }
  size_t max_points() const override { return Limits::max_points; }

  bool do_fit(const double *x, const double *y, size_t n) {
    if (!x || !y || n < 3 || n > Limits::max_points)
      return false;

    // 统计 x 域与 y 最大值
    double xmin = DBL_MAX, xmax = -DBL_MAX, ymax = -DBL_MAX;
    for (size_t i = 0; i < n; ++i) {
      if (x[i] > 0.0) {
        xmin = std::min(xmin, x[i]);
        xmax = std::max(xmax, x[i]);
      }
      if (std::isfinite(y[i]))
        ymax = std::max(ymax, y[i]);
    }
    if (!(xmin < xmax) || !(ymax > 0.0))
      return false;

    // 初值（温和且通用）
    double a = std::max(ymax, 1e-6);
    double b = 1.0;
    double c = std::sqrt(xmin * xmax);
    if (!(c > 0.0))
      c = 1.0;

    // LM 参数
    double lambda = 1e-3;
    const int kMaxIter = 50;
    const double kTolRel = 1e-10;
    const double kTolAbs = 1e-12;

    auto model = [](double a, double b, double c, double xi) -> double {
      if (!(xi >= 0.0) || !(a > 0.0) || !(b > 0.0) || !(c > 0.0))
        return std::numeric_limits<double>::quiet_NaN();
      if (xi == 0.0) return 0.0; // Hill zero-concentration limit
      // 稳定式： s = 1/(1+exp(b*(ln c - ln x))) ∈ (0,1)
      double t = b * (std::log(c) - std::log(xi));
      t = clamp_value(t, -50.0, 50.0);
      double s = 1.0 / (1.0 + std::exp(t));
      return a * s;
    };

    auto sse_of = [&](double aa, double bb, double cc) -> double {
      double sse = 0.0;
      for (size_t i = 0; i < n; ++i) {
        const double fi = model(aa, bb, cc, x[i]);
        if (!std::isfinite(fi))
          return std::numeric_limits<double>::infinity();
        const double ri = y[i] - fi;
        sse += ri * ri;
      }
      return sse;
    };

    // Initial residual and convergence flag are kept separate.
    bool converged=false;
    // 初始误差
    double sse = sse_of(a, b, c);
    if (!std::isfinite(sse))
      return false;
    if (sse < 1e-24) converged=true;

    // 3x3 解线性方程组（对称正定或近似），简单高斯消元
    auto solve3 = [](double M[3][3], double v[3], double out[3]) -> bool {
      // 拷贝到局部，免得破坏原矩阵
      double A[3][3] = {{M[0][0], M[0][1], M[0][2]},
                        {M[1][0], M[1][1], M[1][2]},
                        {M[2][0], M[2][1], M[2][2]}};
      double bvec[3] = {v[0], v[1], v[2]};
      // 部分选主元消元
      for (int i = 0; i < 3; ++i) {
        int piv = i;
        double maxv = std::fabs(A[i][i]);
        for (int r = i + 1; r < 3; ++r) {
          double vabs = std::fabs(A[r][i]);
          if (vabs > maxv) {
            maxv = vabs;
            piv = r;
          }
        }
        if (maxv < 1e-18)
          return false;
        if (piv != i) {
          for (int c = i; c < 3; ++c)
            std::swap(A[i][c], A[piv][c]);
          std::swap(bvec[i], bvec[piv]);
        }
        double inv = 1.0 / A[i][i];
        for (int c = i; c < 3; ++c)
          A[i][c] *= inv;
        bvec[i] *= inv;
        for (int r = 0; r < 3; ++r)
          if (r != i) {
            double f = A[r][i];
            if (f != 0.0) {
              for (int c2 = i; c2 < 3; ++c2)
                A[r][c2] -= f * A[i][c2];
              bvec[r] -= f * bvec[i];
            }
          }
      }
      out[0] = bvec[0];
      out[1] = bvec[1];
      out[2] = bvec[2];
      return true;
    };

    // 迭代
    for (int it = 0; it < kMaxIter && !converged; ++it) {
      // 累积 J^T J 与 J^T r
      double H[3][3] = {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}}; // 近似海森 J^T J
      double g[3] = {0, 0, 0};                            // 梯度向量 J^T r

      for (size_t i = 0; i < n; ++i) {
        const double xi = x[i], yi = y[i];
        if (!(xi > 0.0))
          continue;

        // 计算 f, s, 以及对 (a,b,c) 的导数
        double t = b * (std::log(c) - std::log(xi));
        t = clamp_value(t, -50.0, 50.0);
        const double et = std::exp(t);
        const double s = 1.0 / (1.0 + et); // s in (0,1)
        const double f = a * s;
        const double r = yi - f;

        // ds/dt = -s(1-s)
        const double s1 = s * (1.0 - s);
        const double dfdA = s;
        const double dfdB = a * (-s1) * (std::log(c) - std::log(xi));
        const double dfdC = a * (-s1) * (b / c);

        // 累积
        const double J[3] = {dfdA, dfdB, dfdC};
        for (int r1 = 0; r1 < 3; ++r1) {
          g[r1] += J[r1] * r;
          for (int c1 = 0; c1 < 3; ++c1)
            H[r1][c1] += J[r1] * J[c1];
        }
      }

      // LM 阻尼
      H[0][0] += lambda;
      H[1][1] += lambda;
      H[2][2] += lambda;

      // 解 H * dp = g
      double dp[3];
      if (!solve3(H, g, dp))
        break;

      // 线搜索/回溯，保证参数正且 SSE 下降
      double step = 1.0;
      bool accepted = false;
      double a_new = a, b_new = b, c_new = c, sse_new = sse;
      for (int ls = 0; ls < 10; ++ls) {
        a_new = a + step * dp[0];
        b_new = b + step * dp[1];
        c_new = c + step * dp[2];
        if (a_new <= 0.0 || b_new <= 0.0 || c_new <= 0.0) {
          step *= 0.5;
          continue;
        }
        sse_new = sse_of(a_new, b_new, c_new);
        if (std::isfinite(sse_new) && sse_new < sse) {
          accepted = true;
          break;
        }
        step *= 0.5;
      }

      if (!accepted) {
        // 加大阻尼，继续
        lambda *= 10.0;
        if (lambda > 1e12)
          break;
        continue;
      }

      // 接受更新
      const double da = std::fabs(a_new - a);
      const double db = std::fabs(b_new - b);
      const double dc = std::fabs(c_new - c);
      a = a_new;
      b = b_new;
      c = c_new;
      sse = sse_new;

      // 调整阻尼（下降就减小）
      lambda = std::max(1e-12, lambda * 0.3);

      // 收敛判据
      if (sse < 1e-24 ||
          (da <= kTolAbs && db <= kTolAbs && dc <= kTolAbs) ||
          (da <= kTolRel * std::max(1.0, std::fabs(a)) &&
           db <= kTolRel * std::max(1.0, std::fabs(b)) &&
           dc <= kTolRel * std::max(1.0, std::fabs(c)))) {
        converged=true;
        break;
      }
    }

    // 写入参数（float 存储前先保护）
    if (!converged || !(a > 0.0 && b > 0.0 && c > 0.0) || !std::isfinite(sse))
      return false;
    auto &p = params();
    CF_PB_SET(p, a, static_cast<float>(a));
    CF_PB_SET(p, b, static_cast<float>(b));
    CF_PB_SET(p, c, static_cast<float>(c));

    // 设置线性域（你的 B 策略：软截断用）
    double pad = 0.01 * (xmax - xmin);
    if (!(pad > 0.0))
      pad = 0.0;
    const double lo = std::max(std::nextafter(0.0, 1.0), xmin - pad);
    const double hi = xmax + pad;
    set_linear_domain(lo, hi);

    return true;
  }

  // 正算：y = a * x^b / (c^b + x^b)
  double eval_forward(double x) const {
    const auto &p = params();
    const double a = static_cast<double>(CF_PB_GET(p, a));
    const double b = static_cast<double>(CF_PB_GET(p, b));
    const double c = static_cast<double>(CF_PB_GET(p, c));
    if (!(a > 0.0 && b > 0.0 && c > 0.0))
      return std::numeric_limits<double>::quiet_NaN();
    if (!(x > 0.0))
      return 0.0;
    const double t = b * (std::log(c) - std::log(x));
    const double tc = clamp_value(t, -50.0, 50.0);
    const double s = 1.0 / (1.0 + std::exp(tc));
    return a * s;
  }

  // 反算：x = c * ( y / (a - y) )^{1/b}
  double eval_inverse(double y) const {
    const auto &p = params();
    double a = static_cast<double>(CF_PB_GET(p, a));
    double b = static_cast<double>(CF_PB_GET(p, b));
    double c = static_cast<double>(CF_PB_GET(p, c));
    if (!(a > 0 && b > 0 && c > 0))
      return std::numeric_limits<double>::quiet_NaN();

    // 工程外推：把 y 贴到 a 内侧，避免 log(0)
    const double eps = std::max(1e-12, 1e-12 * a);
    double yb = y;
    if (yb <= 0.0)
      yb = eps;
    if (yb >= a)
      yb = a - eps;

    double lnratio = std::log(yb) - std::log(a - yb);
    double x = c * std::exp(lnratio / b);
    if (!std::isfinite(x))
      return std::numeric_limits<double>::quiet_NaN();

    // 仅当越界时才截断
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

    if (!detail::append_format(ptr, remain, "Hill [%.6g ~ %.6g]",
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

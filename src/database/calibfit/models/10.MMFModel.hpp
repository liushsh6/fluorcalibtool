// ==== MMFModel.hpp ====
#pragma once
#include "../iface/ModelCRTP.hpp"
#include "../core/ModelParameters.hpp"
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>

namespace calibfit {

// 10. 四参数增长模型： y = (a*b + c*x^d) / (b + x^d)
class MMFModel final
    : public ModelCRTP<MMFModel, calibfit::FittingAlgo::MMF, core::ParamsMMF> {
public:
  size_t min_points() const override { return 4; }
  size_t max_points() const override { return Limits::max_points; }

  // 拟合：Gauss–Newton + LM（4x4，无堆）
  bool do_fit(const double *x, const double *y, size_t n) {
    if (!x || !y || n < 4 || n > Limits::max_points)
      return false;
    // All four model parameters need at least four valid calibrators.
    for (size_t i=0;i<n;++i)
      if (!(x[i]>0.0) || !std::isfinite(y[i])) return false;

    // 收集统计
    double xmin = DBL_MAX, xmax = -DBL_MAX;
    double ylo = 0.0, yhi = 0.0;
    size_t cntlo = 0, cnthi = 0;

    // 仅接受 x>0（需要 ln(x)）
    for (size_t i = 0; i < n; ++i) {
      if (!(x[i] > 0.0) || !std::isfinite(y[i]))
        continue;
      xmin = std::min(xmin, x[i]);
      xmax = std::max(xmax, x[i]);
    }
    if (!(xmin < xmax))
      return false;

    // 估计端点均值（前25%、后25%）
    for (size_t i = 0; i < n; ++i) {
      if (!(x[i] > 0.0) || !std::isfinite(y[i]))
        continue;
      if (x[i] <= xmin + 0.25 * (xmax - xmin)) {
        ylo += y[i];
        ++cntlo;
      }
      if (x[i] >= xmax - 0.25 * (xmax - xmin)) {
        yhi += y[i];
        ++cnthi;
      }
    }
    if (cntlo == 0 || cnthi == 0)
      return false;
    ylo /= (double)cntlo;
    yhi /= (double)cnthi;

    // 初值：a0≈低端，c0≈高端；d0 适中；b0≈x0^d0（用中位x做过渡点）
    double a = ylo;
    double c = yhi;
    if (!std::isfinite(a) || !std::isfinite(c))
      return false;

    // 估计中位 x
    std::array<double, Limits::max_points> Xbuf{};
    size_t m = 0;
    for (size_t i = 0; i < n && m < Limits::max_points; ++i) {
      if (x[i] > 0.0 && std::isfinite(y[i]))
        Xbuf[m++] = x[i];
    }
    if (m < 3)
      return false;
    std::sort(Xbuf.begin(), Xbuf.begin() + m);
    const double xmed = Xbuf[m / 2];

    double d = 1.5;                // 初始陡峭度
    d = clamp_value(d, 1e-3, 10.0); // 合理范围
    double b = std::pow(xmed, d);  // 让 s=0.5 时落在中位附近
    b = std::max(b, 1e-12);

    // 若数据是下降型，(c<a) 也允许；不强制交换，交给 LM 自调
    // LM 参数
    double lambda = 1e-3;
    const int kMaxIter = 100;
    const double kTolAbs = 1e-10;
    const double kTolRel = 1e-10;

    auto model = [](double a, double b, double c, double d,
                    double xi) -> double {
      if (!(xi > 0.0) || !(b > 0.0) || !(d > 0.0))
        return std::numeric_limits<double>::quiet_NaN();
      double lnxi = std::log(xi);
      double u = d * lnxi;            // u = d ln x
      u = clamp_value(u, -50.0, 50.0); // 限幅避免溢出
      double t = std::exp(u);         // t = x^d
      double den = b + t;
      if (!(den > 0.0))
        return std::numeric_limits<double>::quiet_NaN();
      return (a * b + c * t) / den;
    };

    auto sse_of = [&](double aa, double bb, double cc, double dd) -> double {
      double sse = 0.0;
      for (size_t i = 0; i < n; ++i) {
        if (!(x[i] > 0.0) || !std::isfinite(y[i]))
          continue;
        double fi = model(aa, bb, cc, dd, x[i]);
        if (!std::isfinite(fi))
          return std::numeric_limits<double>::infinity();
        double r = y[i] - fi;
        sse += r * r;
      }
      return sse;
    };

    // 4x4 线性方程组解（部分选主元）
    auto solve4 = [](double H[4][4], double g[4], double out[4]) -> bool {
      double A[4][4];
      double bvec[4];
      for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c)
          A[r][c] = H[r][c];
        bvec[r] = g[r];
      }
      for (int i = 0; i < 4; ++i) {
        int piv = i;
        double maxv = std::fabs(A[i][i]);
        for (int r = i + 1; r < 4; ++r) {
          double v = std::fabs(A[r][i]);
          if (v > maxv) {
            maxv = v;
            piv = r;
          }
        }
        if (maxv < 1e-18)
          return false;
        if (piv != i) {
          for (int c = i; c < 4; ++c)
            std::swap(A[i][c], A[piv][c]);
          std::swap(bvec[i], bvec[piv]);
        }
        double inv = 1.0 / A[i][i];
        for (int c = i; c < 4; ++c)
          A[i][c] *= inv;
        bvec[i] *= inv;
        for (int r = 0; r < 4; ++r)
          if (r != i) {
            double f = A[r][i];
            if (f != 0.0) {
              for (int c = i; c < 4; ++c)
                A[r][c] -= f * A[i][c];
              bvec[r] -= f * bvec[i];
            }
          }
      }
      for (int i = 0; i < 4; ++i)
        out[i] = bvec[i];
      return true;
    };

    // 初始误差
    double sse = sse_of(a, b, c, d);
    if (!std::isfinite(sse))
      return false;
    bool converged=sse < 1e-24;
    for (int it = 0; it < kMaxIter && !converged; ++it) {
      // 累积 J^T J 与 J^T r
      double H[4][4] = {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}};
      double g[4] = {0, 0, 0, 0};

      for (size_t i = 0; i < n; ++i) {
        const double xi = x[i], yi = y[i];
        if (!(xi > 0.0) || !std::isfinite(yi))
          continue;

        const double lnxi = std::log(xi);
        double u = d * lnxi;
        u = clamp_value(u, -50.0, 50.0);
        const double t = std::exp(u); // x^d
        const double den = b + t;
        if (!(den > 0.0))
          continue;

        const double fi = (a * b + c * t) / den;
        const double r = yi - fi;

        // s = t/(b+t)
        const double s = t / den;
        const double one_minus_s = 1.0 - s;

        // 导数
        const double dfa = one_minus_s; // ∂y/∂a = b/den = 1 - s
        const double dfc = s;           // ∂y/∂c = t/den = s
        const double dfb =
            (a - c) * (t) /
            (den * den); // ∂y/∂b = (ab+ct)' w.r.t b over quotient  → (a*den -
                         // (ab+ct)*1)/(den^2) = (a(b+t)-(ab+ct))/den^2 = (a t -
                         // c t)/den^2 = (a-c) t/den^2
        const double dfd = (c - a) * (b * t * lnxi) /
                           (den * den); // ∂s/∂d = b t ln x / (b+t)^2

        const double J[4] = {dfa, dfb, dfc, dfd};

        // 累积
        for (int r1 = 0; r1 < 4; ++r1) {
          g[r1] += J[r1] * r;
          for (int c1 = 0; c1 < 4; ++c1)
            H[r1][c1] += J[r1] * J[c1];
        }
      }

      // LM 阻尼
      H[0][0] += lambda;
      H[1][1] += lambda;
      H[2][2] += lambda;
      H[3][3] += lambda;

      // 解更新
      double dp[4];
      if (!solve4(H, g, dp))
        break;

      // 线搜索/约束投影
      double step = 1.0;
      bool accepted = false;
      double a_new = a, b_new = b, c_new = c, d_new = d, sse_new = sse;

      for (int ls = 0; ls < 12; ++ls) {
        a_new = a + step * dp[0];
        b_new = b + step * dp[1];
        c_new = c + step * dp[2];
        d_new = d + step * dp[3];

        // 约束：b>0, d>0；其余允许（可上升或下降）
        if (!(b_new > 1e-12) || !(d_new > 1e-3)) {
          step *= 0.5;
          continue;
        }
        if (d_new > 10.0)
          d_new = 10.0; // 合理上限，避免过陡

        sse_new = sse_of(a_new, b_new, c_new, d_new);
        if (std::isfinite(sse_new) && sse_new < sse) {
          accepted = true;
          break;
        }
        step *= 0.5;
      }

      if (!accepted) {
        lambda *= 10.0;
        if (lambda > 1e12)
          break;
        continue;
      }

      const double da = std::fabs(a_new - a);
      const double db = std::fabs(b_new - b);
      const double dc = std::fabs(c_new - c);
      const double dd = std::fabs(d_new - d);

      a = a_new;
      b = b_new;
      c = c_new;
      d = d_new;
      sse = sse_new;
      lambda = std::max(1e-12, lambda * 0.3);

      if (sse < 1e-24 ||
          (da <= kTolAbs && db <= kTolAbs &&
           dc <= kTolAbs && dd <= kTolAbs) ||
          (da <= kTolRel * std::max(1.0, std::fabs(a)) &&
           db <= kTolRel * std::max(1.0, std::fabs(b)) &&
           dc <= kTolRel * std::max(1.0, std::fabs(c)) &&
           dd <= kTolRel * std::max(1.0, std::fabs(d)))) {
        converged=true;
        break;
      }
    }

    if (!converged || !(b > 0.0 && d > 0.0) || !std::isfinite(sse))
      return false;

    // 写回参数
    auto &p = params();
    CF_PB_SET(p, a, static_cast<float>(a));
    CF_PB_SET(p, b, static_cast<float>(b));
    CF_PB_SET(p, c, static_cast<float>(c));
    CF_PB_SET(p, d, static_cast<float>(d));

    // 线性域：按样本范围 + 1% padding
    double pad = 0.01 * (xmax - xmin);
    if (!(pad > 0.0))
      pad = 0.0;
    set_linear_domain(std::max(std::nextafter(0.0, 1.0), xmin - pad),
                      xmax + pad);

    return true;
  }

  double eval_forward(double x) const {
    const auto &p = params();
    const double a = static_cast<double>(CF_PB_GET(p, a));
    const double b = static_cast<double>(CF_PB_GET(p, b));
    const double c = static_cast<double>(CF_PB_GET(p, c));
    const double d = static_cast<double>(CF_PB_GET(p, d));
    if (!(x > 0.0) || !(b > 0.0) || !(d > 0.0))
      return std::numeric_limits<double>::quiet_NaN();

    // 只在越界时软截断
    if (std::isfinite(domain_low()) && x < domain_low())
      x = domain_low();
    if (std::isfinite(domain_high()) && x > domain_high())
      x = domain_high();

    double u = d * std::log(x);
    u = clamp_value(u, -50.0, 50.0);
    const double t = std::exp(u); // x^d
    const double den = b + t;
    if (!(den > 0.0))
      return std::numeric_limits<double>::quiet_NaN();
    return (a * b + c * t) / den;
  }

  // 反算： y = (ab + c x^d)/(b + x^d) 得到 x = ( b * (y - a) / (c - y) )^{1/d}
  double eval_inverse(double y) const {
    const auto &p = params();
    const double a = static_cast<double>(CF_PB_GET(p, a));
    const double b = static_cast<double>(CF_PB_GET(p, b));
    const double c = static_cast<double>(CF_PB_GET(p, c));
    const double d = static_cast<double>(CF_PB_GET(p, d));
    if (!(b > 0.0) || !(d > 0.0) ||
        !std::isfinite(a) || !std::isfinite(c) || !std::isfinite(y) ||
        a == c)
      return std::numeric_limits<double>::quiet_NaN();

    // MMF tends to a as x -> 0, and c as x -> infinity.
    // The concentration boundary must follow the response direction.
    const bool increasing = c > a;
    const double loY = std::min(a, c), hiY = std::max(a, c);
    if (y <= loY)
      return increasing ? domain_low() : domain_high();
    if (y >= hiY)
      return increasing ? domain_high() : domain_low();

    const double num = b * (y - a);
    const double den = (c - y);
    if (!(den != 0.0))
      return std::numeric_limits<double>::quiet_NaN();

    const double q = num / den;
    if (!(q > 0.0) || !std::isfinite(q))
      return std::numeric_limits<double>::quiet_NaN();

    const double x = std::exp(std::log(q) / d);
    if (!std::isfinite(x) || !(x > 0.0))
      return std::numeric_limits<double>::quiet_NaN();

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

    if (!detail::append_format(ptr, remain, "MMF [%.6g ~ %.6g]",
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
};

} // namespace calibfit

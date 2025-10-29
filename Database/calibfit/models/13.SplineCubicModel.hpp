// ==== SplineCubicModel.hpp ====
#pragma once
#include "../iface/ModelCRTP.hpp"
#include "../iface/PbAdapters.hpp" // using SplinePbAdapter = GenericPbAdapter<fluor::ParamsSplineCubic>;
#include "../legacy/Scale.h" // GetReferParasVal_Spline(...), calcons_spline_WithLinit(...), PARA

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>

namespace calibfit {

// 13. 三次样条： y = c_i + b_i (x−x_i) + a_i (x−x_i)^2 + R_i (x−x_i)^3
class SplineCubicModel final
    : public ModelCRTP<SplineCubicModel, calibfit::FittingAlgo::SplineCubic,
                       SplinePbAdapter> {
public:
  size_t min_points() const override { return 4; }
  size_t max_points() const override {
    return Limits::max_spline_segments + 1;
  }

  // 拟合流程：排序 + 去重 → 旧求参 → 写入 proto 段（无堆内存）
  bool do_fit(const double *x, const double *y, size_t n) {
    if (!x || !y || n < 3 || n > Limits::max_points)
      return false;

    // 1) 拷贝并升序排序（按 x），随后去重（同 x 仅保留第一项）
    struct XY {
      double x, y;
    };
    std::array<XY, Limits::max_points> pts{};
    for (size_t i = 0; i < n; ++i) {
      pts[i].x = x[i];
      pts[i].y = y[i];
    }
    std::sort(pts.begin(), pts.begin() + n,
              [](const XY &a, const XY &b) { return a.x < b.x; });

    const double eps = 1e-10; // 略放宽，增强鲁棒性
    size_t m = 0;
    for (size_t i = 0; i < n; ++i) {
      if (m == 0 || std::fabs(pts[i].x - pts[m - 1].x) >= eps)
        pts[m++] = pts[i];
    }
    if (m < 3)
      return false;

    const int N = static_cast<int>(m);
    const int SEG = N - 1;
    if (SEG <= 0 || SEG > static_cast<int>(Limits::max_spline_segments))
      return false;

    // 2) 旧接口所需数组：节点 x,y 以及各段 R,a,b,c
    std::array<double, Limits::max_points> xc{}, yc{};
    for (int i = 0; i < N; ++i) {
      xc[size_t(i)] = pts[size_t(i)].x;
      yc[size_t(i)] = pts[size_t(i)].y;
    }
    std::array<double, Limits::max_spline_segments> R{}, A{}, B{}, C{};
    // 备注：旧函数签名为 GetReferParasVal_Spline(n, y[], x[], R[], a[], b[],
    // c[])
    if (!GetReferParasVal_Spline(N, yc.data(), xc.data(), R.data(), A.data(),
                                 B.data(), C.data()))
      return false;

    // 3) 写入 proto：Segment {x0, a, b, c, d}，其中 d = R_i
    auto &p = params();
    p.clear_segs();
    p.mutable_segs()->Reserve(SEG);
    for (int i = 0; i < SEG; ++i) {
      const double x0 = xc[size_t(i)];
      const double ai = A[size_t(i)];
      const double bi = B[size_t(i)];
      const double ci = C[size_t(i)];
      const double di = R[size_t(i)];
      if (!(std::isfinite(x0) && std::isfinite(ai) && std::isfinite(bi) &&
            std::isfinite(ci) && std::isfinite(di)))
        return false;

      fluor::ParamsSplineCubic::Segment seg;
      seg.set_x0(static_cast<float>(x0));
      seg.set_a(static_cast<float>(ai)); // 二次项系数 a_i
      seg.set_b(static_cast<float>(bi)); // 一次项系数 b_i
      seg.set_c(static_cast<float>(ci)); // 常数项   c_i
      seg.set_d(static_cast<float>(di)); // 三次项系数 R_i
      *p.add_segs() = seg;
    }

    // 4) 反算兜底区间（按节点首尾）
    // set_linear_domain(xc.front(), xc[size_t(N - 1)]);
    return true;
  }

  // 正算：段选择 + 三次多项式
  double eval_forward(double x) const {
    LegacyBuffers buf{};
    const int segs = prepare_legacy_buffers(buf);
    if (segs <= 0)
      return std::numeric_limits<double>::quiet_NaN();

    double y = std::numeric_limits<double>::quiet_NaN();
    PARA P{buf.para.data(), segs * 5};
    if (!calNums_spline(P, buf.cons.data(), x, &y))
      return std::numeric_limits<double>::quiet_NaN();
    return y;
  }

  double eval_inverse(double y) const {
    double x = std::numeric_limits<double>::quiet_NaN();
    if (inverse_oldstyle(y, &x))
      return x;
    return 0;
  }

  // 友好参数串
  bool format_params(char *out, size_t cap) const {
    char *ptr = out;
    size_t remain = cap;
    LegacyBuffers buf{};
    const int segs = prepare_legacy_buffers(buf);

    if (!detail::append_format(ptr, remain, "CubicSpline: segments=%d", segs))
      return false;

    for (int i = 0; i < segs; ++i) {
      const double x0 = buf.cons[size_t(i)];
      const double x1 = buf.cons[size_t(i + 1)];
      const double c = buf.para[5 * i + 0];
      const double b = buf.para[5 * i + 1];
      const double a = buf.para[5 * i + 2];
      const double R = buf.para[5 * i + 3];
      // 正确的显示顺序：c（常数）、b（一次）、a（二次）、d=R（三次）
      if (!detail::append_format(
              ptr, remain,
              "\nSeg%d: [%.6g, %.6g] y = %.6g + %.6g*(x-%.6g) + "
              "%.6g*(x-%.6g)^2 + %.6g*(x-%.6g)^3",
              i + 1, x0, x1, c, b, x0, a, x0, R, x0))
        return false;
    }

    if (!detail::append_format(ptr, remain, "\nParams: %d cubic segments",
                               segs))
      return false;

    double lo = domain_low();
    double hi = domain_high();
    if (!std::isfinite(lo) && segs > 0)
      lo = buf.cons[0];
    if (!std::isfinite(hi) && segs > 0)
      hi = buf.cons[size_t(segs)];

    return detail::append_format(ptr, remain, "\nDomain: [%.6g, %.6g]", lo, hi);
  }

private:
  struct LegacyBuffers {
    std::array<double, Limits::max_spline_segments * 5> para{};
    std::array<double, Limits::max_points> cons{};
    std::array<double, Limits::max_points> nums{};
    int segs = 0;
  };

  int prepare_legacy_buffers(LegacyBuffers &buf) const {
    const auto &p = params();
    const int segs = p.segs_size();
    if (segs <= 0)
      return 0;

    buf.segs = segs;
    for (int i = 0; i < segs; ++i) {
      const auto &s = p.segs(i);
      buf.para[5 * i + 0] = double(s.c());
      buf.para[5 * i + 1] = double(s.b());
      buf.para[5 * i + 2] = double(s.a());
      buf.para[5 * i + 3] = double(s.d());
      buf.para[5 * i + 4] = double(s.x0());
      buf.cons[size_t(i)] = buf.para[5 * i + 4];
      buf.nums[size_t(i)] = buf.para[5 * i + 0];
    }

    const double fallback_high = buf.cons[size_t(segs - 1)];
    double high = domain_high();
    if (!std::isfinite(high) || (segs > 0 && high < buf.cons[size_t(segs - 1)]))
      high = fallback_high;
    buf.cons[size_t(segs)] = high;
    if (segs > 0) {
      const int last = segs - 1;
      const double c = buf.para[5 * last + 0];
      const double b = buf.para[5 * last + 1];
      const double a = buf.para[5 * last + 2];
      const double R = buf.para[5 * last + 3];
      const double x0 = buf.para[5 * last + 4];
      const double dx = high - x0;
      buf.nums[size_t(segs)] = c + b * dx + a * dx * dx + R * dx * dx * dx;
    }

    return segs;
  }

  // 复刻旧 SplineModel 的反算：将 proto 段拼成旧式 PARA 与节点数组，调用
  // calcons_spline_WithLinit
  bool inverse_oldstyle(double y, double *out_x) const {
    LegacyBuffers buf{};
    const int segs = prepare_legacy_buffers(buf);
    if (segs <= 0)
      return false;

    PARA P{buf.para.data(), segs * 5};

    double x = 0.0;
    const double xmax = buf.cons[size_t(segs)];
    const bool ok = calcons_spline_WithLinit(P, buf.cons.data(),
                                             buf.nums.data(), &x, y, xmax);
    if (ok && out_x)
      *out_x = x;
    return ok;
  }
};

} // namespace calibfit

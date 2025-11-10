// ==== MultiLineModel.hpp ====
#pragma once
#include "../iface/ModelCRTP.hpp"
#include "../iface/PbAdapters.hpp"
#include <array>
#include <cfloat>
#include <cmath>

namespace calibfit {

// 12. 分段线性  y = k_i x + b_i   (x_i ≤ x < x_{i+1})
class MultiLineModel final
    : public ModelCRTP<MultiLineModel, calibfit::FittingAlgo::MultiLine,
                       MultiLineAdapter> {
public:
  size_t min_points() const override { return 3; }
  size_t max_points() const override {
    return Limits::max_multiline_segments + 1;
  }

  // 拟合：排序 → 去重 → 逐段拟合
  bool do_fit(const double *x, const double *y, size_t n) {
    if (!x || !y || n < 3 || n > Limits::max_points)
      return false;

    // 1) 拷贝到固定容量缓冲（无动态内存）
    struct XY {
      double x;
      double y;
    };
    std::array<XY, Limits::max_points> pts{};
    for (size_t i = 0; i < n; ++i) {
      pts[i].x = x[i];
      pts[i].y = y[i];
    }

    // 2) 按 x 升序排序
    std::sort(pts.begin(), pts.begin() + n,
              [](const XY &a, const XY &b) { return a.x < b.x; });

    // 3) 去重
    size_t m = 0;
    const double eps = 1e-12;
    for (size_t i = 0; i < n; ++i) {
      if (m == 0 || std::fabs(pts[i].x - pts[m - 1].x) >= eps) {
        pts[m++] = pts[i];
      }
    }
    if (m < 3)
      return false;

    // 4) 逐段计算 k,b
    const size_t segCnt = m - 1;
    if (segCnt > Limits::max_multiline_segments)
      return false;

    auto &p = params();
    CF_PB_CLEAR_REPEATED(p, segs);
    CF_PB_RESERVE_REPEATED(p, segs, segCnt);

    for (size_t i = 0; i < segCnt; ++i) {
      const double x0 = pts[i].x, y0 = pts[i].y;
      const double x1 = pts[i + 1].x, y1 = pts[i + 1].y;

      const double dx = x1 - x0;
      if (std::fabs(dx) < eps)
        return false;
      const double k = (y1 - y0) / dx;
      if (std::fabs(k) < eps)
        return false;
      const double b = y0 - k * x0;

      auto *seg = CF_PB_ADD_MESSAGE(p, segs);
      if (!seg)
        return false;
      CF_PB_SET(*seg, x0, static_cast<float>(x0));
      CF_PB_SET(*seg, k, static_cast<float>(k));
      CF_PB_SET(*seg, b, static_cast<float>(b));
    }

    // 记录区间：最低与最高断点（供兜底反算）
    const double xmin = pts.front().x;
    const double xmax = pts[m - 1].x;
    if (!(xmin < xmax))
      return false;

    return true;
  }

  // 正算：定位段，然后 y = k_i x + b_i
  double eval_forward(double x) const {
    const auto &p = params();
    const int segCnt = CF_PB_REPEATED_SIZE(p, segs);
    if (segCnt <= 0)
      return std::numeric_limits<double>::quiet_NaN();

    int idx = 0;
    for (int i = 0; i < segCnt; ++i) {
      if (x >= static_cast<double>(
                   CF_PB_GET(CF_PB_REPEATED_AT(p, segs, i), x0)))
        idx = i;
      else
        break;
    }
    if (idx < 0)
      idx = 0;
    if (idx >= segCnt)
      idx = segCnt - 1;

    const double k =
        static_cast<double>(CF_PB_GET(CF_PB_REPEATED_AT(p, segs, idx), k));
    const double b =
        static_cast<double>(CF_PB_GET(CF_PB_REPEATED_AT(p, segs, idx), b));
    return k * x + b;
  }

  // 反算：段上用 x=(y-b)/k。
  double eval_inverse(double y) const {
    const auto &p = params();
    const int segCnt = CF_PB_REPEATED_SIZE(p, segs);
    if (segCnt <= 0)
      return std::numeric_limits<double>::quiet_NaN();

    // 单调方向
    const bool inc =
        (static_cast<double>(CF_PB_GET(CF_PB_REPEATED_AT(p, segs, 0), k)) >
         0.0);

    // 遍历段，使用端点 y 区间定位
    int seg = -1;
    for (int i = 0; i < segCnt; ++i) {
      const double xL =
          static_cast<double>(CF_PB_GET(CF_PB_REPEATED_AT(p, segs, i), x0));
      const double xR =
          (i + 1 < segCnt)
              ? static_cast<double>(CF_PB_GET(
                    CF_PB_REPEATED_AT(p, segs, i + 1), x0))
              : domain_high();
      const double k =
          static_cast<double>(CF_PB_GET(CF_PB_REPEATED_AT(p, segs, i), k));
      const double b =
          static_cast<double>(CF_PB_GET(CF_PB_REPEATED_AT(p, segs, i), b));
      const double y0 = k * xL + b;
      const double y1 = k * xR + b;

      if (inc) {
        if (y >= std::min(y0, y1) && y <= std::max(y0, y1)) {
          seg = i;
          break;
        }
      } else {
        if (y <= std::max(y0, y1) && y >= std::min(y0, y1)) {
          seg = i;
          break;
        }
      }
    }

    // 越界：按旧版外推策略选首/末段
    if (seg < 0) {
      const double k0 =
          static_cast<double>(CF_PB_GET(CF_PB_REPEATED_AT(p, segs, 0), k));
      const double b0 =
          static_cast<double>(CF_PB_GET(CF_PB_REPEATED_AT(p, segs, 0), b));
      const double y_at_first_break =
          k0 * static_cast<double>(
                   CF_PB_GET(CF_PB_REPEATED_AT(p, segs, 0), x0)) +
          b0;

      if (inc) {
        seg = (y < y_at_first_break) ? 0 : (segCnt - 1);
      } else {
        seg = (y > y_at_first_break) ? 0 : (segCnt - 1);
      }
    }

    const double k =
        static_cast<double>(CF_PB_GET(CF_PB_REPEATED_AT(p, segs, seg), k));
    const double b =
        static_cast<double>(CF_PB_GET(CF_PB_REPEATED_AT(p, segs, seg), b));
    if (std::fabs(k) < 1e-18)
      return std::numeric_limits<double>::quiet_NaN();

    double x = (y - b) / k;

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
    const int segCnt = CF_PB_REPEATED_SIZE(p, segs);

    double lo = domain_low();
    double hi = domain_high();
    if (!std::isfinite(lo) && segCnt > 0)
      lo = double(CF_PB_GET(CF_PB_REPEATED_AT(p, segs, 0), x0));
    if (!std::isfinite(hi) && segCnt > 0)
      hi = double(
          CF_PB_GET(CF_PB_REPEATED_AT(p, segs, segCnt - 1), x0));

    if (!detail::append_format(ptr, remain, "MultiLine [%.6g ~ %.6g]", lo, hi))
      return false;

    for (int i = 0; i < segCnt; ++i) {
      const auto &seg = CF_PB_REPEATED_AT(p, segs, i);
      double x0 = double(CF_PB_GET(seg, x0));
      double x1 =
          (i + 1 < segCnt)
              ? double(CF_PB_GET(CF_PB_REPEATED_AT(p, segs, i + 1), x0))
              : hi;
      if (!std::isfinite(x1))
        x1 = x0;
      if (!detail::append_format(ptr, remain,
                                 "\nseg%d[%.6g, %.6g]: a=%.6g, b=%.6g", i + 1,
                                 x0, x1, double(CF_PB_GET(seg, k)),
                                 double(CF_PB_GET(seg, b))))
        return false;
    }

    return true;
  }
};

} // namespace calibfit

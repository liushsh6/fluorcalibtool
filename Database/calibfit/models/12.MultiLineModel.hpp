// ==== MultiLineModel.hpp ====
#pragma once
#include "../iface/ModelCRTP.hpp"
#include "../iface/PbAdapters.hpp" // 需要 GenericPbAdapter；若未定义别名，请添加：using MultiLinePbAdapter = GenericPbAdapter<fluor::ParamsMultiLine>;
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>

namespace calibfit {

// 若项目公共处尚未定义，可放一行别名：
// using MultiLinePbAdapter = GenericPbAdapter<fluor::ParamsMultiLine>;

// 12. 分段线性  y = k_i x + b_i   (x_i ≤ x < x_{i+1})
class MultiLineModel final
    : public ModelCRTP<MultiLineModel, calibfit::FittingAlgo::MultiLine,
                       MultiLinePbAdapter> {
public:
  size_t min_points() const override { return 3; }
  size_t max_points() const override {
    return Limits::max_multiline_segments + 1;
  }

  // 拟合：排序→去重→逐段拟合→参数落地到 ParamsMultiLine::segs[]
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

    // 2) 按 x 升序排序（仅排序前 n 个元素）
    std::sort(pts.begin(), pts.begin() + n,
              [](const XY &a, const XY &b) { return a.x < b.x; });

    // 3) 去重（与旧版一致：同 x 值保留首个）
    size_t m = 0;
    const double eps = 1e-12;
    for (size_t i = 0; i < n; ++i) {
      if (m == 0 || std::fabs(pts[i].x - pts[m - 1].x) >= eps) {
        pts[m++] = pts[i];
      }
    }
    if (m < 3)
      return false;

    // 4) 逐段计算 k,b，并写入 proto（段数 = m-1）
    const size_t segCnt = m - 1;
    if (segCnt > Limits::max_multiline_segments)
      return false;

    auto &p = params();
    p.clear_segs();
    p.mutable_segs()->Reserve(
        static_cast<int>(segCnt)); // protobuf-lite 可能忽略，但无妨

    for (size_t i = 0; i < segCnt; ++i) {
      const double x0 = pts[i].x, y0 = pts[i].y;
      const double x1 = pts[i + 1].x, y1 = pts[i + 1].y;

      const double dx = x1 - x0;
      if (std::fabs(dx) < eps)
        return false; // 零长度段
      const double k = (y1 - y0) / dx;
      if (std::fabs(k) < eps)
        return false; // 与旧版一致：禁止零斜率段
      const double b = y0 - k * x0;

      fluor::ParamsMultiLine::Segment seg;
      seg.set_x0(static_cast<float>(x0));
      seg.set_k(static_cast<float>(k));
      seg.set_b(static_cast<float>(b));
      *p.add_segs() = seg;
    }

    // 记录区间：最低与最高断点（供兜底反算）
    const double xmin = pts.front().x;
    const double xmax = pts[m - 1].x;
    if (!(xmin < xmax))
      return false;
    // set_linear_domain(xmin, xmax);

    return true;
  }

  // 正算：定位段（找最大的 i 使得 x ≥ x0[i]；超界则夹到两端），然后 y = k_i x +
  // b_i
  double eval_forward(double x) const {
    const auto &p = params();
    const int segCnt = p.segs_size();
    if (segCnt <= 0)
      return std::numeric_limits<double>::quiet_NaN();

    int idx = 0;
    // 在已排序的 x0 上做线性扫描（段数很小）；若你希望可改为二分
    for (int i = 0; i < segCnt; ++i) {
      if (x >= static_cast<double>(p.segs(i).x0()))
        idx = i;
      else
        break;
    }
    if (idx < 0)
      idx = 0;
    if (idx >= segCnt)
      idx = segCnt - 1;

    const double k = static_cast<double>(p.segs(idx).k());
    const double b = static_cast<double>(p.segs(idx).b());
    return k * x + b;
  }

  // 反算：按旧版做法：
  // 1) 根据第一段斜率判断整体单调方向（仅用于选段）；
  // 2) 用段端点的 y 值区间定位段；找不到则按越界外推；最后在段上用 x=(y-b)/k。
  double eval_inverse(double y) const {
    const auto &p = params();
    const int segCnt = p.segs_size();
    if (segCnt <= 0)
      return std::numeric_limits<double>::quiet_NaN();

    // 单调方向（用首段斜率）
    const bool inc = (static_cast<double>(p.segs(0).k()) > 0.0);

    // 遍历段，使用端点 y 区间定位
    int seg = -1;
    for (int i = 0; i < segCnt; ++i) {
      const double xL = static_cast<double>(p.segs(i).x0());
      const double xR = (i + 1 < segCnt)
                            ? static_cast<double>(p.segs(i + 1).x0())
                            : domain_high(); // 最后一段的右端用拟合上界
      const double k = static_cast<double>(p.segs(i).k());
      const double b = static_cast<double>(p.segs(i).b());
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
      const double k0 = static_cast<double>(p.segs(0).k());
      const double b0 = static_cast<double>(p.segs(0).b());
      const double y_at_first_break =
          k0 * static_cast<double>(p.segs(0).x0()) + b0;

      if (inc) {
        seg = (y < y_at_first_break) ? 0 : (segCnt - 1);
      } else {
        seg = (y > y_at_first_break) ? 0 : (segCnt - 1);
      }
    }

    const double k = static_cast<double>(p.segs(seg).k());
    const double b = static_cast<double>(p.segs(seg).b());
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
    const int segCnt = p.segs_size();

    // Multi-line fit with segments
    if (!detail::append_format(ptr, remain, "MultiLine: segments=%d", segCnt))
      return false;

    for (int i = 0; i < segCnt; ++i) {
      const auto &seg = p.segs(i);
      if (!detail::append_format(
              ptr, remain, "\nSeg%d: y = %.6g*(x-%.6g) + %.6g", i + 1,
              double(seg.k()), double(seg.x0()), double(seg.b())))
        return false;
    }

    // Parameters summary
    if (!detail::append_format(ptr, remain, "\nParams: %d segments", segCnt))
      return false;

    return detail::append_format(ptr, remain, "\nDomain: [%.6g, %.6g]",
                                 domain_low(), domain_high());
  }
};

} // namespace calibfit

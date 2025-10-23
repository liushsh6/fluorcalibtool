// ==== SplineCubicModel.hpp ====
#pragma once
#include "Alg/Scale.h" // 声明: GetReferParasVal_Spline(...)
#include "Iface/ModelCRTP.hpp"
#include "Iface/PbAdapters.hpp" // 需要: using SplinePbAdapter = GenericPbAdapter<fluor::ParamsSplineCubic>;
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>

namespace fitting {

// 13. 样条  y = c_i + b_i (x−x_i) + a_i (x−x_i)^2 + R_i (x−x_i)^3
class SplineCubicModel final
    : public ModelCRTP<SplineCubicModel, calib::FiitingAlgo::SplineCubic,
                       SplinePbAdapter> {
public:
  // 拟合：排序 → 调用旧拟合函数 → 写入 proto 段系数（无堆）
  bool do_fit(const double *x, const double *y, size_t n) {
    if (!x || !y || n < 3 || n > Limits::max_points)
      return false;

    // 1) 将输入拷贝到固定容量缓冲并按 x 升序排序
    struct XY {
      double x;
      double y;
    };
    std::array<XY, Limits::max_points> pts{};
    for (size_t i = 0; i < n; ++i) {
      pts[i].x = x[i];
      pts[i].y = y[i];
    }
    std::sort(pts.begin(), pts.begin() + n,
              [](const XY &a, const XY &b) { return a.x < b.x; });

    // 去重（同 x 取前者）
    const double eps = 1e-12;
    size_t m = 0;
    for (size_t i = 0; i < n; ++i) {
      if (m == 0 || std::fabs(pts[i].x - pts[m - 1].x) >= eps)
        pts[m++] = pts[i];
    }
    if (m < 3)
      return false;

    const int N = static_cast<int>(m);
    const int SEG = N - 1;
    if (SEG > static_cast<int>(Limits::max_spline_segments))
      return false;

    // 2) 准备旧接口需要的数组（R,a,b,c 与节点 x,y）
    std::array<double, Limits::max_points> xc{}, yc{};
    for (int i = 0; i < N; ++i) {
      xc[size_t(i)] = pts[size_t(i)].x;
      yc[size_t(i)] = pts[size_t(i)].y;
    }

    std::array<double, Limits::max_spline_segments> R{}, A{}, B{}, C{};
    // 旧接口：GetReferParasVal_Spline(n, y[], x[], R[], a[], b[], c[])
    if (!GetReferParasVal_Spline(N, yc.data(), xc.data(), R.data(), A.data(),
                                 B.data(), C.data()))
      return false;

    // 3) 写入 proto：Segment {x0, a, b, c, d}，其中 d = R_i
    auto &p = params();
    p.clear_segs();
    p.mutable_segs()->Reserve(SEG);
    for (int i = 0; i < SEG; ++i) {
      fluor::ParamsSplineCubic::Segment seg;
      seg.set_x0(static_cast<float>(xc[size_t(i)]));
      seg.set_a(static_cast<float>(A[size_t(i)])); // a_i
      seg.set_b(static_cast<float>(B[size_t(i)])); // b_i
      seg.set_c(static_cast<float>(C[size_t(i)])); // c_i
      seg.set_d(static_cast<float>(R[size_t(i)])); // R_i
      *p.add_segs() = seg;
    }

    // 4) 设置反算兜底区间
    set_linear_domain(xc.front(), xc[size_t(N - 1)]);
    return true;
  }

  // 正算：按段三次多项式
  double eval_forward(double x) const {
    const auto &p = params();
    const int segs = p.segs_size();
    if (segs <= 0)
      return std::numeric_limits<double>::quiet_NaN();

    // 选择所在段：最大 i 使 x >= x0[i]
    int idx = 0;
    for (int i = 0; i < segs; ++i) {
      const double xi = static_cast<double>(p.segs(i).x0());
      if (x >= xi)
        idx = i;
      else
        break;
    }
    // 最后一段的有效右端是 domain_high()
    const double x0 = static_cast<double>(p.segs(idx).x0());
    const double a = static_cast<double>(p.segs(idx).a());
    const double b = static_cast<double>(p.segs(idx).b());
    const double c = static_cast<double>(p.segs(idx).c());
    const double R = static_cast<double>(p.segs(idx).d());

    const double dx = x - x0;
    // y = c + b*dx + a*dx^2 + R*dx^3
    return c + b * dx + a * dx * dx + R * dx * dx * dx;
  }

  // 不提供解析 inverse；让 CRTP 的二分法兜底求解（在 set_linear_domain
  // 区间上）。 若你更希望完全复用旧的
  // calcons_spline_WithLinit，请告诉我它的头文件与签名， 我可以给出一个“把
  // proto 段参数临时拼成 PARA + 节点数组”的无堆适配实现。
  bool format_params(char *out, size_t cap) const {
    char *ptr = out;
    std::size_t remain = cap;
    const auto &p = params();
    const int segs = p.segs_size();
    if (!detail::append_format(ptr, remain, "spline:segs=%d", segs))
      return false;
    for (int i = 0; i < segs; ++i) {
      const auto &seg = p.segs(i);
      if (!detail::append_format(ptr, remain,
                                 ";s%d{x0=%.6g,a=%.6g,b=%.6g,c=%.6g,d=%.6g}",
                                 i + 1, double(seg.x0()), double(seg.a()),
                                 double(seg.b()), double(seg.c()),
                                 double(seg.d())))
        return false;
    }
    return detail::append_format(ptr, remain, ";domain=[%.6g,%.6g]",
                                 domain_low(), domain_high());
  }
};

} // namespace fitting

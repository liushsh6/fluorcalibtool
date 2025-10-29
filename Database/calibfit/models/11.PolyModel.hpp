// ==== PolyModel.hpp ====
#pragma once
#include "../iface/ModelCRTP.hpp"
#include "../iface/PbAdapters.hpp"
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>

namespace calibfit {

// 11. 多项式  y = Σ a_i x^i
class PolyModel final
    : public ModelCRTP<PolyModel, calibfit::FittingAlgo::Poly, PolyPbAdapter> {
public:
  PolyModel() = default;

  size_t min_points() const override { return 2; }
  size_t max_points() const override { return Limits::max_points; }

  // 拟合：调用旧函数 GetReferParasVal_Poly
  bool do_fit(const double *x, const double *y, size_t n) {
    if (!x || !y)
      return false;
    if (n > Limits::max_points)
      return false;
    if (n < 2)
      return false;

    int degree = static_cast<int>(n) - 1;
    if (degree < 0)
      degree = 0;
    const int max_deg = static_cast<int>(Limits::max_poly_degree);
    if (degree > max_deg)
      degree = max_deg;
    const int m = degree + 1;

    std::array<double, Limits::max_points> xb{}, yb{};
    for (size_t i = 0; i < n; ++i) {
      xb[i] = x[i];
      yb[i] = y[i];
    }

    std::array<double, Limits::max_poly_degree + 1> a{};
    if (!GetReferParasVal_Poly(a.data(), m, xb.data(), yb.data(),
                               static_cast<int>(n))) {
      return false;
    }

    auto &p = params();
    p.set_degree(degree);
    p.clear_a();
    for (int i = 0; i < m; ++i)
      p.add_a(static_cast<float>(a[static_cast<size_t>(i)]));

    double xmin = DBL_MAX, xmax = -DBL_MAX;
    for (size_t i = 0; i < n; ++i) {
      xmin = std::min(xmin, x[i]);
      xmax = std::max(xmax, x[i]);
    }

    return true;
  }

  // 正算：Horner 法
  double eval_forward(double x) const {
    const auto &p = params();
    const int d = p.degree();
    if (d < 0)
      return std::numeric_limits<double>::quiet_NaN();

    const int m = d + 1;
    if (p.a_size() < m)
      return std::numeric_limits<double>::quiet_NaN();

    double y = 0.0;
    for (int i = d; i >= 0; --i) {
      y = y * x + static_cast<double>(p.a(i));
    }
    return y;
  }

  // 反算：调用旧函数 calcons_poly_WithLinit（带区间）
  double eval_inverse(double y) const {
    const auto &p = params();
    const int d = p.degree();
    if (d < 0)
      return std::numeric_limits<double>::quiet_NaN();
    const int m = d + 1;
    if (p.a_size() < m)
      return std::numeric_limits<double>::quiet_NaN();

    std::array<double, Limits::max_poly_degree + 1> a{};
    for (int i = 0; i < m; ++i)
      a[static_cast<size_t>(i)] = static_cast<double>(p.a(i));

    PARA P{a.data(), m}; // 旧定义：{ double* coeffs, int m }

    double x = 0.0;
    calcons_poly_WithLinit(P, &x, y, domain_low(), domain_high());
    return x; // 旧函数内部已处理收敛/夹取
  }

public:
  bool format_params(char *out, size_t cap) const {
    char *ptr = out;
    std::size_t remain = cap;
    const auto &p = params();
    const int deg = p.degree();

    // Polynomial fit
    if (!detail::append_format(ptr, remain, "Polynomial: degree=%d", deg))
      return false;

    // Build polynomial expression
    if (!detail::append_format(ptr, remain, "\nExpression: y = "))
      return false;

    const int coeffs = p.a_size();
    for (int i = 0; i < coeffs; ++i) {
      const double coeff = double(p.a(i));
      if (i == 0) {
        if (!detail::append_format(ptr, remain, "%.6g", coeff))
          return false;
      } else {
        if (coeff >= 0) {
          if (!detail::append_format(ptr, remain, " + %.6g*x^%d", coeff, i))
            return false;
        } else {
          if (!detail::append_format(ptr, remain, " - %.6g*x^%d", -coeff, i))
            return false;
        }
      }
    }

    // Parameters
    if (!detail::append_format(ptr, remain, "\nParams: %d coefficients",
                               coeffs))
      return false;

    return detail::append_format(ptr, remain, "\nDomain: [%.6g, %.6g]",
                                 domain_low(), domain_high());
  }
};

} // namespace calibfit

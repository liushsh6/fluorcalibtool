#pragma once
#include "../iface/ModelCRTP.hpp"
#include "../iface/PbAdapters.hpp" // 若其中还未提供 ExpAdapter，可用下方内联版本
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>

namespace calibfit {

// 3. 指数拟合  y = a * exp(b * x)
class ExpModel final
    : public ModelCRTP<ExpModel, calibfit::FittingAlgo::Exp, ExpAdapter> {
public:
  size_t min_points() const override { return 2; }
  size_t max_points() const override { return Limits::max_points; }

  // 拟合：对 y>0 的样本做对数线性化 L=ln(y)，再最小二乘求 ln(a), b
  bool do_fit(const double *x, const double *y, size_t n) {
    if (!x || !y || n < 2 || n > Limits::max_points)
      return false;

    double Sx = 0.0, SL = 0.0, Sxx = 0.0, SxL = 0.0;
    std::size_t m = 0;

    double xmin = DBL_MAX, xmax = -DBL_MAX;

    for (size_t i = 0; i < n; ++i) {
      const double yi = y[i];
      if (yi > 0.0) {
        const double xi = x[i];
        const double Li = std::log(yi); // ln y
        Sx += xi;
        SL += Li;
        Sxx += xi * xi;
        SxL += xi * Li;
        ++m;

        if (xi < xmin)
          xmin = xi;
        if (xi > xmax)
          xmax = xi;
      }
    }
    if (m < 2)
      return false;

    const double M = static_cast<double>(m);
    const double D = M * Sxx - Sx * Sx;
    if (std::fabs(D) < 1e-15)
      return false; // 奇异

    const double b = (M * SxL - Sx * SL) / D;
    const double ln_a = (SL - b * Sx) / M;
    const double a = std::exp(ln_a);

    if (!(std::isfinite(a) && std::isfinite(b)) || a <= 0.0)
      return false;

    auto &p = params();
    CF_PB_SET(p, a, static_cast<float>(a));
    CF_PB_SET(p, b, static_cast<float>(b));

    return true;
  }

  // 正算：y = a * exp(b*x)
  double eval_forward(double x) const {
    const auto &p = params();
    return static_cast<double>(CF_PB_GET(p, a)) *
           std::exp(static_cast<double>(CF_PB_GET(p, b)) * x);
  }

  // 反算：x = (ln(y/a)) / b
  double eval_inverse(double y) const {
    const auto &p = params();
    const double a = static_cast<double>(CF_PB_GET(p, a));
    const double b = static_cast<double>(CF_PB_GET(p, b));
    if (y <= 0.0 || a <= 0.0 || std::fabs(b) < 1e-18)
      return std::numeric_limits<double>::quiet_NaN();
    const double t = std::log(y / a) / b;
    return std::isfinite(t) ? t : std::numeric_limits<double>::quiet_NaN();
  }

  bool format_params(char *out, size_t cap) const {
    char *ptr = out;
    std::size_t remain = cap;
    const auto &p = params();

    if (!detail::append_format(ptr, remain, "Exponential [%.6g ~ %.6g]",
                               domain_low(), domain_high()))
      return false;
    if (!detail::append_format(ptr, remain, "\na=%.6g",
                               double(CF_PB_GET(p, a))))
      return false;
    if (!detail::append_format(ptr, remain, "\nb=%.6g",
                               double(CF_PB_GET(p, b))))
      return false;
    return true;
  }
};

} // namespace calibfit

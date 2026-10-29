// ==== LogModel.hpp ====
#pragma once
#include "../iface/ModelCRTP.hpp"
#include "../legacy/Scale.h"
#include "../core/ModelParameters.hpp"
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>

namespace calibfit {

class LogModel final
    : public ModelCRTP<LogModel, calibfit::FittingAlgo::Log, core::ParamsLog> {
public:
  size_t min_points() const override { return 2; }
  size_t max_points() const override { return Limits::max_points; }

  bool do_fit(const double *x, const double *y, size_t n) {
    if (!x || !y || n < 2 || n > Limits::max_points)
      return false;

    // 1) 生成 z=ln(x) 并检查域
    std::array<double, Limits::max_points> z{};
    double xmin = DBL_MAX, xmax = -DBL_MAX;
    for (size_t i = 0; i < n; ++i) {
      const double xi = x[i];
      if (!(xi > 0.0))
        return false; // ln要求 x>0
      z[i] = std::log(xi);
      xmin = std::min(xmin, xi);
      xmax = std::max(xmax, xi);
    }

    // 2) 用你的 linefit：y = a + b*z
    std::array<double, 2> ab{{0.0, 0.0}}; // a,b
    if (!linefit(ab.data(), z.data(), y, n))
      return false;

    auto &p = params();
    CF_PB_SET(p, a, static_cast<float>(ab[1]));
    CF_PB_SET(p, b, static_cast<float>(ab[0]));

    return std::isfinite(static_cast<double>(CF_PB_GET(p, a))) &&
           std::isfinite(static_cast<double>(CF_PB_GET(p, b)));
  }

  // 正算：y = a + b*ln(x)
  double eval_forward(double x) const {
    if (!(x > 0.0))
      return std::numeric_limits<double>::quiet_NaN();
    const auto &p = params();
    return static_cast<double>(CF_PB_GET(p, a)) +
           static_cast<double>(CF_PB_GET(p, b)) * std::log(x);
  }

  // 反算：x = exp((y - a)/b)
  double eval_inverse(double y) const {
    const auto &p = params();
    const double a = static_cast<double>(CF_PB_GET(p, a));
    const double b = static_cast<double>(CF_PB_GET(p, b));

    if (std::fabs(b) < 1e-18)
      return std::numeric_limits<double>::quiet_NaN();

    const double ymin = a + b * std::log(domain_low());
    const double ymax = a + b * std::log(domain_high());

    double yc = clamp_value(y, std::min(ymin, ymax), std::max(ymin, ymax));

    const double t = (yc - a) / b;
    if (!std::isfinite(t))
      return std::numeric_limits<double>::quiet_NaN();

    double x = std::exp(t);
    x = clamp_value(x, domain_low(), domain_high());

    return x;
  }

  bool format_params(char *out, size_t cap) const {
    char *ptr = out;
    std::size_t remain = cap;
    const auto &p = params();

    if (!detail::append_format(ptr, remain, "Logarithm [%.6g ~ %.6g]",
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

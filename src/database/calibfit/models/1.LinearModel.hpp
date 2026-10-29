// ==== LinearModel.hpp ====
#pragma once
#include "../iface/ModelCRTP.hpp"
#include "../legacy/Scale.h"
#include "../core/ModelParameters.hpp"
#include <array>
#include <cfloat>
#include <cmath>

namespace calibfit {

class LinearModel final
    : public ModelCRTP<LinearModel, calibfit::FittingAlgo::Linear,
                       core::ParamsLinear> {
public:
  size_t min_points() const override { return 2; }
  size_t max_points() const override { return Limits::max_points; }

  bool do_fit(const double *x, const double *y, size_t n) {
    if (n > Limits::max_points)
      return false;

    std::array<double, 2> ab{{0.0, 0.0}};
    const bool ok = linefit(ab.data(), x, y, n);
    if (!ok)
      return false;
    // A horizontal fit has no unique inverse concentration.
    if (!std::isfinite(ab[0]) || std::abs(ab[0]) <= 1e-14)
      return false;

    auto &p = params();
    CF_PB_SET(p, k, static_cast<float>(ab[0]));
    CF_PB_SET(p, b, static_cast<float>(ab[1]));

    double xmin = x[0], xmax = x[0];
    for (size_t i = 1; i < n; ++i) {
      xmin = std::min(xmin, x[i]);
      xmax = std::max(xmax, x[i]);
    }

    return std::isfinite(CF_PB_GET(p, k)) && std::isfinite(CF_PB_GET(p, b));
  }

  double eval_forward(double x) const {
    const auto &p = params();
    return static_cast<double>(CF_PB_GET(p, k)) * x +
           static_cast<double>(CF_PB_GET(p, b));
  }

  double eval_inverse(double y) const {
    const auto &p = params();
    const double k = static_cast<double>(CF_PB_GET(p, k));
    const double b = static_cast<double>(CF_PB_GET(p, b));
    if (std::fabs(k) < 1e-18)
      return std::numeric_limits<double>::quiet_NaN();
    return (y - b) / k;
  }

  bool format_params(char *out, size_t cap) const {
    char *ptr = out;
    std::size_t remain = cap;
    const auto &p = params();

    if (!detail::append_format(ptr, remain, "Linear [%.6g ~ %.6g]",
                               domain_low(), domain_high()))
      return false;
    if (!detail::append_format(ptr, remain, "\nk=%.6g",
                               double(CF_PB_GET(p, k))))
      return false;
    if (!detail::append_format(ptr, remain, "\nb=%.6g",
                               double(CF_PB_GET(p, b))))
      return false;
    return true;
  }
};

} // namespace calibfit

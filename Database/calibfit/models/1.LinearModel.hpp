// ==== LinearModel.hpp ====
#pragma once
#include "../iface/ModelCRTP.hpp"
#include "../iface/PbAdapters.hpp"
#include <array>
#include <cfloat>
#include <cmath>

namespace calibfit {

class LinearModel final
    : public ModelCRTP<LinearModel, calibfit::FittingAlgo::Linear,
                       LinearPbAdapter> {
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

    auto &p = params();
    p.set_k(static_cast<float>(ab[0]));
    p.set_b(static_cast<float>(ab[1]));

    double xmin = x[0], xmax = x[0];
    for (size_t i = 1; i < n; ++i) {
      xmin = std::min(xmin, x[i]);
      xmax = std::max(xmax, x[i]);
    }
    // set_linear_domain(xmin, xmax);

    return std::isfinite(p.k()) && std::isfinite(p.b());
  }

  double eval_forward(double x) const {
    const auto &p = params();
    return static_cast<double>(p.k()) * x + static_cast<double>(p.b());
  }

  double eval_inverse(double y) const {
    const auto &p = params();
    const double k = static_cast<double>(p.k());
    const double b = static_cast<double>(p.b());
    if (std::fabs(k) < 1e-18)
      return std::numeric_limits<double>::quiet_NaN();
    return (y - b) / k;
  }

  bool format_params(char *out, size_t cap) const {
    char *ptr = out;
    std::size_t remain = cap;
    const auto &p = params();

    // Linear fit: y = kx + b
    if (!detail::append_format(ptr, remain, "Linear: y = %.6gx + %.6g",
                               double(p.k()), double(p.b())))
      return false;

    // Parameters
    if (!detail::append_format(ptr, remain, "\nParams: k=%.6g, b=%.6g",
                               double(p.k()), double(p.b())))
      return false;

    // Domain
    return detail::append_format(ptr, remain, "\nDomain: [%.6g, %.6g]",
                                 domain_low(), domain_high());
  }
};

} // namespace calibfit

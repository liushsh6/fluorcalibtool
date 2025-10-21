// ==== LinearModel.hpp ====
#pragma once
#include "../Calib/PbAdapters.hpp"
#include "../Calib/ModelCRTP.hpp"
#include <cfloat>
#include <cmath>

namespace fitting {

class LinearModel final
    : public ModelCRTP<LinearModel, calib::FiitingAlgo::Linear,
                       LinearPbAdapter> {
public:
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
    set_linear_domain(xmin, xmax);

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
};

} // namespace fitting

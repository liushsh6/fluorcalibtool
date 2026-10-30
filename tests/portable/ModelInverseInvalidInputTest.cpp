#if defined(NDEBUG)
#error "calibfit portable regression tests require active assertions; build Debug"
#endif

#include "database/calibfit/iface/ModelCRTP.hpp"
#include <cassert>
#include <cmath>
#include <limits>

// Purposefully returns its inverse argument unchanged. This catches any
// regression in the common ModelCRTP guard regardless of model-specific logic.
class EchoInverseModel final : public calibfit::ModelCRTP<
    EchoInverseModel, calibfit::FittingAlgo::Linear, calibfit::core::ParamsLinear> {
public:
  bool do_fit(const double*, const double*, std::size_t) { return true; }
  double eval_forward(double x) const { return x; }
  double eval_inverse(double y) const {
    return y==77. ? std::numeric_limits<double>::infinity() : y;
  }
  bool format_params(char*, std::size_t) const { return false; }
};

int main() {
  EchoInverseModel model;
  model.set_linear_domain(1., 100.);
  const double xs[]{1., 2.}, ys[]{1., 2.};
  assert(model.fit(xs,ys,2));
  assert(model.inverse(50.)==50.);
  assert(model.inverse(-100.)==1.);
  assert(model.inverse(1000.)==100.);
  // A finite requested response may produce an overflowing inverse.
  assert(std::isnan(model.inverse(77.)));
  const double nan=std::numeric_limits<double>::quiet_NaN();
  const double inf=std::numeric_limits<double>::infinity();
  assert(std::isnan(model.inverse(nan)));
  assert(std::isnan(model.inverse(inf)));
  assert(std::isnan(model.inverse(-inf)));
}

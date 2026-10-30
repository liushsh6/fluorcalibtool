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
  bool allowFit = true;
  bool do_fit(const double*, const double*, std::size_t) { return allowFit; }
  double eval_forward(double x) const {
    return x == 77. ? std::numeric_limits<double>::infinity() : x;
  }
  double eval_inverse(double y) const {
    return y==77. ? std::numeric_limits<double>::infinity() : y;
  }
  bool format_params(char*, std::size_t) const { return false; }
};

int main() {
  const double probeX[]{1., 2.}, probeY[]{1., 2.};
  EchoInverseModel neverFitted;
  // A malformed or absent parameter buffer must never publish a default fit.
  std::uint8_t nonnullEmpty[1]{};
  assert(!neverFitted.deserialize(nullptr,0));
  assert(!neverFitted.deserialize(nonnullEmpty,0));
  assert(!neverFitted.deserialize(nullptr,1));
  assert(!neverFitted.deserialize(nonnullEmpty,
      calibfit::Limits::max_proto_bytes+1));
  assert(!neverFitted.ready());
  assert(std::isnan(neverFitted.forward(5.)));
  assert(std::isnan(neverFitted.inverse(5.)));
  double ignoredR=0.;
  assert(!neverFitted.calculateDeviationR(probeX,probeY,2,ignoredR));
  std::uint8_t out[32]{};
  std::size_t written=0;
  assert(!neverFitted.serialize(out,sizeof(out),&written));
  neverFitted.allowFit=false;
  assert(!neverFitted.fit(probeX,probeY,2));
  assert(std::isnan(neverFitted.forward(5.)));
  assert(std::isnan(neverFitted.inverse(5.)));

  EchoInverseModel model;
  model.set_linear_domain(1., 100.);
  const double xs[]{1., 2.}, ys[]{1., 2.};
  assert(model.fit(xs,ys,2));
  assert(model.forward(50.)==50.);
  assert(std::isnan(model.forward(77.)));
  assert(std::isnan(model.forward(std::numeric_limits<double>::infinity())));
  assert(model.inverse(50.)==50.);
  model.allowFit=false;
  assert(!model.fit(xs,ys,2));
  assert(model.forward(50.)==50.);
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

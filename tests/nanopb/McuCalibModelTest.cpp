#include "database/calibfit/iface/ModelAdapters.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>

int main() {
  using calibfit::McuModelAdapter;
  using calibfit::FittingAlgo;
  fluor_Fitting fixture{};
  fixture.method=static_cast<int>(FittingAlgo::Linear);
  fixture.which_params=fluor_Fitting_linear_tag;
  fixture.lineMin=0.f;
  fixture.lineMax=200.f;
  fixture.params.linear.k=2.f;
  fixture.params.linear.b=3.f;

  McuModelAdapter m;
  // Reconstruct repeatedly in the same aligned storage; old model must die.
  for (int i=0;i<25;++i) {
    assert(m.createFromProto(fixture));
    assert(std::abs(m.forward(10.)-23.)<1e-8);
    assert(std::abs(m.inverse(23.)-10.)<1e-8);
  }
  fluor_Fitting encoded{};
  assert(m.toProto(encoded));
  assert(encoded.which_params==fluor_Fitting_linear_tag);
  assert(encoded.params.linear.k==2.f);
  assert(encoded.params.linear.b==3.f);

  fluor_Fitting mismatch=fixture;
  mismatch.which_params=fluor_Fitting_log_tag;
  assert(!m.createFromProto(mismatch));
  assert(std::isnan(m.forward(10.)));

  assert(!m.create(FittingAlgo::Linear,nullptr,3));
  assert(m.create(FittingAlgo::Linear,nullptr,0));
  const std::array<double,6> x{{0,10,25,50,100,200}};
  const std::array<double,6> y{{3,23,53,103,203,403}};
  assert(m.fit(FittingAlgo::Linear,
               reinterpret_cast<const uint8_t*>(x.data()),
               reinterpret_cast<const uint8_t*>(y.data()),x.size()));
  assert(std::abs(m.forward(75.)-153.)<1e-4);
  assert(std::abs(m.inverse(153.)-75.)<1e-4);

  // Failed decode must not expose half-initialized coefficients.
  const uint8_t invalid[]{0xff,0xff};
  assert(!m.create(FittingAlgo::Linear,invalid,sizeof(invalid)));
  assert(std::isnan(m.forward(1.)));
  return 0;
}

#if defined(NDEBUG)
#error "calibfit portable regression tests require active assertions; build Debug"
#endif

#include "../../src/database/calibfit/core/FitResult.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <limits>

using calibfit::FittingAlgo;
using calibfit::core::Domain;
using calibfit::core::FitResult;
using calibfit::core::Parameters;

int main() {
  constexpr Domain domain{1.,128.};
  constexpr std::array<double,7> samples{{1.,2.,8.,16.,32.,64.,128.}};
  for (bool descending : {false,true}) {
    for (int scale=0;scale<16;++scale) {
      for (int order=0;order<8;++order) {
        Parameters p{};
        p.scalar_count=4;
        p.scalars[0]=descending?90.f:10.f;
        p.scalars[1]=float(3+scale*5);
        p.scalars[2]=descending?10.f:90.f;
        p.scalars[3]=float(0.6+order*0.25);
        FitResult model;
        assert(FitResult::from_parameters(FittingAlgo::MMF,domain,p,model));
        const double left=model.forward(domain.low);
        const double right=model.forward(domain.high);
        assert(std::isfinite(left)&&std::isfinite(right));
        assert(descending ? left>right : left<right);
        assert(model.inverse_monotone(-1000.)==(descending?domain.high:domain.low));
        assert(model.inverse_monotone(1000.)==(descending?domain.low:domain.high));
        for (double x:samples) {
          const double y=model.forward(x);
          const double recovered=model.inverse_monotone(y);
          assert(std::isfinite(recovered));
          assert(std::abs(recovered-x)<0.001);
        }
        assert(std::isnan(model.inverse_monotone(
            std::numeric_limits<double>::quiet_NaN())));
      }
    }
  }
  // A flat MMF response is not invertible anywhere on the domain.
  Parameters flat{};
  flat.scalar_count=4;
  flat.scalars={{50.f,20.f,50.f,1.f}};
  FitResult model;
  assert(FitResult::from_parameters(FittingAlgo::MMF,domain,flat,model));
  assert(std::isnan(model.inverse_monotone(50.)));
  assert(std::isnan(model.inverse_monotone(40.)));
  assert(std::isnan(model.inverse_monotone(60.)));
}

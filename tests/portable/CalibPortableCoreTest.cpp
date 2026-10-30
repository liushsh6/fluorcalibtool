#if defined(NDEBUG)
#error "calibfit portable regression tests require active assertions; build Debug"
#endif

#include "../../src/database/calibfit/core/Domain.hpp"
#include "../../src/database/calibfit/core/Validation.hpp"
#include "../../src/database/calibfit/core/Metrics.hpp"
#include "../../src/database/calibfit/core/FitResult.hpp"
#include "../../src/database/calibfit/core/ModelParameters.hpp"
#include "../../src/database/calibfit/solvers/Inverse.hpp"
#include <cassert>
#include <cmath>
#include <limits>
#include <type_traits>

int main() {
  using calibfit::core::Domain;
  using calibfit::solvers::inverse_monotone;
  const double nan=std::numeric_limits<double>::quiet_NaN();
  assert((Domain{1,10}.valid()));
  // The Fitting protobuf stores limits as float, not double.
  // Distinct finite doubles can collapse to one float endpoint.
  assert((Domain{10.,30.}.representable_as_float()));
  assert((Domain{10.,10.}.representable_as_float()));
  assert((!Domain{16777216.,16777217.}.representable_as_float()));
  assert((!Domain{1e-50,2e-50}.representable_as_float()));
  assert((!Domain{0.,std::numeric_limits<double>::max()}.representable_as_float()));
  assert((!Domain{-1.,nan}.representable_as_float()));
  assert((!Domain{10,1}.valid()));
  assert((!Domain{nan,10}.valid()));
  assert((Domain{1,10}.clamp(-5.)==1.));
  assert((Domain{1,10}.clamp(100.)==10.));
  const double xs[]{0,1,2,3};
  const double ys[]{10,12,14,16};
  assert(calibfit::core::valid_samples(xs,ys,4,2,16));
  assert(!calibfit::core::valid_samples(xs,ys,1,2,16));
  assert(!calibfit::core::valid_samples(xs,ys,17,2,16));
  assert(!calibfit::core::valid_samples(nullptr,ys,4,2,16));
  const double invalid[]{10,nan,14,16};
  assert(!calibfit::core::valid_samples(xs,invalid,4,2,16));
  const auto up=[](double x){return 3.+2.*x;};
  const auto down=[](double x){return 103.-2.*x;};
  assert(std::abs(inverse_monotone(up,13.,Domain{0,10})-5.)<1e-9);
  assert(std::abs(inverse_monotone(down,93.,Domain{0,10})-5.)<1e-9);
  assert(inverse_monotone(up,-100.,Domain{0,10})==0.);
  assert(inverse_monotone(up,100.,Domain{0,10})==10.);
  assert(inverse_monotone(down,1000.,Domain{0,10})==0.);
  assert(inverse_monotone(down,-1000.,Domain{0,10})==10.);
  assert(std::isnan(inverse_monotone(up,nan,Domain{0,10})));
  assert(std::isnan(inverse_monotone(up,3.,Domain{10,0})));
  assert(std::isnan(inverse_monotone([](double){return 1.;},1.,Domain{0,10})));
  calibfit::core::FitMetrics m;
  assert(calibfit::core::evaluate_metrics(xs,ys,4,
      [](double x){return 10.+2.*x;},m));
  assert(std::abs(m.r2-1.)<1e-12);
  assert(m.rmse<1e-12 && m.mae<1e-12 && m.count==4);
  assert(calibfit::core::evaluate_metrics(xs,ys,4,
      [](double){return -100.;},m));
  assert(m.r2<0.);
  double displayR=nan;
  assert(calibfit::core::deviation_r(xs,ys,4,
      [](double){return -100.;},displayR));
  assert(displayR==0.);
  static_assert(sizeof(calibfit::core::ParamsPoly)<512,"Polynomial coefficients exceed budget");
  static_assert(sizeof(calibfit::core::ParamsSplineCubic)<512,"Spline coefficients exceed budget");
  static_assert(std::is_trivially_copyable<calibfit::core::ParamsLinear>::value,
                "Coefficient type must not require heap allocation");
  calibfit::core::Parameters params;
  params.scalar_count=2; params.scalars[0]=2.f; params.scalars[1]=3.f;
  calibfit::core::FitResult result;
  assert(calibfit::core::FitResult::from_parameters(
      calibfit::FittingAlgo::Linear,Domain{0,100},params,result));
  assert(result.valid());
  assert(result.forward(5.)==13.);
  assert(std::abs(result.inverse_monotone(13.)-5.)<1e-8);
  const auto previous=result.forward(5.);
  params.scalars[0]=std::numeric_limits<float>::quiet_NaN();
  assert(!calibfit::core::FitResult::from_parameters(
      calibfit::FittingAlgo::Linear,Domain{0,100},params,result));
  assert(result.forward(5.)==previous);
  static_assert(sizeof(calibfit::core::FitResult)<768,"MCU value snapshot too large");
  return 0;
}

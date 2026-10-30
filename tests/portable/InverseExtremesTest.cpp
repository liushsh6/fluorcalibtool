#if defined(NDEBUG)
#error "calibfit portable regression tests require active assertions; build Debug"
#endif

#include "../../src/database/calibfit/solvers/Inverse.hpp"
#include "../../src/database/calibfit/solvers/PiecewiseFitMath.hpp"
#include <cassert>
#include <cmath>
#include <limits>

int main() {
  using calibfit::core::Domain;
  using calibfit::solvers::inverse_monotone;
  const double big=std::numeric_limits<double>::max()*0.9;
  const auto linear=[big](double x){return x/big;};
  // Finite endpoints with an overflowing span difference.
  const Domain span{-big,big};
  assert(std::isfinite(linear(span.low)));
  assert(std::isfinite(linear(span.high)));
  assert(inverse_monotone(linear,0.,span)==0.);
  const auto descending=[big](double x){return -x/big;};
  assert(inverse_monotone(descending,0.,span)==0.);
  // An exact midpoint solution must not drift in a later iteration.
  const Domain shifted{-big,big*0.5};
  const double center=shifted.low*0.5+shifted.high*0.5;
  assert(inverse_monotone(linear,linear(center),shifted)==center);
  // Piecewise linear, spline and polynomial inverse code used to contain
  // a second bisection implementation. Keep it equivalent to the common
  // numerical solver even at finite bounds whose difference overflows.
  assert(calibfit::segmented::invert(linear,0.,span.low,span.high)==0.);
  assert(calibfit::segmented::invert(descending,0.,span.low,span.high)==0.);
  assert(calibfit::segmented::invert(linear,3.,span.low,span.high)==span.high);
  assert(calibfit::segmented::invert(descending,3.,span.low,span.high)==span.low);
  assert(calibfit::segmented::invert(linear,linear(center),
                                    shifted.low,shifted.high)==center);
  assert(std::isnan(calibfit::segmented::invert(
      linear,std::numeric_limits<double>::quiet_NaN(),-big,big)));
  assert(std::isnan(calibfit::segmented::invert(
      [](double){return 1.;},1.,0.,10.)));
  for (int i=-20;i<=120;++i) {
    const double y=double(i)/10.;
    const auto up=[](double x){return 3.+2.*x;};
    const auto down=[](double x){return 103.-2.*x;};
    assert(std::abs(calibfit::segmented::invert(up,y,0.,10.)-
                    inverse_monotone(up,y,Domain{0.,10.}))<1e-11);
    assert(std::abs(calibfit::segmented::invert(down,y,0.,10.)-
                    inverse_monotone(down,y,Domain{0.,10.}))<1e-11);
  }
  // Preserve ordinary calibrated-domain behavior.
  assert(std::abs(inverse_monotone([](double x){return 3+2*x;},13.,
                                   Domain{0,10})-5.)<1e-12);
}

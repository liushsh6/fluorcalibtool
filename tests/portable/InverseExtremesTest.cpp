#if defined(NDEBUG)
#error "calibfit portable regression tests require active assertions; build Debug"
#endif

#include "../../src/database/calibfit/solvers/Inverse.hpp"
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
  // Preserve ordinary calibrated-domain behavior.
  assert(std::abs(inverse_monotone([](double x){return 3+2*x;},13.,
                                   Domain{0,10})-5.)<1e-12);
}

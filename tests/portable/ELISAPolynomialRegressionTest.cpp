// Original EXE polynomial fixtures and portable float coefficient contracts.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <new>
#include "database/calibfit/iface/CalibEngine.hpp"
#include "database/calibfit/models/PolyModel.hpp"
#include "database/calibfit/models/SplineCubicModel.hpp"
#include "database/calibfit/codec/ModelCodec.hpp"
namespace {
unsigned allocations = 0;
}
void *operator new(std::size_t n) {
  ++allocations;
  void *p = std::malloc(n);
  if (!p)
    std::abort();
  return p;
}
void *operator new[](std::size_t n) { return ::operator new(n); }
void operator delete(void *p) noexcept { std::free(p); }
void operator delete[](void *p) noexcept { std::free(p); }
namespace calibfit {
namespace codec {
bool encode(const Coefficients &, std::uint8_t *, std::size_t, std::size_t *) {
  return false;
}
bool decode(const std::uint8_t *, std::size_t, Coefficients &) { return false; }
} // namespace codec
} // namespace calibfit
namespace {
using namespace calibfit;
int failures = 0;
void check(bool ok, const char *message) {
  if (!ok) {
    ++failures;
    std::printf("FAILED: %s\n", message);
  }
}
double polynomial(const double *p, unsigned degree, double x) {
  double y = p[degree];
  for (int j = int(degree) - 1; j >= 0; --j)
    y = y * x + p[j];
  return y;
}
void orangeMatchesTheOriginalTruncatedSvdCurve() {
  const double x[] = {118, 484, 664, 1004, 1231, 1372, 1582},
               y[] = {30, 58, 87, 115, 120, 142, 145};
  // Frozen original FitPoly degree5, dispatcher48ca88, default SVD mode.
  // These are a test oracle, not fitting constants in production.
  const double original[] = {.0025665852531125237,   .28836888942838235,
                             -.0006401568742132609,  9.176260111262368e-7,
                             -5.891827937945727e-10, 1.3616392082997792e-13};
  CalibEngine engine, reverse;
  FitOptions options;
  options.degree = 5;
  unsigned before = allocations;
  bool ok = engine.fit(FittingAlgo::Poly, x, y, 7, options);
  check(allocations == before,
        "polynomial compatibility fitting performs no heap allocation");
  check(ok, "Orange fifth-degree original-compatible polynomial fits");
  if (!ok)
    return;
  check(engine.coefficients().degree == 5 &&
            engine.coefficients().segment_count == 1,
        "polynomial compatibility preserves wire degree and single segment");
  check(engine.valid_on_domain(Domain(118, 1582)),
        "Orange stored polynomial is legal on the entire domain");
  double maxResponse = 0, maxInverse = 0;
  for (int i = 0; i <= 1024; ++i) {
    double at = 118 + 1464. * i / 1024., expected = polynomial(original, 5, at),
           actual = engine.forward(at);
    check(std::isfinite(actual), "Orange actual float prediction is finite");
    maxResponse = std::max(maxResponse, std::fabs(actual - expected) / 115.);
    double recovered = engine.inverse(actual);
    check(std::isfinite(recovered), "Orange actual float response inverts");
    maxInverse = std::max(maxInverse, std::fabs(recovered - at) / 1464.);
    double low = 118, high = 1582;
    for (int k = 0; k < 65; ++k) {
      double mid = .5 * (low + high);
      if (polynomial(original, 5, mid) < actual)
        low = mid;
      else
        high = mid;
    }
    double standardX = .5 * (low + high);
    check(std::fabs(recovered - standardX) < 1e-4 * 1464.,
          "Orange inverse agrees with the original forward-derived inverse");
  }
  std::printf("Orange/Poly5 response difference=%.12g roundtrip=%.12g\n",
              maxResponse, maxInverse);
  check(maxResponse < 1e-4,
        "Orange polynomial response matches original within 1e-4 span");
  check(maxInverse < 1e-4,
        "Orange polynomial concentration round trip retains precision");
  double rx[7], ry[7];
  for (int i = 0; i < 7; ++i) {
    rx[6 - i] = x[i];
    ry[6 - i] = y[i];
  }
  check(reverse.fit(FittingAlgo::Poly, rx, ry, 7, options),
        "Orange reversed samples fit");
  for (int i = 0; i < 6; ++i)
    check(engine.coefficients().segments[0].coeffs[i] ==
              reverse.coefficients().segments[0].coeffs[i],
          "polynomial row reversal preserves saved coefficients");
}
void ordinaryExactPolynomialsRemainAccurate() {
  const double p[] = {2, 1, .01, .001, .0001, .00001};
  for (unsigned degree = 2; degree <= 5; ++degree) {
    double x[12], y[12];
    for (int i = 0; i < 12; ++i) {
      x[i] = i + 1;
      y[i] = polynomial(p, degree, x[i]);
    }
    CalibEngine engine;
    FitOptions options;
    options.degree = degree;
    check(engine.fit(FittingAlgo::Poly, x, y, 12, options),
          "ordinary exact polynomial fits");
    for (int i = 0; i < 12; ++i)
      check(std::fabs(engine.forward(x[i]) - y[i]) < 1e-4,
            "ordinary exact polynomial retains response accuracy");
  }
}
void segmentedAndSplineDefinitionsRemainRegressionModels() {
  const double x[] = {0, .5, 1, 1.5, 2, 2.5, 3, 3.5, 4};
  double y[9];
  for (int i = 0; i < 9; ++i)
    y[i] =
        2 + x[i] + .1 * x[i] * x[i] + .2 * std::pow(std::max(0., x[i] - 2), 2);
  const double knot = 2;
  FitOptions options;
  options.knots = &knot;
  options.knot_count = 1;
  CalibEngine engine;
  check(engine.fit(FittingAlgo::Poly, x, y, 9, options),
        "segmented polynomial retains QR regression");
  check(engine.coefficients().segment_count == 2,
        "segmented polynomial keeps the requested knot");
  for (int i = 0; i < 9; ++i)
    check(std::fabs(engine.forward(x[i]) - y[i]) < 1e-5,
          "segmented polynomial actual float response remains exact");
  const SplineCubicModel spline;
  Coefficients c = {};
  FitOptions splineOptions;
  for (int i = 0; i < 9; ++i)
    y[i] = 2 + x[i] + .1 * x[i] * x[i] + .02 * x[i] * x[i] * x[i];
  check(spline.fit(x, y, 9, splineOptions, c),
        "single-segment regression spline remains a complete cubic");
  check(c.degree == 0 && c.segment_count == 1,
        "spline retains its existing wire metadata");
  for (int i = 0; i < 9; ++i)
    check(std::fabs(spline.forward(c, x[i]) - y[i]) < 1e-5,
          "single-segment cubic remains exact");
}
void invalidAndNonmonotoneFitsDoNotOverwriteState() {
  CalibEngine engine;
  FitOptions options;
  const double x[] = {0, 1, 2, 3, 4, 5}, y[] = {2, 5, 8, 11, 14, 17};
  check(engine.fit(FittingAlgo::Linear, x, y, 6, options),
        "previous linear calibration fits");
  const double turning[] = {4, 1, 0, 1, 4, 9};
  check(!engine.fit(FittingAlgo::Poly, x, turning, 6, options),
        "mathematical turning polynomial remains rejected");
  check(engine.forward(1) == 5,
        "rejected polynomial preserves previous calibration");
  const double invalid[] = {2, 3, std::numeric_limits<double>::quiet_NaN(),
                            5, 6, 7};
  check(!engine.fit(FittingAlgo::Poly, x, invalid, 6, options),
        "nonfinite samples remain rejected");
  check(engine.forward(1) == 5,
        "nonfinite polynomial input preserves previous calibration");
}
void expressionPrecisionAndInputBounds() {
  using namespace solvers::elisa_polynomial_precision;
  const Wide increment(std::ldexp(1., -60));
  check((Wide(1) + increment) - Wide(1) == increment,
        "expression arithmetic retains bits below double precision");
  const D stored(Wide(1) + increment);
  check(static_cast<double>(stored) == 1.,
        "each stored scalar remains a rounded double");
  const Wide boundary = rounded(Wide::parts(1., -std::ldexp(1., -64)));
  check(Wide(1) - boundary == Wide(std::ldexp(1., -64)),
        "expression rounding preserves the lower power-of-two binade");
  const double huge[] = {1e200, 2e200, 3e200}, y[] = {1, 2, 3};
  double coefficients[6] = {};
  check(!solvers::elisa_polynomial_fit(huge, y, 3, 2, coefficients),
        "overflowing raw power matrix is rejected before SVD");
  check(!solvers::elisa_polynomial_fit(huge, y, 17, 2, coefficients),
        "SVD rejects point counts above fixed capacity");
  const PolyModel polynomialModel;
  const double x[] = {0, 1, 2, 3, 4, 5, 6, 7, 8};
  FitOptions unsupported;
  unsupported.degree = 6;
  Coefficients result = {};
  check(!polynomialModel.fit_regression(x, x, 9, unsupported, result),
        "public regression entry rejects degrees beyond coefficient capacity");
}
} // namespace
int main() {
  orangeMatchesTheOriginalTruncatedSvdCurve();
  ordinaryExactPolynomialsRemainAccurate();
  segmentedAndSplineDefinitionsRemainRegressionModels();
  invalidAndNonmonotoneFitsDoNotOverwriteState();
  expressionPrecisionAndInputBounds();
  std::printf("ELISA polynomial failures=%d\n", failures);
  return failures ? 1 : 0;
}

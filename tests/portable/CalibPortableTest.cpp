// The shared calibration core alone: no Qt, protobuf or nanopb, built as strict
// C++11 without exceptions or RTTI. Global operator new is counted to prove
// that fitting and evaluating use no heap.
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <limits>

#include "database/calibfit/codec/ModelCodec.hpp"
#include "database/calibfit/iface/CalibEngine.hpp"
#include "database/calibfit/solvers/Dense.hpp"
#include "database/calibfit/solvers/Inverse.hpp"
#include "database/calibfit/solvers/LevenbergMarquardt.hpp"
#include "database/calibfit/solvers/LineFit.hpp"
#include "database/calibfit/solvers/Piecewise.hpp"

static std::size_t g_allocations = 0;

void *operator new(std::size_t size) {
  ++g_allocations;
  void *memory = std::malloc(size ? size : 1);
  if (!memory)
    std::abort();
  return memory;
}
void *operator new[](std::size_t size) { return operator new(size); }
void operator delete(void *memory) noexcept { std::free(memory); }
void operator delete[](void *memory) noexcept { std::free(memory); }

// This test links no wire format.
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

void check(bool condition, const char *what, int algo = 0) {
  if (condition)
    return;
  std::printf("FAILED: %s (algo %d)\n", what, algo);
  ++failures;
}

double straightLine(const double *p, int, double x) { return p[0] + p[1] * x; }

void lineFitOrderIsSlopeThenIntercept() {
  const double x[] = {-2, 0, 1, 3};
  const double y[] = {13, 7, 4, -2};
  double line[2];
  check(solvers::line_fit(line, x, y, 4), "line fit descending samples");
  check(std::fabs(line[0] + 3.0) < 1e-12,
        "lineFitOrderIsSlopeThenIntercept/slope");
  check(std::fabs(line[1] - 7.0) < 1e-12,
        "lineFitOrderIsSlopeThenIntercept/intercept");
}

void logist3PRejectsOrBoundsNonmonotoneSamples() {
  // A non-monotone series is not exactly representable by the positive-c
  // three-parameter logistic. Do not lock in the old c=1e-6 clamp and
  // its highly suboptimal exact coefficients.
  const double x[] = {0, .00005, .08, .44, .73};
  const double y[] = {.04, 10.8, 14.2, 11.3, .055};
  CalibEngine engine;
  const bool fitted = engine.fit(FittingAlgo::Logist3P, x, y, 5, FitOptions());
  if (fitted) {
    const auto &p = engine.coefficients();
    check(p.scalars[0] > 0 && p.scalars[1] > 0 && p.scalars[2] > 0,
          "3P enforces its positive-parameter model");
    double last = engine.forward(x[0]);
    check(std::isfinite(last), "3P nonmonotone first prediction finite");
    for (int i = 1; i < 5; ++i) {
      const double next = engine.forward(x[i]);
      check(std::isfinite(next) && next >= last,
            "3P fitted response is monotone increasing");
      last = next;
    }
  } else {
    check(!engine.ready(), "failed nonmonotone 3P stays unpublished");
  }
}

void solversWork() {
  const double x[] = {0, 1, 2, 3};
  const double y[] = {3, 5, 7, 9};
  double line[2];
  check(solvers::line_fit(line, x, y, 4), "line_fit succeeds");
  check(std::fabs(line[0] - 2) < 1e-12 && std::fabs(line[1] - 3) < 1e-12,
        "line_fit coefficients");

  double parameters[] = {1, 1};
  check(solvers::levenberg_marquardt(straightLine, parameters, 2, x, y, 4),
        "levenberg_marquardt converges");
  check(std::fabs(parameters[0] - 3) < 1e-6, "levenberg_marquardt intercept");

  double identity[] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
  double inverse[16];
  check(solvers::invert4(inverse, identity) && inverse[0] == 1 &&
            inverse[5] == 1,
        "invert4 of the identity");

  const double halfway =
      solvers::invert([](double value) { return 2 * value; }, 5.0, 0.0, 10.0);
  check(std::fabs(halfway - 2.5) < 1e-9, "invert on a line");
}

void fittingFailuresExplainWhyTheyStopped() {
  const double x[] = {1, 2, 3, 4, 5};
  const double y[] = {2, 3, 4, 6, 9};
  CalibEngine engine;
  FitDiagnostics diagnostics;
  check(engine.fit(FittingAlgo::Linear, x, y, 5, FitOptions(), &diagnostics),
        "initial calibration succeeds");
  const double before = engine.forward(3.0);
  const std::size_t allocations = g_allocations;
  const bool logisticFit =
      engine.fit(FittingAlgo::Logist5P, x, y, 5, FitOptions(), &diagnostics);
  if (logisticFit) {
    check(diagnostics.status == FitStatus::Success &&
              std::isfinite(engine.forward(3.0)),
          "5P converged fit publishes finite predictions");
  } else {
    check(diagnostics.status == FitStatus::IterationLimit ||
              diagnostics.status == FitStatus::Stalled ||
              diagnostics.status == FitStatus::NonInvertible ||
              diagnostics.status == FitStatus::NumericalFailure,
          "5P nonconvergence supplies a meaningful diagnostic");
    check(engine.forward(3.0) == before && engine.algo() == FittingAlgo::Linear,
          "unconverged fit preserves the previous calibration");
  }
  check(g_allocations == allocations, "fit diagnostics allocate no heap");

  check(!engine.fit(FittingAlgo::Logist5P, x, y, 4, FitOptions(), &diagnostics),
        "too few observations fail before optimization");
  check(diagnostics.status == FitStatus::InvalidInput &&
            diagnostics.iterations == 0,
        "invalid input clears a previous iteration-limit diagnosis");
  check(engine.fit(FittingAlgo::Linear, x, y, 5, FitOptions(), &diagnostics),
        "a later calibration can succeed");
  check(diagnostics.status == FitStatus::Success && diagnostics.iterations == 0,
        "success clears the previous failure diagnosis");

  double parameters[] = {16, 0, 0, 0, 2};
  auto invalidCurve = +[](const double *, int, double) -> double {
    return std::numeric_limits<double>::quiet_NaN();
  };
  check(!solvers::levenberg_marquardt(invalidCurve, parameters, 5, x, y, 5,
                                      &diagnostics),
        "an undefined initial curve fails");
  check(diagnostics.status == FitStatus::NumericalFailure &&
            diagnostics.iterations == 0,
        "an undefined curve is not reported as iteration exhaustion");
  check(parameters[0] == 16 && parameters[1] == 0 && parameters[4] == 2,
        "failed solver keeps caller parameters");
}

double reference(FittingAlgo algo, double x) {
  const double l = std::log(x);
  switch (algo) {
  case FittingAlgo::Linear:
    return 4. + 1.2 * x;
  case FittingAlgo::Log:
    return 3. + 2. * l;
  case FittingAlgo::Exp:
    return 2. * std::exp(.012 * x);
  case FittingAlgo::Power:
    return 3. * std::pow(x, .6);
  case FittingAlgo::Hill:
    return 160. * std::pow(x, 1.4) / (std::pow(20., 1.4) + std::pow(x, 1.4));
  case FittingAlgo::Logist3P:
    return 180. / (1. + 5. * std::exp(-.045 * x));
  case FittingAlgo::Logist4P:
    return 4. + 146. / (1. + std::pow(x / 20., 1.5));
  case FittingAlgo::Logist5P:
    return 4. + 150. / std::pow(1. + std::pow(x / 20., 1.3), .7);
  case FittingAlgo::Exp5P:
    return 2. + 1.2 * std::exp(.7 * l + .02 * l * l + .002 * l * l * l);
  case FittingAlgo::MMF:
    return (500. + 150. * std::pow(x, 1.2)) / (100. + std::pow(x, 1.2));
  case FittingAlgo::SplineCubic:
    return 3. + 2. * x;
  case FittingAlgo::MultiLine:
    return 4. + x + .5 * (x > 8. ? x - 8. : 0.) + .2 * (x > 32. ? x - 32. : 0.);
  case FittingAlgo::Poly:
    return 2. + .5 * x + .001 * x * x;
  }
  return 0.0;
}

void everyModelFitsWithoutHeap() {
  const double x[] = {1, 2, 4, 8, 16, 32, 64, 128};
  const double knots[] = {8.0, 32.0};
  CalibEngine engine;
  engine.setDomain(1.0, 128.0);
  for (int id = 1; id <= 13; ++id) {
    const FittingAlgo algo = static_cast<FittingAlgo>(id);
    double y[8];
    for (int i = 0; i < 8; ++i)
      y[i] = reference(algo, x[i]);
    FitOptions options;
    if (id >= 11) {
      options.knots = knots;
      options.knot_count = 2;
    }

    const std::size_t before = g_allocations;
    const bool fitted = engine.fit(algo, x, y, 8, options);
    double r2 = 0.0;
    const bool measured = engine.deviationR2(x, y, 8, r2);
    const double forward = engine.forward(10.0);
    const double inverse = engine.inverse(forward);
    check(g_allocations == before, "no heap use", id);

    check(fitted && measured, "fit and R2", id);
    // Logist3P is a linearized approximation, about 0.998 on an exact curve.
    check(r2 > 0.9801, "R2 of an exact curve", id);
    check(std::fabs(inverse - 10.0) < 0.01, "inverse round trip", id);
  }
}

void coefficientOfDetermination() {
  const double x[] = {1, 2, 3}, exact[] = {3, 5, 7};
  const double imperfect[] = {3, 6, 7}, poor[] = {13, 15, 17};
  const double flat[] = {5, 5, 5}, sameX[] = {2, 2, 2};
  CalibEngine engine;
  check(engine.fit(FittingAlgo::Linear, x, exact, 3, FitOptions()),
        "R2 reference fit");
  double r2 = 0;
  check(engine.deviationR2(x, exact, 3, r2) && std::fabs(r2 - 1.0) < 1e-12,
        "perfect R2");
  check(engine.deviationR2(x, imperfect, 3, r2) && std::fabs(r2 - 23.0 / 26.0) < 1e-12,
        "R2 without square root");
  check(engine.deviationR2(sameX, exact, 3, r2) && std::fabs(r2) < 1e-12,
        "zero R2");
  check(engine.deviationR2(x, poor, 3, r2) && std::fabs(r2 + 36.5) < 1e-12,
        "negative R2 is retained");
  check(!engine.deviationR2(x, flat, 3, r2), "constant responses: undefined R2");
  check(!engine.deviationR2(x, exact, 1, r2), "one sample: undefined R2");
}

void hillNativeRegression() {
  // Exact Hill calibrators including the blank and the saturation plateau.
  const double x[] = {0, .5, 1, 2, 5, 8, 10, 20, 40, 80};
  double y[10];
  for (int i = 0; i < 10; ++i)
    y[i] = 140.0 * x[i] * x[i] / (64.0 + x[i] * x[i]);

  CalibEngine fitted;
  const std::size_t before = g_allocations;
  check(fitted.fit(FittingAlgo::Hill, x, y, 10, FitOptions()),
        "native QR LM fits a saturated Hill curve");
  check(g_allocations == before, "native QR LM never allocates memory");
  if (fitted.ready()) {
    const Coefficients &coeff = fitted.coefficients();
    check(std::fabs(coeff.scalars[0] - 140.0) < .3, "Hill plateau parameter");
    check(std::fabs(coeff.scalars[1] - 2.0) < .02, "Hill slope parameter");
    check(std::fabs(coeff.scalars[2] - 8.0) < .03,
          "Hill half-saturation parameter");
    check(std::fabs(fitted.forward(8.0) - 70.0) < .3,
          "Hill forward fit at half saturation");
    check(std::fabs(fitted.inverse(fitted.forward(20.0)) - 20.0) < .05,
          "Hill inverse roundtrip");
  }

  // The same curve in reverse and with concentrations scaled 100x smaller.
  double reversedX[10], reversedY[10];
  for (int i = 0; i < 10; ++i) {
    reversedX[i] = x[9 - i] * .01;
    reversedY[i] = y[9 - i];
  }
  CalibEngine scaled;
  check(scaled.fit(FittingAlgo::Hill, reversedX, reversedY, 10, FitOptions()),
        "Hill row-order and x-scaling invariance");
  if (scaled.ready())
    check(std::fabs(scaled.forward(.08) - 70.0) < .3,
          "Hill rescaled forward fit");

  // Input from the reported failure: non-saturating data may have weakly
  // identifiable asymptote parameters; never emit non-finite predictions.
  const double fieldX[] = {1, 2, 3, 4, 5};
  const double fieldY[] = {22, 33, 55, 88, 111};
  CalibEngine field;
  const bool good =
      field.fit(FittingAlgo::Hill, fieldX, fieldY, 5, FitOptions());
  if (good) {
    double error = 0.0;
    for (int i = 0; i < 5; ++i) {
      const double prediction = field.forward(fieldX[i]);
      check(std::isfinite(prediction), "field Hill predictions finite");
      error += (prediction - fieldY[i]) * (prediction - fieldY[i]);
    }
    check(error < 3000.0, "field Hill improves residual sum of squares");
  } else
    check(!field.ready(), "failed Hill does not publish coefficients");

  const double duplicateX[] = {1, 1, 1, 1, 1};
  check(!field.fit(FittingAlgo::Hill, duplicateX, fieldY, 5, FitOptions()),
        "Hill rejects duplicate x values");
  const double negativeX[] = {-1, 1, 2, 3, 4};
  check(!field.fit(FittingAlgo::Hill, negativeX, fieldY, 5, FitOptions()),
        "Hill rejects negative x values");

  // A physically meaningful Hill with a flat blank and a different slope.
  const double simpleX[] = {0, 1, 2, 4, 8, 16, 32, 64};
  double simpleY[8];
  for (int i = 0; i < 8; ++i) {
    const double v = std::sqrt(simpleX[i]);
    simpleY[i] = simpleX[i] == 0 ? 0.0 : 200.0 * v / (4.0 + v);
  }
  CalibEngine shallow;
  check(shallow.fit(FittingAlgo::Hill, simpleX, simpleY, 8, FitOptions()),
        "Hill supports exponent below one");
  if (shallow.ready())
    check(std::fabs(shallow.forward(16.0) - 100.0) < .5,
          "Hill shallow exponent forward");
}

void invalidMetadataKeepsTheCalibration() {
  const double x[] = {1, 2, 3, 4, 5}, y[] = {3, 5, 7, 9, 11};
  CalibEngine engine;
  check(engine.fit(FittingAlgo::Linear, x, y, 5, FitOptions()),
        "metadata initial fit");
  const double before = engine.forward(10);
  Coefficients c = engine.coefficients();
  c.degree = 255;
  check(!engine.load(FittingAlgo::Linear, c), "scalar degree rejected");
  check(engine.forward(10) == before, "failed metadata load preserves model");
  c = engine.coefficients();
  c.coeff_count = 2;
  check(!engine.load(FittingAlgo::Linear, c), "scalar segment width rejected");
  c = Coefficients();
  c.segment_count = 1;
  c.coeff_count = 2;
  c.degree = 2;
  c.segments[0].coeffs[1] = 1;
  check(!engine.load(FittingAlgo::MultiLine, c),
        "non-poly segment degree rejected");
}

void twentyPointCapacity() {
  static_assert(Limits::max_points == 20, "twenty calibration points");
  double x[21], y[21];
  for (int i = 0; i < 21; ++i) {
    x[i] = i + 1;
    y[i] = 2 * x[i] + 1;
  }
  CalibEngine engine;
  check(engine.fit(FittingAlgo::Linear, x, y, 20, FitOptions()),
        "twenty calibration points accepted");
  check(std::fabs(engine.forward(20) - 41) < 1e-6,
        "twentieth calibration point fitted");
  check(!engine.fit(FittingAlgo::Linear, x, y, 21, FitOptions()),
        "twenty-one calibration points rejected");
}
 
void failedFitsKeepTheCalibration() {
  const double x[] = {1, 2, 3, 4, 5};
  const double y[] = {3, 5, 7, 9, 11};
  CalibEngine engine;
  check(std::isnan(engine.forward(1.0)), "uncalibrated forward is NaN");
  check(engine.fit(FittingAlgo::Linear, x, y, 5, FitOptions()), "valid fit");
  const double before = engine.forward(10.0);

  const double repeated[] = {1, 1, 1, 1, 1};
  check(!engine.fit(FittingAlgo::Linear, repeated, y, 5, FitOptions()),
        "repeated concentrations");
  // MMF needs four points, so this is a failure across algorithms.
  check(!engine.fit(FittingAlgo::MMF, x, y, 3, FitOptions()), "too few points");
  check(engine.forward(10.0) == before, "calibration survives");
  check(engine.algo() == FittingAlgo::Linear, "algorithm survives");
}

} // namespace

int main() {
  lineFitOrderIsSlopeThenIntercept();
  logist3PRejectsOrBoundsNonmonotoneSamples();
  solversWork();
  fittingFailuresExplainWhyTheyStopped();
  everyModelFitsWithoutHeap();
  coefficientOfDetermination();
  hillNativeRegression();
  invalidMetadataKeepsTheCalibration();
  failedFitsKeepTheCalibration();
  twentyPointCapacity();
  std::printf("sizeof(CalibEngine)=%u\n", unsigned(sizeof(CalibEngine)));
  if (!failures)
    std::printf("PASS\n");
  return failures ? 1 : 0;
}

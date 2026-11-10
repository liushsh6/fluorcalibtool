// Shared validation at the engine boundary, without Qt or a wire backend.
#include <cmath>
#include <cstdio>
#include <limits>

#include "database/calibfit/iface/CalibEngine.hpp"
#include "database/calibfit/solvers/Inverse.hpp"
#include "database/calibfit/result/ResultEngine.hpp"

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
    std::printf("FAILED: %s\n", message);
    ++failures;
  }
}
Coefficients turningPolynomial() {
  Coefficients c = {};
  c.segment_count = 1;
  c.coeff_count = 3;
  c.degree = 2;
  c.segments[0].x0 = 0;
  c.segments[0].coeffs[0] = 1;
  c.segments[0].coeffs[1] = -2;
  c.segments[0].coeffs[2] = 1;
  return c; // (x-1)^2
}
void inverseRequiresOneContinuousBranch() {
  CalibEngine e;
  check(e.load(FittingAlgo::Poly, turningPolynomial()),
        "draft polynomial loads");
  e.setDomain(0, 3);
  check(e.forward(3) == 4, "forward remains available for editing");
  check(std::isnan(e.inverse(.5)),
        "turning polynomial cannot be uniquely inverted");
  e.setDomain(1.1, 3);
  check(std::abs(e.inverse(2) - (1 + std::sqrt(2.))) < 1e-8,
        "the same polynomial inverts on a monotone branch");
  e.setDomain(2, 2);
  check(e.inverse(1) == 2, "a finite single-point range remains usable");

  Coefficients c = {};
  c.segment_count = 2;
  c.coeff_count = 2;
  c.segments[0].x0 = 0;
  c.segments[0].coeffs[0] = 1;
  c.segments[1].x0 = 2;
  c.segments[1].coeffs[0] = 1;
  c.segments[1].coeffs[1] = 5;
  check(e.load(FittingAlgo::MultiLine, c), "discontinuous draft still loads");
  e.setDomain(0, 3);
  check(std::isnan(e.inverse(2)),
        "a discontinuous calibration cannot be inverted");
}
void declaredRangeDoesNotPreventDraftFitting() {
  CalibEngine e;
  e.setDomain(0, 100);
  const double x[] = {2, 3, 4}, y[] = {1, 4, 9};
  FitDiagnostics report;
  check(e.fit(FittingAlgo::Poly, x, y, 3, FitOptions(), &report),
        "draft fit validates calibrator interval, not declared extrapolation");
  check(std::abs(e.forward(3) - 4) < 1e-6, "draft coefficients remain usable");
  check(std::isnan(e.inverse(.5)),
        "unsafe declared inverse interval is rejected");
}
void flatFitsDoNotReplaceUsefulCalibrations() {
  CalibEngine e;
  const double x[] = {1, 2, 3, 4}, y[] = {1, 2, 3, 4}, flat[] = {5, 5, 5, 5};
  check(e.fit(FittingAlgo::Linear, x, y, 4, FitOptions()),
        "linear baseline fits");
  check(!e.fit(FittingAlgo::Logist4P, x, flat, 4, FitOptions()),
        "constant fitted logistic has no unique inverse");
  check(e.algo() == FittingAlgo::Linear && std::abs(e.forward(2) - 2) < 1e-6,
        "noninvertible fit preserves the previous calibration");
}
void finiteOutOfRangeResponsesDoNotOverflow() {
  const struct {
    FittingAlgo algo;
    double a, b;
  } cases[] = {{FittingAlgo::Log, 0, 1},
               {FittingAlgo::Exp, 1e-30, 1},
               {FittingAlgo::Power, 1, .5}};
  for (const auto &c : cases) {
    Coefficients p = {};
    const double values[] = {c.a, c.b};
    set_scalars(p, values, 2);
    CalibEngine e;
    e.setDomain(1, 10);
    check(e.load(c.algo, p), "analytical curve loads");
    check(e.inverse(std::numeric_limits<double>::max()) == 10,
          "a finite response above the declared range maps to its endpoint");
  }
}
void onlyTheActiveLinearBranchIsInverted() {
  Coefficients c = {};
  c.segment_count = 2;
  c.coeff_count = 2;
  c.segments[0].x0 = 0;
  c.segments[0].coeffs[0] = -1;
  c.segments[1].x0 = 2;
  c.segments[1].coeffs[0] = 1;
  c.segments[1].coeffs[1] = -4;
  CalibEngine e;
  e.setDomain(2, 4);
  check(e.load(FittingAlgo::MultiLine, c), "folded multiline draft loads");
  check(std::abs(e.inverse(-1) - 3) < 1e-8,
        "a monotone subrange does not select an out-of-range inverse branch");
  e.setDomain(0, 2);
  check(e.inverse(-1) == 1,
        "a range ending at a turning knot uses only the preceding branch");
}
void multilineReferenceBoundariesKeepTheirClassification() {
  const struct {
    float slope, intercept;
    double threshold, response;
  } cases[] = {{1, 0, .3, .3},
               {3, 10, .3, 10.9},
               {3, 10, double(.3f), 10.900000035762787},
               {-3, 10, double(.3f), 9.099999964237213}};
  for (const auto &test : cases) {
    Coefficients c = {};
    c.segment_count = 2;
    c.coeff_count = 2;
    c.segments[1].x0 = .5f;
    for (int i = 0; i < 2; ++i) {
      c.segments[i].coeffs[0] = test.slope;
      c.segments[i].coeffs[1] = test.intercept;
    }
    CalibEngine e;
    e.setDomain(0, 1);
    check(e.load(FittingAlgo::MultiLine, c), "reference boundary curve loads");
    const result::Range ranges[] = {{0, test.threshold, true},
                                    {test.threshold, 1, false}};
    const auto measured = result::evaluate(e, test.response, 0, 1, ranges, 2);
    check(measured.status == result::Status::Valid &&
              measured.matchedRange == 1 && !measured.isNormal,
          "a multiline reference boundary belongs to the following range");
  }
}
void multilineInverseKeepsExtrapolationAndRoundedJoins() {
  Coefficients c = {};
  c.segment_count = 2;
  c.coeff_count = 2;
  c.segments[0].coeffs[0] = 1;
  c.segments[1].x0 = .5f;
  c.segments[1].coeffs[0] = 2;
  c.segments[1].coeffs[1] = -.5f;
  CalibEngine e;
  e.setDomain(-1, 2);
  check(e.load(FittingAlgo::MultiLine, c), "extrapolated multiline loads");
  check(e.inverse(-.5) == -.5 && e.inverse(2.5) == 1.5,
        "first and last multiline segments retain their extrapolated inverse");
  check(e.inverse(-2) == -1 && e.inverse(4) == 2,
        "multiline out-of-range responses retain their endpoint clamps");
  c.segments[1].coeffs[1] = -.49999f;
  check(e.load(FittingAlgo::MultiLine, c), "rounded multiline join loads");
  check(e.valid_on_domain(Domain(-1, 2)) &&
            std::abs(e.inverse(.500005) - .5) < 1e-8,
        "accepted coefficient rounding at a join still inverts to the knot");
}
void stationaryPointsCanStillHaveUniqueInverses() {
  Coefficients c = {};
  c.segment_count = 1;
  c.degree = 3;
  c.coeff_count = 4;
  c.segments[0].coeffs[3] = 1;
  CalibEngine e;
  e.setDomain(-1, 1);
  check(e.load(FittingAlgo::Poly, c), "stationary cubic draft loads");
  check(std::abs(e.inverse(.125) - .5) < 1e-8,
        "an isolated zero derivative does not invalidate x cubed");
  c.degree = 2;
  c.coeff_count = 3;
  c.segments[0].coeffs[3] = 0;
  c.segments[0].coeffs[2] = 1;
  e.setDomain(0, 1);
  check(e.load(FittingAlgo::Poly, c), "stationary quadratic draft loads");
  check(
      std::abs(e.inverse(.25) - .5) < 1e-8,
      "a zero endpoint derivative does not invalidate x squared on positive x");
}
void smallResponseScalesRemainInvertible() {
  const double values[] = {1e-15, 1, 1};
  Coefficients c = {};
  set_scalars(c, values, 3);
  CalibEngine e;
  e.setDomain(0, 10);
  check(e.load(FittingAlgo::Logist3P, c), "small-amplitude logistic loads");
  check(std::abs(e.inverse(e.forward(1)) - 1) < 1e-6,
        "small-amplitude logistic keeps its inverse scale");
}
void nonfiniteInputsRemainDistinctFromArithmeticOverflow() {
  const double values[] = {.5, 0};
  Coefficients c = {};
  set_scalars(c, values, 2);
  CalibEngine e;
  e.setDomain(0, 10);
  check(e.load(FittingAlgo::Linear, c), "linear overflow fixture loads");
  check(std::isnan(e.inverse(std::numeric_limits<double>::infinity())),
        "a nonfinite input response is rejected");
  check(std::isinf(e.inverse(std::numeric_limits<double>::max())),
        "finite-input arithmetic overflow is not disguised by clamping");
}
void invalidCurvesCannotMasqueradeAsRangeOverflow() {
  CalibEngine e;
  e.setDomain(0, 3);
  check(e.load(FittingAlgo::Poly, turningPolynomial()),
        "measurement draft loads");
  const auto measured = result::evaluate(e, 10, 0, 3, nullptr, 0);
  check(measured.status == result::Status::InvalidCurve &&
            std::isnan(measured.concentration),
        "an invalid curve cannot produce an ordinary above-range result");
}
void evaluatorsDoNotIntroduceArtificialPlateaus() {
  const double values[] = {0, 1e22, 100, 10};
  Coefficients c = {};
  set_scalars(c, values, 4);
  CalibEngine e;
  e.setDomain(0, 1000);
  check(e.load(FittingAlgo::MMF, c), "wide-scale MMF loads");
  check(e.forward(1000) > e.forward(150),
        "MMF finite exponents above fifty still change the response");
  check(std::abs(e.inverse(e.forward(150)) - 150) < 1e-4,
        "wide-scale MMF uniquely inverts its finite interior response");

  const double logistic[] = {100, 1, 1};
  set_scalars(c, logistic, 3);
  e.setDomain(-100, 100);
  check(e.load(FittingAlgo::Logist3P, c), "wide-domain logistic loads");
  check(e.forward(-90) < e.forward(-60),
        "logistic evaluation preserves finite low response scales");
  check(std::abs(e.inverse(e.forward(-60)) + 60) < 1e-6,
        "logistic inversion preserves finite low response scales");

  const double tail[] = {-100, 1e22, 0, 10};
  set_scalars(c, tail, 4);
  e.setDomain(0, 1e6);
  check(e.load(FittingAlgo::MMF, c), "MMF zero asymptote loads");
  check(e.forward(1e6) < 0 && std::abs(e.inverse(e.forward(1e4)) - 1e4) < 1e-3,
        "MMF evaluation retains the finite tail near a zero asymptote");

  const double tinyX[] = {100, 0, 1, 0, 0};
  set_scalars(c, tinyX, 5);
  e.setDomain(1e-30, 1e-29);
  check(e.load(FittingAlgo::Logist5P, c), "small-concentration logistic loads");
  check(std::abs(e.inverse(e.forward(5e-30)) / 5e-30 - 1) < 1e-6,
        "logistic inversion uses the same positive-concentration curve as "
        "forward");
}
void invalidBisectionInputsDoNotBecomeEndpoints() {
  const double nan = std::numeric_limits<double>::quiet_NaN();
  auto line = [](double x) { return x; };
  check(std::isnan(solvers::bisect(line, nan, 0, 10, 1)),
        "NaN response is not converted into an endpoint");
  auto undefined = [](double) {
    return std::numeric_limits<double>::quiet_NaN();
  };
  check(std::isnan(solvers::bisect(undefined, 1, 0, 10, 1)),
        "an undefined curve is not converted into an endpoint");
}
} // namespace
int main() {
  inverseRequiresOneContinuousBranch();
  declaredRangeDoesNotPreventDraftFitting();
  flatFitsDoNotReplaceUsefulCalibrations();
  invalidBisectionInputsDoNotBecomeEndpoints();
  finiteOutOfRangeResponsesDoNotOverflow();
  onlyTheActiveLinearBranchIsInverted();
  multilineReferenceBoundariesKeepTheirClassification();
  multilineInverseKeepsExtrapolationAndRoundedJoins();
  stationaryPointsCanStillHaveUniqueInverses();
  smallResponseScalesRemainInvertible();
  nonfiniteInputsRemainDistinctFromArithmeticOverflow();
  invalidCurvesCannotMasqueradeAsRangeOverflow();
  evaluatorsDoNotIntroduceArtificialPlateaus();
  if (!failures)
    std::puts("PASS: shared calibration contracts");
  return failures ? 1 : 0;
}

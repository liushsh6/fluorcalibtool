// Independent standard 5PL formulas, stored-float inverses and fitting gates.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>

#include "database/calibfit/codec/ModelCodec.hpp"
#include "database/calibfit/models/Logist5PModel.hpp"
#include "database/calibfit/solvers/Elisa5Fit.hpp"

namespace {
unsigned allocations = 0;
int failures = 0;
} // namespace
void *operator new(std::size_t n) {
  ++allocations;
  void *p = std::malloc(n ? n : 1);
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
void check(bool value, const char *message) {
  if (!value) {
    ++failures;
    std::printf("FAILED: %s\n", message);
  }
}
double independent(double x, const double *p) {
  if (x == 0)
    return p[1] > 0 ? p[0] : p[3];
  return p[3] + (p[0] - p[3]) / std::pow(1 + std::pow(x / p[2], p[1]), p[4]);
}

void formulaAndInverse() {
  const Logist5PModel model;
  const double parameters[][5] = {{200, 1.3, 5, 4, .6},
                                  {4, 1.3, 5, 200, 2.5},
                                  {200, -1.3, 5, 4, .6},
                                  {4, -1.3, 5, 200, 2.5}};
  for (const auto &p : parameters) {
    Coefficients c = {};
    set_scalars(c, p, 5);
    check(model.valid(c) && model.valid_on_domain(c, Domain(0, 128)),
          "standard 5PL accepts signed B and a continuous zero limit");
    for (int i = 0; i <= 256; ++i) {
      const double x = 128. * i / 256;
      const double expected = independent(x, p), actual = model.forward(c, x);
      check(std::fabs(expected - actual) < 2e-5,
            "standard 5PL formula and wire parameter order");
      check(std::fabs(model.inverse(c, actual, Domain(0, 128)) - x) < 1e-4,
            "signed asymmetric stored 5PL response inverts");
      if (i > 0)
        check(std::fabs(model.inverse(c, actual, Domain()) - x) < 1e-4,
              "unbounded standard 5PL analytic inverse");
    }
    const bool increasing = model.forward(c, 0) < model.forward(c, 128);
    check(model.inverse(c, increasing ? -1e300 : 1e300, Domain(0, 128)) == 0,
          "5PL out-of-range signal chooses low concentration endpoint");
    check(model.inverse(c, increasing ? 1e300 : -1e300, Domain(0, 128)) == 128,
          "5PL out-of-range signal chooses high concentration endpoint");
    check(std::isnan(model.forward(c, -1)),
          "5PL negative concentration undefined");
    check(std::isnan(model.inverse(c, std::numeric_limits<double>::infinity(),
                                   Domain(0, 128))),
          "5PL nonfinite signal cannot invert");
  }
  const double raw[] = {10, 1, 1e-8, 100, .5};
  Coefficients small = {};
  set_scalars(small, raw, 5);
  check(std::fabs(model.forward(small, 5e-8) - independent(5e-8, raw)) < 1e-5,
        "positive sub-1e-7 concentration is evaluated continuously");
  Coefficients invalid = small;
  invalid.scalars[4] = 0;
  check(!model.valid(invalid), "5PL E must be positive");
  invalid = small;
  invalid.scalars[2] = -1;
  check(!model.valid(invalid), "5PL C must be positive");
  invalid = small;
  invalid.scalars[1] = 0;
  check(!model.valid(invalid), "constant 5PL B=0 rejected");
  invalid = small;
  invalid.scalars[3] = invalid.scalars[0];
  check(!model.valid(invalid), "coincident 5PL asymptotes rejected");
}

void exactFits() {
  const double baseX[] = {0, .02, .08, .2, .5, 1, 2, 4, 8, 16, 32, 64, 128};
  const double parameters[][5] = {{5, 1.4, 8, 180, .4},
                                  {200, 1.2, 5, 3, 2.3},
                                  {5, -1.4, 8, 180, .4},
                                  {200, -1.2, 5, 3, 2.3}};
  const double units[] = {1e-6, 1, 1e6};
  const Logist5PModel model;
  for (const auto &p : parameters)
    for (double sx : units) {
      const double sy = 1 / sx;
      double x[13], y[13];
      for (int i = 0; i < 13; ++i) {
        x[i] = baseX[i] * sx;
        y[i] = independent(baseX[i], p) * sy;
      }
      Coefficients fitted = {};
      FitDiagnostics report;
      const unsigned before = allocations;
      const bool ok =
          model.fit_with_diagnostics(x, y, 13, FitOptions(), fitted, report);
      check(allocations == before, "5PL fitting allocates no heap");
      check(ok && report.status == FitStatus::Success,
            "independent asymmetric exact 5PL fits after units conversion");
      if (!ok)
        continue;
      const Domain domain(x[0], x[12]);
      check(model.valid_on_domain(fitted, domain),
            "fitted standard 5PL is invertible across calibration range");
      double largest = 0;
      for (int i = 0; i <= 256; ++i) {
        const double at = 128. * i / 256;
        largest =
            std::max(largest, std::fabs(model.forward(fitted, at * sx) / sy -
                                        independent(at, p)));
        check(std::fabs(model.inverse(fitted, model.forward(fitted, at * sx),
                                      domain) /
                            sx -
                        at) < .0128,
              "actual stored 5PL retains concentration precision");
      }
      if (largest >= .02)
        std::printf("5PL exact B=%g E=%g xunits=%g maxerr=%g\n", p[1], p[4], sx,
                    largest);
      check(largest < .02,
            "5PL dense fitted response recovers independent exact curve");
      if (sx == 1) {
        double rx[13], ry[13];
        for (int i = 0; i < 13; ++i) {
          rx[i] = x[12 - i];
          ry[i] = y[12 - i];
        }
        Coefficients reverse = {};
        check(model.fit(rx, ry, 13, FitOptions(), reverse),
              "5PL reversed row order fits");
        for (int j = 0; j < 5; ++j)
          check(fitted.scalars[j] == reverse.scalars[j],
                "5PL reversed row order preserves coefficients");
      }
    }
}

void measured(const char *name, const double *x, const double *y, std::size_t n,
              double maximumSSE) {
  const Logist5PModel model;
  Coefficients fitted = {};
  FitDiagnostics report;
  check(model.fit_with_diagnostics(x, y, n, FitOptions(), fitted, report),
        "real measurements produce standard 5PL candidate");
  if (report.status != FitStatus::Success)
    return;
  double sse = 0;
  for (std::size_t i = 0; i < n; ++i) {
    const double r = model.forward(fitted, x[i]) - y[i];
    sse += r * r;
  }
  std::printf("standard 5PL %s SSE=%.12g iterations=%u\n", name, sse,
              report.iterations);
  check(sse < maximumSSE,
        "5PL real-data residual below independent 4PL attainable bound");
  check(model.valid_on_domain(fitted, Domain(x[0], x[n - 1])),
        "real 5PL curve remains invertible");
}
void measuredAndFailures() {
  // Pinned public measurements; bounds are loose attainable 4PL residuals
  // (E=1 is an exact subfamily), not a claim of a global 5PL optimum.
  const double dx[] = {.04882812, .1953125, .390625, .78125,
                       1.5625,    3.125,    6.25,    12.5};
  const double dy[] = {.0175, .1225, .2105, .3755, .6115, 1.01, 1.349, 1.72};
  measured("DNase Run1", dx, dy, 8, .002);
  const double vx[] = {.025, .05, .1, .2, .39, .78, 1.56, 3.13};
  const double vy[] = {908, 997, 744, 567, 314, 325, 146, 113};
  measured("Vinclozolin", vx, vy, 8, 25565);
  const Logist5PModel model;
  const double x[] = {0, 1, 2, 3, 4}, flat[] = {2, 2, 2, 2, 2};
  Coefficients state = {};
  state.scalar_count = 1;
  state.scalars[0] = 42;
  FitDiagnostics d;
  check(!model.fit_with_diagnostics(x, flat, 5, FitOptions(), state, d),
        "constant response rejected");
  check(state.scalar_count == 1 && state.scalars[0] == 42,
        "failed 5PL fit preserves output");
  const double duplicates[] = {0, 1, 1, 3, 4}, y[] = {1, 2, 3, 4, 5};
  check(!model.fit(duplicates, y, 5, FitOptions(), state),
        "duplicate 5PL concentrations rejected");
  check(!model.fit(x, y, 4, FitOptions(), state),
        "standard 5PL requires at least five points");
}

void originalExeFormulaFixture() {
  // Executed original ELISACalc Logis3/model14 dispatcher 0x48ca88,
  // automatic initial values, no weights, tolerance .001, 4000 iterations.
  // EXE SHA256 4ed1565a7c4e1b06207532d2f16f4e6d69eb04571f5d80b0b49fc552cf9b9bc1.
  // Only the curve family/parameter order is promised, not its optimizer path.
  const double x[] = {.04882812, .1953125, .390625, .78125,
                      1.5625,    3.125,    6.25,    12.5};
  const double p[] = {2.317556531126907, -1.0061343148614794, 5.035232470885122,
                      -.012794979260196116, .88747985256545};
  const double predicted[] = {.0240211106864652,  .11104580322501996,
                              .20988360781980406, .37610447151239756,
                              .6330425202534556,  .9798110491662662,
                              1.367255429337218,  1.715335955276958};
  const Logist5PModel model;
  Coefficients c = {};
  set_scalars(c, p, 5);
  for (int i = 0; i < 8; ++i) {
    check(std::fabs(model.forward(c, x[i]) - predicted[i]) < 1e-6,
          "stored standard 5PL reproduces original EXE response fixture");
    check(std::fabs(model.inverse(c, predicted[i], Domain(x[0], x[7])) - x[i]) <
              .001,
          "original EXE 5PL signal maps to the same concentration");
  }
}

void originalFitCompatibility() {
  // These original complete-fit outputs distinguish the standard stopping
  // path from a different 5PL solution with slightly lower training SSE but
  // substantially different concentrations between/near calibrators.
  struct Fixture {
    const char *name;
    std::size_t n;
    double x[11], y[11], parameters[5];
  };
  const Fixture fixtures[] = {
      {"Indometh",
       11,
       {.25, .5, .75, 1, 1.25, 2, 3, 4, 5, 6, 8},
       {1.5, .94, .78, .48, .37, .19, .12, .11, .08, .07, .05},
       {2.7394729658142793, .7740063443980716, 30.787703358208184,
        .06739825210554011, 26.3928669393535}},
      {"auxins",
       6,
       {.03125, .0625, .125, .25, .5, 1},
       {1.0666666666666667, .6233333333333334, .30333333333333334, .12,
        .07333333333333333, .04666666666666667},
       {2.9103199280978744, .694789958140816, .42153397160799133,
        .04819861533794501, 6.804818331885775}}};
  const Logist5PModel model;
  for (const Fixture &f : fixtures) {
    solvers::Elisa5Fit standard;
    const solvers::Elisa5Result result = standard.solve(f.x, f.y, f.n);
    check(result.status == 0 && result.iterations > 0,
          "original standard 5PL initializer and Marquardt path succeed");
    Coefficients actual = {};
    FitDiagnostics report;
    check(
        model.fit_with_diagnostics(f.x, f.y, f.n, FitOptions(), actual, report),
        "production 5PL retains a valid original fitting path");
    if (report.status != FitStatus::Success)
      continue;
    const Domain domain(f.x[0], f.x[f.n - 1]);
    const double xspan = domain.high - domain.low;
    const double yspan =
        *std::max_element(f.y, f.y + f.n) - *std::min_element(f.y, f.y + f.n);
    double maxResponse = 0, maxConcentration = 0;
    for (int k = 0; k <= 1024; ++k) {
      const double x = domain.low + xspan * k / 1024.;
      const double expected = independent(x, f.parameters);
      maxResponse = std::max(
          maxResponse, std::fabs(model.forward(actual, x) - expected) / yspan);
      maxConcentration = std::max(
          maxConcentration,
          std::fabs(model.inverse(actual, expected, domain) - x) / xspan);
    }
    std::printf("standard 5PL %s EXE response=%g inverse=%g\n", f.name,
                maxResponse, maxConcentration);
    check(maxResponse < 1e-4,
          "production fitted 5PL response agrees with original EXE");
    check(maxConcentration < 1e-4,
          "production fitted 5PL preserves original same-signal concentration");
  }
  const double x[] = {0, 1, 2, 3, 4}, flat[] = {2, 2, 2, 2, 2};
  solvers::Elisa5Fit invalid;
  check(invalid.solve(x, flat, 5).status != 0,
        "unidentifiable original 5PL initializer is rejected");
}
} // namespace
int main() {
  formulaAndInverse();
  exactFits();
  measuredAndFailures();
  originalExeFormulaFixture();
  originalFitCompatibility();
  std::printf("standard 5PL failures=%d\n", failures);
  return failures ? 1 : 0;
}

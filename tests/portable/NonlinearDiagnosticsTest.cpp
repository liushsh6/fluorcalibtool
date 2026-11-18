// Real nonlinear fits and bounded inverses, without Qt or a wire codec.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <limits>

#include "database/calibfit/codec/ModelCodec.hpp"
#include "database/calibfit/models/HillModel.hpp"
#include "database/calibfit/models/Logist4PModel.hpp"
#include "database/calibfit/models/MMFModel.hpp"
#include "database/calibfit/solvers/LeastSquaresQR.hpp"

// The portable target deliberately links no stored coefficient format.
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
void check(bool value, const char *description) {
  if (!value) {
    std::printf("FAILED: %s\n", description);
    ++failures;
  }
}

void fourParameterLogisticAndMMFAreAlgebraicallyEquivalent() {
  // 4P: (A-D)/(1+(x/C)^B)+D
  // MMF: (a*b+c*x^d)/(b+x^d)
  // For B>0, the same exact function has
  // (a,b,c,d) = (A, C^B, D, B).
  const double A = 12.0, B = 1.4, C = 8.0, D = 170.0;
  Coefficients logistic = {}, mmf = {};
  const double p4[] = {A, B, C, D};
  const double pm[] = {A, std::pow(C, B), D, B};
  set_scalars(logistic, p4, 4);
  set_scalars(mmf, pm, 4);
  const Logist4PModel model4;
  const MMFModel modelM;
  const Domain range(0, 40);
  check(model4.valid_on_domain(logistic, range) &&
            modelM.valid_on_domain(mmf, range),
        "4P and MMF equivalent parameters are invertible on their domain");
  const double probes[] = {0, .1, 1, 2, 4, 8, 16, 32, 40};
  for (double x : probes) {
    const double a = model4.forward(logistic, x);
    const double b = modelM.forward(mmf, x);
    check(std::isfinite(a) && std::isfinite(b) &&
              std::fabs(a - b) <= 1e-5 * std::max(1.0, std::fabs(a)),
          "4P and MMF represent the same response curve");
    if (x > 0 && x < 40) {
      check(std::fabs(model4.inverse(logistic, a, range) - x) < 1e-5,
            "4P equivalent-curve analytic/numeric inverse");
      check(std::fabs(modelM.inverse(mmf, b, range) - x) < 1e-5,
            "MMF equivalent-curve analytic inverse");
    }
  }
}

void mmfOrderDoesNotChangeConvergence() {
  // Original twelve measurements of ChickWeight subject 11.
  // Previously forward order converged in 34 iterations but reversed order
  // stalled at iteration 52, even though least squares is order-invariant.
  const double x[] = {0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 21};
  const double y[] = {43, 51, 63, 84, 112, 139, 168, 177, 182, 184, 181, 175};
  double rx[12], ry[12];
  for (int i = 0; i < 12; ++i) {
    rx[i] = x[11 - i];
    ry[i] = y[11 - i];
  }
  const MMFModel model;
  Coefficients first = {}, reverse = {};
  FitDiagnostics report1, report2;
  const bool fitted = model.fit_with_diagnostics(x, y, 12, FitOptions(),
                                                 first, report1);
  const bool mirrored = model.fit_with_diagnostics(rx, ry, 12, FitOptions(),
                                                   reverse, report2);
  check(fitted && mirrored, "MMF converges for original and reversed rows");
  check(report1.status == report2.status &&
            report1.iterations == report2.iterations,
        "MMF order-independent solver diagnostics");
  if (fitted && mirrored) {
    for (unsigned i = 0; i < 4; ++i)
      check(first.scalars[i] == reverse.scalars[i],
            "MMF row order cannot alter fitted coefficients");
  }
}

void hillOrderDoesNotChangeConvergence() {
  // Real Theoph Subject 11 measurements, including the response peak.
  // Sorting must not discard non-monotone measurements; it only fixes
  // floating-point reduction order during multistart trust-region LM.
  const double x[] = {0, .25, .5, .98, 1.98, 3.6, 5.02,
                      7.03, 9.03, 12.12, 24.08};
  const double y[] = {0, 4.86, 7.24, 8, 6.81, 5.87,
                      5.22, 4.45, 3.62, 2.69, .86};
  double rx[11], ry[11];
  for (int i = 0; i < 11; ++i) {
    rx[i] = x[10 - i];
    ry[i] = y[10 - i];
  }
  const HillModel model;
  Coefficients a = {}, b = {};
  FitDiagnostics first, reversed;
  const bool forwardOk =
      model.fit_with_diagnostics(x, y, 11, FitOptions(), a, first);
  const bool reverseOk =
      model.fit_with_diagnostics(rx, ry, 11, FitOptions(), b, reversed);
  check(forwardOk == reverseOk, "Hill original and reversed rows agree");
  check(first.status == reversed.status &&
            first.iterations == reversed.iterations,
        "Hill reversed samples preserve optimizer diagnostics");
  if (forwardOk && reverseOk) {
    for (unsigned i = 0; i < 3; ++i)
      check(a.scalars[i] == b.scalars[i],
            "Hill reversed samples preserve fitted coefficients");
  }
}

void hillReportsActualWork() {
  const HillModel model;
  const double x[] = {1, 2, 3, 4, 5};
  const double y[] = {22, 33, 55, 88, 111};
  Coefficients c = {};
  FitDiagnostics report;
  check(model.fit_with_diagnostics(x, y, 5, FitOptions(), c, report),
        "Hill finite field samples fit");
  check(report.status == FitStatus::Success && report.iterations > 0,
        "Hill success reports optimizer work");
  check(report.iterations != 200,
        "Hill successful multi-start does not invent an iteration limit");
  check(std::isfinite(model.forward(c, 3)),
        "Hill successful coefficients remain usable");

  const double invalidX[] = {-1, 1, 2, 3, 4};
  check(!model.fit_with_diagnostics(invalidX, y, 5, FitOptions(), c, report),
        "Hill negative concentration fails");
  check(report.status == FitStatus::InvalidInput && report.iterations == 0,
        "Hill input rejection clears previous diagnostics");

  const double extremeY[] = {-std::numeric_limits<double>::max(), 1e-300,
                             1e-300, 1e-300, 1e-300};
  check(!model.fit_with_diagnostics(x, extremeY, 5, FitOptions(), c, report),
        "Hill overflowing residuals fail");
  check(report.status == FitStatus::NumericalFailure && report.iterations == 0,
        "Hill undefined initial residual is a numerical failure");
}

void mmfReportsTheStoppingCondition() {
  const MMFModel model;
  const double x[] = {0, 1, 2, 4, 8, 16};
  const double exhausted[] = {218, -139, -272, 597, -255, -891};
  const double stalled[] = {509, -445, 697, 948, 891, -50};
  Coefficients c = {};
  FitDiagnostics report;
  // These measured-response shapes used to exercise one particular starting
  // point in the old solver. A multistart solver may now converge: diagnostics
  // must describe the actual outcome, rather than preserve the old path.
  for (const double *samples : {exhausted, stalled}) {
    const bool ok = model.fit_with_diagnostics(x, samples, 6, FitOptions(), c, report);
    if (ok) {
      check(report.status == FitStatus::Success && model.valid(c) &&
                std::isfinite(model.forward(c, 4)),
            "MMF convergence publishes finite coefficients and success");
    } else {
      check(report.iterations > 0 &&
                (report.status == FitStatus::IterationLimit ||
                 report.status == FitStatus::Stalled ||
                 report.status == FitStatus::NumericalFailure ||
                 report.status == FitStatus::NonInvertible),
            "MMF failed search reports its actual stopping condition");
    }
  }

  const double invalidX[] = {-1, 1, 2, 4, 8, 16};
  check(!model.fit_with_diagnostics(invalidX, stalled, 6, FitOptions(), c,
                                    report),
        "MMF negative concentration fails");
  check(report.status == FitStatus::InvalidInput && report.iterations == 0,
        "MMF input rejection resets diagnostics");

  const double huge[] = {1e300, -1e300, 1e300, -1e300, 1e300, -1e300};
  check(!model.fit_with_diagnostics(x, huge, 6, FitOptions(), c, report),
        "MMF overflowing objective fails");
  check(report.status == FitStatus::NumericalFailure && report.iterations == 0,
        "MMF overflowing initial objective is a numerical failure");

  const double flat[] = {5, 5, 5, 5, 5, 5};
  check(model.fit_with_diagnostics(x, flat, 6, FitOptions(), c, report),
        "MMF exact initial curve needs no optimization");
  check(report.status == FitStatus::Success && report.iterations == 0,
        "MMF immediate success clears an earlier numerical failure");
}

void qrReportsBudgetAndUnavailableSteps() {
  struct SquareResidual {
    bool operator()(const double p[5], double *r, double (*jac)[5]) const {
      for (int i = 0; i < 3; ++i) {
        r[i] = p[i] * p[i] - 4;
        if (jac) {
          for (int j = 0; j < 5; ++j) jac[i][j] = 0;
          jac[i][i] = 2 * p[i];
        }
      }
      return true;
    }
  };
  double p[5] = {1, 1, 1, 0, 0};
  const auto zero = solvers::least_squares_qr(SquareResidual(), p, 3, 3, 0);
  check(zero.status == solvers::QrLmStatus::MaxIterations &&
            zero.iterations == 0 && zero.cost == 27 && p[0] == 1,
        "QR zero budget reports exhaustion without taking a step");
  const auto one = solvers::least_squares_qr(SquareResidual(), p, 3, 3, 1);
  check(one.status == solvers::QrLmStatus::MaxIterations &&
            one.iterations == 1 && one.cost < zero.cost && one.cost > 0,
        "QR one-step budget reports the performed improving step as exhausted");
  struct PositiveDomainResidual {
    bool operator()(const double value[5], double *r, double (*jac)[5]) const {
      for (int i = 0; i < 3; ++i) {
        if (value[i] < 0) return false;
        r[i] = 1 + value[i];
        if (jac) {
          for (int j = 0; j < 5; ++j) jac[i][j] = 0;
          jac[i][i] = 1;
        }
      }
      return true;
    }
  };
  double boundary[5] = {};
  const auto stalled = solvers::least_squares_qr(
      PositiveDomainResidual(), boundary, 3, 3);
  check(stalled.status == solvers::QrLmStatus::NoProgress &&
            stalled.iterations == 1 && stalled.cost == 3 && boundary[0] == 0,
        "QR rejected trial steps report no progress rather than convergence");
}

void hillClampsResponsesAtTheConfiguredEndpoints() {
  const HillModel model;
  Coefficients c = {};
  const double scalars[] = {100, 1000, 1};
  set_scalars(c, scalars, 3);
  const Domain domain(0, 100);
  check(model.inverse(c, 101, domain) == 100,
        "Hill above-asymptote response returns the exact upper endpoint");
  check(model.inverse(c, -1, domain) == 0,
        "Hill below-blank response returns the exact lower endpoint");

  const double smooth[] = {100, 2, 10};
  set_scalars(c, smooth, 3);
  const Domain narrow(2, 20);
  check(model.inverse(c, 90, narrow) == 20,
        "Hill response above configured range clamps before inversion");
  check(std::fabs(model.inverse(c, 50, narrow) - 10) < 1e-12,
        "Hill response inside configured range uses the analytic inverse");
  check(std::fabs(model.inverse(c, 90, Domain()) - 30) < 1e-12,
        "Hill unspecified range preserves the unbounded analytic inverse");
}

void mmfClampsBeforeAnUnboundedInverseCanOverflow() {
  const MMFModel model;
  Coefficients c = {};
  const double scalars[] = {0, 100, 100, 1};
  set_scalars(c, scalars, 4);
  check(model.inverse(c, 75, Domain(0, 100)) == 100,
        "MMF response above configured range returns the upper endpoint");
  check(model.inverse(c, 50, Domain(0, 100)) == 100,
        "MMF endpoint response returns the endpoint exactly");
  check(std::fabs(model.inverse(c, 75, Domain()) - 300) < 1e-10,
        "MMF unspecified range preserves the unbounded analytic inverse");

  const double steeplyScaled[] = {0, 1e30, 100, .01};
  set_scalars(c, steeplyScaled, 4);
  check(model.inverse(c, 50, Domain(0, 100)) == 100,
        "MMF configured endpoint prevents analytic inverse overflow");

  const double falling[] = {100, 100, 0, 1};
  set_scalars(c, falling, 4);
  check(model.inverse(c, 25, Domain(0, 100)) == 100,
        "MMF decreasing response below range returns the upper endpoint");
}

void mmfChecksItsBoundedInverseAgainstTheStoredForwardCurve() {
  // A real audit exposed cancellation in (y-a)/(c-y) with huge opposite
  // asymptotes. Its log ratio is almost zero, then division by d amplifies
  // the rounding. Validate the response contract even for loaded drafts.
  const MMFModel model;
  Coefficients c = {};
  const double values[] = {1.60391359e13, 1, -1.60391359e13, 2.43934901e-14};
  set_scalars(c, values, 4);
  const Domain domain(.03125, .5);
  check(model.valid_on_domain(c, domain), "cancellation regression curve loads on its domain");
  for (int i = 1; i < 64; ++i) {
    const double x = domain.low + (domain.high - domain.low) * i / 64;
    const double response = model.forward(c, x);
    const double inverse = model.inverse(c, response, domain);
    check(std::isfinite(inverse) &&
              std::fabs(model.forward(c, inverse) - response) < 1e-8,
          "bounded MMF inverse reproduces its stored forward response under cancellation");
  }
  const double steep[] = {3, 1, 93, 2000};
  set_scalars(c, steep, 4);
  const Domain narrow(.99, 1.01);
  const double target = model.forward(c, 1.00012);
  const double recovered = model.inverse(c, target, narrow);
  check(std::fabs(model.forward(c, recovered) - target) < 1e-9,
        "bounded MMF verification retains the more accurate answer for steep curves");
}

void mathematicalDomainsRemainDistinctFromStoredShape() {
  const HillModel hill;
  const MMFModel mmf;
  Coefficients h = {}, m = {};
  const double hillScalars[] = {100, 2, 10};
  const double mmfScalars[] = {0, 100, 100, 1};
  set_scalars(h, hillScalars, 3);
  set_scalars(m, mmfScalars, 4);
  check(hill.valid_on_domain(h, Domain(0, 20)) &&
            mmf.valid_on_domain(m, Domain(0, 20)),
        "nonlinear domains include a blank concentration");
  check(!hill.valid_on_domain(h, Domain(-1, 20)) &&
            !mmf.valid_on_domain(m, Domain(-1, 20)),
        "nonlinear inverse domains reject negative concentrations");
  check(hill.valid_on_domain(h, Domain(10, 10)) &&
            mmf.valid_on_domain(m, Domain(10, 10)),
        "nonlinear models retain a finite singleton domain");
  check(hill.inverse(h, 50, Domain(10, 10)) == 10 &&
            mmf.inverse(m, 50, Domain(10, 10)) == 10,
        "nonlinear singleton inverse returns its only concentration");
  check(!hill.valid_on_domain(h, Domain()) &&
            !mmf.valid_on_domain(m, Domain(20, 10)),
        "a mathematical domain must be configured and ordered");

  m.scalars[2] = m.scalars[0];
  check(mmf.valid(m), "flat MMF remains structurally loadable");
  check(!mmf.valid_on_domain(m, Domain(0, 20)) &&
            std::isnan(mmf.inverse(m, 50, Domain(0, 20))),
        "flat MMF has no unique inverse");
  m.scalars[2] = 100;
  m.scalars[1] = -1;
  check(mmf.valid(m) && !mmf.valid_on_domain(m, Domain(0, 20)),
        "MMF stored shape does not imply a positive denominator");
  m.scalars[1] = 100;
  m.scalars[3] = 0;
  check(mmf.valid(m) && !mmf.valid_on_domain(m, Domain(0, 20)),
        "MMF stored shape does not imply a positive exponent");
}
} // namespace

int main() {
  fourParameterLogisticAndMMFAreAlgebraicallyEquivalent();
  mmfOrderDoesNotChangeConvergence();
  hillOrderDoesNotChangeConvergence();
  hillReportsActualWork();
  mmfReportsTheStoppingCondition();
  qrReportsBudgetAndUnavailableSteps();
  hillClampsResponsesAtTheConfiguredEndpoints();
  mmfClampsBeforeAnUnboundedInverseCanOverflow();
  mmfChecksItsBoundedInverseAgainstTheStoredForwardCurve();
  mathematicalDomainsRemainDistinctFromStoredShape();
  if (!failures)
    std::puts("PASS");
  return failures ? 1 : 0;
}

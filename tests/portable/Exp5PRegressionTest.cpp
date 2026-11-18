// Measured assay regressions for the five-parameter log-polynomial exponential.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <limits>

#include "database/calibfit/codec/ModelCodec.hpp"
#include "database/calibfit/iface/CalibEngine.hpp"

static std::size_t allocations = 0;
void *operator new(std::size_t size) {
  ++allocations;
  void *memory = std::malloc(size ? size : 1);
  if (!memory) std::abort();
  return memory;
}
void *operator new[](std::size_t size) { return operator new(size); }
void operator delete(void *memory) noexcept { std::free(memory); }
void operator delete[](void *memory) noexcept { std::free(memory); }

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
void check(bool accepted, const char *message) {
  if (!accepted) {
    std::printf("FAILED: %s\n", message);
    ++failures;
  }
}

void measuredAssay(const char *name, const double *x, const double *y,
                   const double *feasible, double knownSSE, std::size_t n = 8) {
  // These literal float32 candidates were independently derived, analytically
  // checked for monotonicity and replayed through the production loader. They
  // establish attainable errors, without assuming a global optimum.
  Coefficients reference = {};
  set_scalars(reference, feasible, 5);
  CalibEngine loaded;
  loaded.setDomain(x[0], x[n-1]);
  check(loaded.load(FittingAlgo::Exp5P, reference), "legal assay candidate loads");
  check(loaded.valid_on_domain(Domain(x[0], x[n-1])),
        "independent candidate is invertible across the measurement domain");
  double candidateSSE = 0;
  for (std::size_t i = 0; i < n; ++i) {
    const double error = loaded.forward(x[i]) - y[i];
    candidateSSE += error * error;
  }
  check(std::fabs(candidateSSE - knownSSE) < 1e-8 * (1 + knownSSE),
        "independent candidate SSE reproduces after float32 storage");

  CalibEngine fit;
  FitDiagnostics report;
  const std::size_t allocationsBefore = allocations;
  const bool accepted = fit.fit(FittingAlgo::Exp5P, x, y, n, FitOptions(), &report);
  check(allocations == allocationsBefore,
        "measured Exp5P candidate search allocates no heap");
  check(accepted, "measured assay has a representable Exp5P fit");
  if (!accepted) return;
  double sse = 0;
  for (std::size_t i = 0; i < n; ++i) {
    const double predicted = fit.forward(x[i]);
    const double error = predicted - y[i];
    sse += error * error;
    check(std::isfinite(predicted), "stored assay predictions are finite");
  }
  std::printf("Exp5P %s SSE=%.12g attainable=%.12g baseline=%.12g iterations=%u\n",
              name, sse, candidateSSE, double(fit.coefficients().scalars[4]),
              report.iterations);
  check(sse <= candidateSSE * 1.001 + 1e-10,
        "measured assay matches independently attainable response SSE");
  check(report.status == FitStatus::Success &&
            fit.valid_on_domain(Domain(x[0], x[n-1])),
        "successful assay fit is invertible on the full measurement domain");

  check(fit.coefficients().scalars[4] >= 0,
        "nonnegative assay responses retain a nonnegative baseline");
  double rx[Limits::max_points], ry[Limits::max_points];
  for (std::size_t i = 0; i < n; ++i) { rx[i] = x[n-1-i]; ry[i] = y[n-1-i]; }
  CalibEngine reverse;
  FitDiagnostics reverseReport;
  check(reverse.fit(FittingAlgo::Exp5P, rx, ry, n, FitOptions(), &reverseReport),
        "reversed assay rows fit");
  check(report.status == reverseReport.status &&
            report.iterations == reverseReport.iterations,
        "assay row reversal preserves diagnostics");
  for (int i = 0; i < 5; ++i)
    check(fit.coefficients().scalars[i] == reverse.coefficients().scalars[i],
          "assay row reversal preserves stored coefficients");
  const double probe = x[3];
  check(std::fabs(fit.inverse(fit.forward(probe)) - probe) < 1e-6 * x[n-1],
        "stored assay inverse recovers an interior concentration");
}

void measuredRegressions() {
  // Rdatasets pinned corpus, duplicate concentrations averaged within each run.
  const double dx[] = {.04882812, .1953125, .390625, .78125, 1.5625, 3.125, 6.25, 12.5};
  const double dy[] = {.052000000000000005, .157, .249, .419, .694, .987, 1.403, 1.718};
  const double dp[] = {.5022646188735962, .6843366622924805,
                       -.04969580098986626, -.011176642030477524,
                       1.4885096947536477e-21};
  measuredAssay("DNase Run 11", dx, dy, dp, .0011786433350365996);
  const double rx[] = {.085, .34, .69, 1.38, 2.75, 5.5, 11, 22};
  const double ry[] = {1.87, 4.166666666666667, 7.366666666666667, 14.6,
                       30.3, 54.916666666666664, 72.43333333333334, 89.3};
  const double rp[] = {8.331352233886719, 1.5887879133224487,
                       -.35700544714927673, .028705183416604996,
                       1.8700000047683716};
  measuredAssay("Relaxin Run 3", rx, ry, rp, 10.444486007675733);

  // Pinned Orange Tree 1: a legal joint five-parameter solution exists away
  // from the local minima reached by cubic log-regression initializations.
  const double ox[] = {118, 484, 664, 1004, 1231, 1372, 1582};
  const double oy[] = {30, 58, 87, 115, 120, 142, 145};
  const double op[] = {4.24835425529174e-18, 14.242674435014479,
      -1.4611738059366512, .047861528974558136, 28.46249804043581};
  measuredAssay("Orange Tree 1 joint baseline", ox, oy, op, 150.46701182179513, 7);
}

void candidateSelectionUsesStoredError() {
  // A translated concentration scale makes the lowest double-precision SSE
  // land on a subnormal float amplitude. Its stored SSE is 0.0002323, while
  // another converged start, with an ordinary float amplitude, attains the
  // literal candidate below. Comparing the unrounded solver costs loses it.
  const double x[] = {729826385674.09143, 1347670545074.4102,
      2488558832226.437, 4595281156872.2617, 8485477071005.3457,
      15668969680968.531, 28933742771167.805, 53427984595880.5};
  const double y[] = {2.6740596965832055, 2.7264871535354023,
      2.7943297700463905, 2.8956557672634426, 3.0291791710103171,
      3.2172257043199384, 3.4833743041552814, 3.8623644651807627};
  const double candidate[] = {3.6458982085476699e-16, 4.2148051261901855,
      -.16879411041736603, .0022708403412252665, 1.7506420612335205};
  measuredAssay("float32 candidate selection", x, y, candidate,
                7.8637608375550176e-6);
}

void legalSubfamilyCompetesWithConvergedPrimary() {
  // Pinned Rdatasets subsets from the full real-data comparison. A converged
  // cubic can have greater stored response SSE than a legal d=0 candidate.
  // Independently solved log-quadratic regressions below reproduce the prior
  // attainable SSE; accepting the cubic must not suppress these candidates.
  const double sx[] = {15, 30, 37, 43, 51, 79};
  const double sy[] = {.110433, 1.37, 2.145, 5.83, 8.80333, 17.785};
  const double sp[] = {5.78683439638594e-21, 22.100133895874023,
      -2.4670324325561523, 0, .10270269215106964};
  measuredAssay("Soybean g46 case7929", sx, sy, sp, 1.1023624899784759, 6);

  const double tx[] = {201, 227, 258, 469, 496, 528, 579, 674};
  const double ty[] = {4.5, 4.97, 5.14, 5.34, 5.35, 5.61, 6.03, 5.95};
  const double tp[] = {1.4862817525863647, .10547924786806107,
      .011457239277660847, 0, 1.125};
  measuredAssay("Spruce g11 case8621", tx, ty, tp, .2756762167571089);

  const double rx[] = {14.62, 15.15, 16.07, 17.1, 18.13, 19.12, 20.13};
  const double ry[] = {14.76, 13.8, 11.56, 10.18, 8.48, 7.17, 6.39};
  const double rp[] = {1.359116286181461e-08, 18.16950225830078,
      -3.9151673316955566, 0, 3.194999933242798};
  measuredAssay("Remifentanil g16 case9559", rx, ry, rp, .13718670684847756, 7);

  const double ux[] = {14, 21, 35, 49, 56, 63, 70};
  const double uy[] = {.103, .273, 1.41, 5.26, 9.81, 12.85, 18.21417};
  const double up[] = {3.0990607857717123e-09, 7.290209770202637,
      -.46878036856651306, 0, .07724999636411667};
  measuredAssay("Soybean g7 case11291", ux, uy, up, 1.4314701893772173, 7);
}

void exactCurvesRetainFreeBaselineAndBlank() {
  for (int shape = 0; shape < 4; ++shape) {
    const bool blank = shape >= 2;
    const std::size_t n = blank ? 9 : 12;
    double x[12] = {}, y[12] = {};
    const double baseline = shape == 3 ? 0 : blank ? .5 : 2;
    for (std::size_t i = 0; i < n; ++i) {
      x[i] = blank ? (i == 0 ? 0 : std::pow(2., double(i - 1))) : double(i + 1);
      const double L = x[i] > 0 ? std::log(x[i]) : 0;
      if (x[i] == 0) y[i] = baseline;
      else if (blank)
        y[i] = baseline + 1.2 * std::exp(.7*L + .02*L*L + .002*L*L*L);
      else if (shape == 0)
        y[i] = baseline + 3 * std::exp(.55*L + .025*L*L - .005*L*L*L);
      else
        y[i] = baseline + 3 * std::exp(-.55*L - .025*L*L + .005*L*L*L);
    }
    CalibEngine fit;
    FitDiagnostics report;
    const bool ok = fit.fit(FittingAlgo::Exp5P, x, y, n, FitOptions(), &report);
    check(ok && report.status == FitStatus::Success,
          "exact increasing/decreasing and blank curves fit");
    if (!ok) continue;
    double sse = 0;
    for (std::size_t i = 0; i < n; ++i) {
      const double error = fit.forward(x[i]) - y[i];
      sse += error * error;
    }
    check(sse < 1e-5, "exact curve recovers the untransformed response");
    check(std::fabs(double(fit.coefficients().scalars[4]) - baseline) < .01,
          "free baseline is recovered, including a measured zero blank");
    check(fit.coefficients().scalars[4] >= 0,
          "nonnegative observations retain a nonnegative fitted baseline");
    check(fit.valid_on_domain(Domain(x[0], x[n-1])),
          "exact curve is invertible across its entire fitted domain");
    if (blank)
      check(fit.forward(0) == double(fit.coefficients().scalars[4]),
            "zero concentration is exactly the stored baseline");
    const double probe = x[n/2];
    check(std::fabs(fit.inverse(fit.forward(probe)) - probe) < 1e-5,
          "exact stored curve roundtrips an interior concentration");
  }
}

void failedFitsPreserveStateAndDiagnostics() {
  const double x[] = {1, 2, 3, 4, 5};
  const double y[] = {3, 4, 5, 6, 7};
  const double values[] = {1, 1, 0, 0, 2};
  Coefficients existing = {};
  set_scalars(existing, values, 5);
  CalibEngine fit;
  fit.setDomain(1, 5);
  check(fit.load(FittingAlgo::Exp5P, existing), "initial Exp5P state loads");
  FitDiagnostics report;
  double overflow[5];
  for (double &value : overflow) value = std::numeric_limits<double>::max();
  check(!fit.fit(FittingAlgo::Exp5P, x, overflow, 5, FitOptions(), &report),
        "unrepresentable numerical fit fails");
  check(report.status == FitStatus::NumericalFailure,
        "numerical rejection reports numerical failure rather than success");
  const double invalid[] = {1, 2, 2, 4, 5};
  check(!fit.fit(FittingAlgo::Exp5P, invalid, y, 5, FitOptions(), &report),
        "duplicate concentrations fail");
  check(report.status == FitStatus::InvalidInput && report.iterations == 0,
        "invalid input resets the previous numerical diagnostics");
  for (int i = 0; i < 5; ++i)
    check(fit.coefficients().scalars[i] == existing.scalars[i],
          "failed fits preserve the active coefficients");
  check(fit.forward(3) == 5, "failed fit leaves the previous curve usable");
}

void loadedDomainAndForwardSemanticsRemainUnchanged() {
  const double values[] = {1, -1, 0, 0, 2};
  Coefficients coefficients = {};
  set_scalars(coefficients, values, 5);
  CalibEngine fit;
  fit.setDomain(1, 4);
  check(fit.load(FittingAlgo::Exp5P, coefficients),
        "structurally valid decreasing coefficients load");
  check(fit.forward(0) == 2 && std::fabs(fit.forward(2) - 2.5) < 1e-15,
        "loaded equation retains explicit blank and positive-x behavior");
  check(std::isnan(fit.forward(-1)), "negative concentration remains undefined");
  check(fit.valid_on_domain(Domain(1, 4)) &&
            !fit.valid_on_domain(Domain(0, 4)),
        "loaded curve retains the continuous-blank domain restriction");
  check(std::fabs(fit.inverse(2.5) - 2) < 1e-8 &&
            fit.inverse(4) == 1 && fit.inverse(2) == 4,
        "loaded decreasing inverse retains interior and endpoint clamping");
  fit.setDomain(0, 4);
  check(std::isnan(fit.inverse(2.5)),
        "inverse rejects the loaded curve on a discontinuous blank domain");
}
} // namespace

int main() {
  measuredRegressions();
  candidateSelectionUsesStoredError();
  legalSubfamilyCompetesWithConvergedPrimary();
  exactCurvesRetainFreeBaselineAndBlank();
  failedFitsPreserveStateAndDiagnostics();
  loadedDomainAndForwardSemanticsRemainUnchanged();
  if (!failures) std::puts("PASS: Exp5P regression fixtures");
  return failures ? 1 : 0;
}

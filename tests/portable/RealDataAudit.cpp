// Audit the actual 13 shared C++ calibration models against measured datasets.
// Input (stdin): dataset/case identifier, n, then n pairs of x y.
// Run with tools/audit-real-data.py; intentionally reports all regressions
// instead of treating a poor model/data match as an implementation failure.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

#include "database/calibfit/codec/ModelCodec.hpp"
#include "database/calibfit/iface/CalibEngine.hpp"
#include "database/calibfit/solvers/LineFit.hpp"

namespace calibfit { namespace codec {
bool encode(const Coefficients&, std::uint8_t*, std::size_t, std::size_t*) { return false; }
bool decode(const std::uint8_t*, std::size_t, Coefficients&) { return false; }
} }

using namespace calibfit;

struct Spec { const char* name; FittingAlgo algo; unsigned degree; unsigned knots; };
static const Spec kSpecs[] = {
  {"Linear", FittingAlgo::Linear, 2, 0},
  {"Log", FittingAlgo::Log, 2, 0},
  {"Exp", FittingAlgo::Exp, 2, 0},
  {"Power", FittingAlgo::Power, 2, 0},
  {"Hill", FittingAlgo::Hill, 2, 0},
  {"Logist3P", FittingAlgo::Logist3P, 2, 0},
  {"Logist4P", FittingAlgo::Logist4P, 2, 0},
  {"Logist5P", FittingAlgo::Logist5P, 2, 0},
  {"Exp5P", FittingAlgo::Exp5P, 2, 0},
  {"MMF", FittingAlgo::MMF, 2, 0},
  {"SplineCubic-1", FittingAlgo::SplineCubic, 2, 0},
  {"SplineCubic-2", FittingAlgo::SplineCubic, 2, 1},
  {"SplineCubic-3", FittingAlgo::SplineCubic, 2, 2},
  {"MultiLine-1", FittingAlgo::MultiLine, 2, 0},
  {"MultiLine-2", FittingAlgo::MultiLine, 2, 1},
  {"MultiLine-3", FittingAlgo::MultiLine, 2, 2},
  {"Poly2-1", FittingAlgo::Poly, 2, 0},
  {"Poly3-1", FittingAlgo::Poly, 3, 0},
  {"Poly4-1", FittingAlgo::Poly, 4, 0},
  {"Poly5-1", FittingAlgo::Poly, 5, 0},
  {"Poly2-2", FittingAlgo::Poly, 2, 1},
  {"Poly3-2", FittingAlgo::Poly, 3, 1},
  {"Poly4-2", FittingAlgo::Poly, 4, 1},
  {"Poly5-2", FittingAlgo::Poly, 5, 1}
};

struct Stats {
  unsigned long attempts = 0, accepted = 0, rejected = 0;
  unsigned long invalidInput = 0, iterationLimit = 0, stalled = 0;
  unsigned long numericalFailure = 0, nonInvertible = 0, other = 0;
  unsigned long inverseBad = 0, inverseEquivalent = 0, inverseMismatch = 0;
  unsigned long orderBad = 0, reverseRejected = 0, reverseDrift = 0;
  unsigned long finiteBad = 0, highSSE = 0;
  unsigned long wrongTrend = 0, negativeR2 = 0;
  double maxInverseRelative = 0, maxOrderRelative = 0, worstSSEOverLine = 0;
  std::string firstInverse, firstOrder, firstFinite, firstHighSSE;
  std::string firstWrongTrend, firstNegativeR2;
};

struct Detail {
  const std::string& caseId;
  const Spec& spec;
  int n;
  FitDiagnostics diagnostics;
  bool accepted = false, finiteBad = false, orderBad = false;
  bool inverseMismatch = false, wrongTrend = false, negativeR2 = false;
  bool inverseEquivalent = false, reverseAccepted = false;
  FitDiagnostics reverseDiagnostics;
  double sse = std::numeric_limits<double>::quiet_NaN();
  double r2 = std::numeric_limits<double>::quiet_NaN();
  double inverseRelative = std::numeric_limits<double>::quiet_NaN();
  double orderRelative = std::numeric_limits<double>::quiet_NaN();

  Detail(const std::string& id, const Spec& variant, int points)
      : caseId(id), spec(variant), n(points) {}

  void write(std::ostream& out) const {
    out << caseId << '\t' << spec.name << '\t' << n << '\t'
        << int(diagnostics.status) << '\t' << diagnostics.iterations << '\t'
        << int(accepted) << '\t' << sse << '\t' << r2 << '\t'
        << inverseRelative << '\t' << orderRelative << '\t'
        << int(finiteBad) << '\t' << int(orderBad) << '\t'
        << int(inverseMismatch) << '\t' << int(wrongTrend) << '\t'
        << int(negativeR2) << '\t' << int(inverseEquivalent) << '\t'
        << int(reverseAccepted) << '\t' << int(reverseDiagnostics.status)
        << '\t' << reverseDiagnostics.iterations << '\n';
  }
};


// Independent certified benchmark: NIST StRD Norris, 36 measured ozone-monitor
// calibration samples. Engine fits at most 16 points, but the underlying
// LineFit solver can be independently checked against all 36 NIST references.
// https://itl.nist.gov/div898/strd/lls/data/LINKS/DATA/Norris.dat
bool certifiedNorris() {
  const double x[] = {0.2,337.4,118.2,884.6,10.1,226.5,666.3,996.3,448.6,
    777.0,558.2,0.4,0.6,775.5,666.9,338.0,447.5,11.6,556.0,228.1,
    995.8,887.6,120.2,0.3,0.3,556.8,339.1,887.2,999.0,779.0,11.1,
    118.3,229.2,669.1,448.9,0.5};
  const double y[] = {0.1,338.8,118.1,888.0,9.2,228.1,668.5,998.5,449.1,
    778.9,559.2,0.3,0.1,778.1,668.8,339.3,448.9,10.8,557.7,228.3,
    998.0,888.8,119.6,0.3,0.6,557.6,339.3,888.0,998.5,778.9,10.2,
    117.6,228.9,668.4,449.2,0.2};
  double a[2] = {};
  if (!solvers::line_fit(a, x, y, 36))
    return false;
  double sse = 0;
  for (int i = 0; i < 36; ++i) {
    const double error = y[i] - (a[0] * x[i] + a[1]);
    sse += error * error;
  }
  std::printf("NIST_NORRIS slope=%.15f intercept=%.15f SSE=%.15f\n",
              a[0], a[1], sse);
  return std::fabs(a[0] - 1.00211681802045) < 1e-11 &&
         std::fabs(a[1] + 0.262323073774029) < 1e-11 &&
         std::fabs(sse - 26.6173985294224) < 1e-10;
}

int main(int argc, char** argv) {
  std::string diagnose, detailsPath;
  bool progress = false;
  int probeCount = 65;
  for (int arg = 1; arg < argc; ++arg) {
    const std::string option(argv[arg]);
    if (option == "--progress") {
      progress = true;
    } else if ((option == "--diagnose" || option == "--details" ||
                option == "--probes") && arg + 1 < argc) {
      const char* value = argv[++arg];
      if (option == "--diagnose") diagnose = value;
      else if (option == "--details") detailsPath = value;
      else {
        char* end = nullptr;
        const long count = std::strtol(value, &end, 10);
        if (!end || *end || count < 2 || count > 10001) {
          std::fprintf(stderr, "--probes must be an integer in [2,10001]\n");
          return 2;
        }
        probeCount = int(count);
      }
    } else {
      std::fprintf(stderr, "usage: RealDataAudit [--diagnose case_id] "
                   "[--details path.tsv] [--progress] [--probes 2..10001]\n");
      return 2;
    }
  }
  std::ofstream details;
  if (!detailsPath.empty()) {
    details.open(detailsPath.c_str());
    if (!details) {
      std::fprintf(stderr, "cannot open detail output: %s\n", detailsPath.c_str());
      return 2;
    }
    details << std::setprecision(17)
            << "case\tvariant\tn\tstatus\titerations\taccepted\tsse\tr2"
               "\tinverse_relative\torder_relative\tcontract_nonfinite"
               "\torder_failure\tinverse_response_mismatch\twrong_trend"
               "\tnegative_r2\tinverse_response_equivalent\treverse_accepted"
               "\treverse_status\treverse_iterations\n";
  }
  if (!certifiedNorris()) {
    std::fprintf(stderr, "NIST Norris certified regression mismatch\n");
    return 3;
  }
  const std::size_t count = sizeof(kSpecs) / sizeof(kSpecs[0]);
  std::vector<Stats> stats(count);
  std::string caseId;
  int n = 0;
  unsigned long cases = 0;
  while (std::cin >> caseId >> n) {
    if (n < 2 || n > 16) {
      std::fprintf(stderr, "bad case %s n=%d\n", caseId.c_str(), n);
      return 2;
    }
    double x[16], y[16], rx[16], ry[16];
    for (int i = 0; i < n; ++i)
      if (!(std::cin >> x[i] >> y[i])) {
        std::fprintf(stderr, "truncated case %s\n", caseId.c_str());
        return 2;
      }
    if (!diagnose.empty() && caseId != diagnose)
      continue;
    ++cases;
    if (progress && cases % 500 == 0)
      std::fprintf(stderr, "PROGRESS cases=%lu fits=%lu\n", cases, cases * count);
    if (!diagnose.empty()) {
      std::printf("REPRODUCING %s n=%d\n", caseId.c_str(), n);
      for (int i = 0; i < n; ++i)
        std::printf("  RAW[%d] x=%.17g y=%.17g\n", i, x[i], y[i]);
    }
    for (int i = 0; i < n; ++i) {
      rx[i] = x[n - 1 - i];
      ry[i] = y[n - 1 - i];
    }
    const double span = x[n - 1] - x[0];
    double ymin = y[0], ymax = y[0];
    for (int i = 1; i < n; ++i) {
      ymin = std::min(ymin, y[i]);
      ymax = std::max(ymax, y[i]);
    }
    const double responseScale = std::max(1.0, ymax - ymin);
    for (std::size_t j = 0; j < count; ++j) {
      const Spec& spec = kSpecs[j];
      Stats& s = stats[j];
      Detail detail(caseId, spec, n);
      ++s.attempts;
      FitOptions opt;
      opt.degree = spec.degree;
      double cuts[2] = {};
      if (spec.knots) {
        cuts[0] = x[n / 3];
        if (spec.knots == 2)
          cuts[1] = x[(n * 2) / 3];
        if (cuts[0] <= x[0] || cuts[spec.knots - 1] >= x[n - 1] ||
            (spec.knots == 2 && cuts[0] >= cuts[1])) {
          ++s.invalidInput;
          ++s.rejected;
          detail.diagnostics.status = FitStatus::InvalidInput;
          if (details.is_open()) detail.write(details);
          continue;
        }
        opt.knots = cuts;
        opt.knot_count = spec.knots;
      }
      CalibEngine first;
      FitDiagnostics diag;
      if (!first.fit(spec.algo, x, y, std::size_t(n), opt, &diag)) {
        detail.diagnostics = diag;
        if (details.is_open()) detail.write(details);
        if (!diagnose.empty())
          std::printf("  FIT %s rejected status=%d iterations=%u\n", spec.name,
                      int(diag.status), diag.iterations);
        ++s.rejected;
        switch (diag.status) {
          case FitStatus::InvalidInput: ++s.invalidInput; break;
          case FitStatus::IterationLimit: ++s.iterationLimit; break;
          case FitStatus::Stalled: ++s.stalled; break;
          case FitStatus::NumericalFailure: ++s.numericalFailure; break;
          case FitStatus::NonInvertible: ++s.nonInvertible; break;
          default: ++s.other; break;
        }
        continue;
      }
      ++s.accepted;
      detail.accepted = true;
      detail.diagnostics = diag;
      if (!diagnose.empty()) {
        const Coefficients &c = first.coefficients();
        std::printf("  FIT %s accepted iterations=%u scalars=%u segments=%u\n",
                    spec.name, diag.iterations, unsigned(c.scalar_count),
                    unsigned(c.segment_count));
        if (c.scalar_count) {
          for (unsigned a = 0; a < c.scalar_count; ++a)
            std::printf("    COEFF %u = %.9g\n", a, double(c.scalars[a]));
        } else {
          for (unsigned a = 0; a < c.segment_count; ++a) {
            std::printf("    SEG %u x0=%.9g", a, double(c.segments[a].x0));
            for (unsigned b = 0; b < c.coeff_count; ++b)
              std::printf(" a%u=%.9g", b, double(c.segments[a].coeffs[b]));
            std::puts("");
          }
        }
      }
      const double lo = x[0], hi = x[n - 1];
      // A successful fit that reverses a strongly trending observed series
      // is suspicious even if its parameters happen to be invertible.
      double line[2] = {};
      if (solvers::line_fit(line, x, y, n) &&
          std::fabs(line[0] * span) > 0.25 * responseScale &&
          line[0] * (first.forward(hi) - first.forward(lo)) < 0) {
        ++s.wrongTrend;
        detail.wrongTrend = true;
        if (s.firstWrongTrend.empty()) s.firstWrongTrend = caseId;
      }
      // R^2 below zero means worse than predicting the sample mean.
      double meanY = 0, sst = 0, sseFit = 0;
      for (int i = 0; i < n; ++i) meanY += y[i] / double(n);
      for (int i = 0; i < n; ++i) {
        const double d = y[i] - meanY;
        const double residual = y[i] - first.forward(x[i]);
        sst += d * d;
        sseFit += residual * residual;
      }
      detail.sse = sseFit;
      if (sst > 0) detail.r2 = 1 - sseFit / sst;
      if (sst > 0 && sseFit > sst) {
        ++s.negativeR2;
        detail.negativeR2 = true;
        if (s.firstNegativeR2.empty()) s.firstNegativeR2 = caseId;
      }
      bool finiteOk = true, inverseOk = true, equivalentInverse = false, mismatchedInverse = false;
      const double fittedSpan = std::fabs(first.forward(hi) - first.forward(lo));
      double worstInverse = 0;
      std::vector<double> probes;
      for (int k = 0; k < probeCount; ++k)
        probes.push_back(lo + span * double(k) / double(probeCount - 1));
      // Uniform grids can miss a discontinuity at a float-quantized segment
      // join. Probe the requested and stored knots, and both adjacent sides.
      const Coefficients& fitted = first.coefficients();
      for (unsigned k = 0; k < spec.knots + fitted.segment_count; ++k) {
        const double knot = k < spec.knots ? cuts[k] :
            double(fitted.segments[k - spec.knots].x0);
        const double neighbors[] = {knot, std::nextafter(knot, lo),
            std::nextafter(knot, hi), knot - span * 1e-7,
            knot + span * 1e-7};
        for (double at : neighbors)
          if (at >= lo && at <= hi) probes.push_back(at);
      }
      std::sort(probes.begin(), probes.end());
      probes.erase(std::unique(probes.begin(), probes.end()), probes.end());
      for (std::size_t k = 0; k < probes.size(); ++k) {
        const double at = probes[k];
        const double response = first.forward(at);
        const double recovered = first.inverse(response);
        if (!std::isfinite(response) || !std::isfinite(recovered)) {
          finiteOk = false;
          continue;
        }
        const double relativeError = std::fabs(at - recovered) /
                                     std::max(span, 1e-200);
        worstInverse = std::max(worstInverse, relativeError);
        if (relativeError > 1e-4) {
          inverseOk = false;
          const double recoveredResponse = first.forward(recovered);
          const double responseError = std::fabs(recoveredResponse - response);
          // Equal forward responses at different concentrations may mean either
          // a saturated plateau or a discontinuous piecewise curve with
          // overlapping response ranges. Do not assume ill-conditioning.
          // A nearly constant fitted curve can have a span only a few ULPs
          // wide. A fraction of that span falls below double resolution and
          // would classify a one-ULP round trip as a response-contract bug.
          // Keep the concentration-error warning, but allow ordinary rounding
          // at the actual response magnitude (no unit-dependent absolute 1).
          const double responseMagnitude =
              std::max(std::fabs(response), std::fabs(recoveredResponse));
          const double responseTolerance = std::max(
              1e-8 * fittedSpan,
              16 * std::numeric_limits<double>::epsilon() * responseMagnitude);
          const bool responseEquivalent = std::isfinite(responseError) &&
              responseError <= responseTolerance;
          if (responseEquivalent) equivalentInverse = true;
          else mismatchedInverse = true;
          if (!diagnose.empty())
            std::printf("    INVERSE_FAIL probe=%zu x=%.17g y=%.17g "
                        "inverse=%.17g relErr=%.9g responseErr=%.9g "
                        "fittedSpan=%.9g responseTolerance=%.9g kind=%s\n",
                        k, at, response, recovered, relativeError,
                        responseError, fittedSpan, responseTolerance,
                        responseEquivalent ? "RESPONSE_EQUIVALENT" : "MISMATCH");
        }
      }
      detail.inverseRelative = worstInverse;
      detail.finiteBad = !finiteOk;
      detail.inverseMismatch = mismatchedInverse;
      detail.inverseEquivalent = equivalentInverse;
      s.maxInverseRelative = std::max(s.maxInverseRelative, worstInverse);
      if (!finiteOk) {
        ++s.finiteBad;
        if (s.firstFinite.empty()) s.firstFinite = caseId;
      }
      if (!inverseOk) {
        ++s.inverseBad;
        if (equivalentInverse) ++s.inverseEquivalent;
        if (mismatchedInverse) ++s.inverseMismatch;
        if (s.firstInverse.empty()) s.firstInverse = caseId;
      }
      CalibEngine reversed;
      FitDiagnostics rdiag;
      const bool reverseOk = reversed.fit(spec.algo, rx, ry, std::size_t(n), opt, &rdiag);
      detail.reverseAccepted = reverseOk;
      detail.reverseDiagnostics = rdiag;
      if (!diagnose.empty())
        std::printf("    REVERSE %s accepted=%d status=%d iterations=%u\n",
                    spec.name, int(reverseOk), int(rdiag.status), rdiag.iterations);
      double maxOrderDifference = 0;
      if (reverseOk) {
        for (double at : probes) {
          const double delta = std::fabs(first.forward(at) - reversed.forward(at));
          maxOrderDifference = std::max(maxOrderDifference, delta / responseScale);
        }
      }
      if (reverseOk) detail.orderRelative = maxOrderDifference;
      s.maxOrderRelative = std::max(s.maxOrderRelative, maxOrderDifference);
      if (!reverseOk || maxOrderDifference > 1e-3) {
        ++s.orderBad;
        detail.orderBad = true;
        if (!reverseOk) ++s.reverseRejected;
        else ++s.reverseDrift;
        if (s.firstOrder.empty()) s.firstOrder = caseId;
      }
      if (details.is_open()) detail.write(details);
      // This compares ORIGINAL RESPONSE SSE against the linear baseline.
      // A poor comparison is a warning, not proof of incorrect fitting:
      // Log/Exp/Power use transformed response objectives by design.
      if (spec.algo == FittingAlgo::Logist3P ||
          spec.algo == FittingAlgo::Hill ||
          spec.algo == FittingAlgo::Logist4P ||
          spec.algo == FittingAlgo::Logist5P ||
          spec.algo == FittingAlgo::MMF) {
        CalibEngine line;
        if (line.fit(FittingAlgo::Linear, x, y, std::size_t(n), FitOptions())) {
          double sse = 0, linearSSE = 0;
          for (int i = 0; i < n; ++i) {
            const double a = first.forward(x[i]) - y[i];
            const double b = line.forward(x[i]) - y[i];
            sse += a * a;
            linearSSE += b * b;
          }
          if (linearSSE > 1e-8 * responseScale * responseScale) {
            const double ratio = sse / linearSSE;
            if (std::isfinite(ratio)) {
              s.worstSSEOverLine = std::max(s.worstSSEOverLine, ratio);
              if (ratio > 2.0) {
                ++s.highSSE;
                if (s.firstHighSSE.empty()) s.firstHighSSE = caseId;
              }
            }
          }
        }
      }
    }
  }
  if (!cases) {
    std::fprintf(stderr, "no measured cases received\n");
    return 2;
  }
  if (details.is_open()) {
    details.flush();
    if (!details) {
      std::fprintf(stderr, "failed writing detail output: %s\n", detailsPath.c_str());
      return 2;
    }
  }
  std::printf("CASES %lu; variants %zu; fits %lu\n", cases, count, cases * count);
  std::puts("VARIANT | ATTEMPTS | SUCCESS | FAIL | INVALID | ITER_LIMIT | STALLED | NUMERICAL | NONINVERTIBLE | INVERSE_BAD | INV_EQUIV | INV_MISMATCH | ORDER_BAD | REV_REJECT | REV_DRIFT | NONFINITE | WRONG_TREND | NEGATIVE_R2 | SSE_GT_2X_LINEAR | MAX_REL_INVERSE | MAX_REL_ORDER | MAX_SSE_RATIO");
  unsigned long critical = 0, orderFailures = 0, inverseMismatches = 0;
  for (std::size_t j = 0; j < count; ++j) {
    const Stats& s = stats[j];
    std::printf("%s | %lu | %lu | %lu | %lu | %lu | %lu | %lu | %lu | %lu | %lu | %lu | %lu | %lu | %lu | %lu | %lu | %lu | %lu | %.7g | %.7g | %.7g\n",
      kSpecs[j].name, s.attempts, s.accepted, s.rejected, s.invalidInput,
      s.iterationLimit, s.stalled, s.numericalFailure, s.nonInvertible,
      s.inverseBad, s.inverseEquivalent, s.inverseMismatch,
      s.orderBad, s.reverseRejected, s.reverseDrift,
      s.finiteBad, s.wrongTrend, s.negativeR2, s.highSSE,
      s.maxInverseRelative, s.maxOrderRelative, s.worstSSEOverLine);
    if (!s.firstInverse.empty()) std::printf("  INVERSE_EXAMPLE %s\n", s.firstInverse.c_str());
    if (!s.firstOrder.empty()) std::printf("  ORDER_EXAMPLE %s\n", s.firstOrder.c_str());
    if (!s.firstFinite.empty()) std::printf("  NONFINITE_EXAMPLE %s\n", s.firstFinite.c_str());
    if (!s.firstWrongTrend.empty()) std::printf("  WRONG_TREND_EXAMPLE %s\n", s.firstWrongTrend.c_str());
    if (!s.firstNegativeR2.empty()) std::printf("  NEGATIVE_R2_EXAMPLE %s\n", s.firstNegativeR2.c_str());
    if (!s.firstHighSSE.empty()) std::printf("  SSE_EXAMPLE %s\n", s.firstHighSSE.c_str());
    critical += s.finiteBad;
    orderFailures += s.orderBad;
    inverseMismatches += s.inverseMismatch;
  }
  std::printf("CONTRACT_NONFINITE %lu\n", critical);
  std::printf("CONTRACT_ORDER_FAILURES %lu\n", orderFailures);
  std::printf("CONTRACT_INVERSE_RESPONSE_MISMATCH %lu\n", inverseMismatches);
  // Saturation-induced inverse ambiguity remains a measured warning, not an
  // unconditional error: a numerical resolution requirement is application-
  // specific. True response mismatches, input-order dependence, and nonfinite
  // outputs are portable arithmetic contracts, and must fail CI.
  return (critical || orderFailures || inverseMismatches) ? 1 : 0;
}

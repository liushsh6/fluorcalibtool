// A successful serialized calibration must retain concentration information.
// These measured fixtures formerly selected sigmoid plateau limits which had
// good response residuals but inverse(forward(x)) lost most of the x range.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "database/calibfit/codec/ModelCodec.hpp"
#include "database/calibfit/models/HillModel.hpp"
#include "database/calibfit/models/Logist5PModel.hpp"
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
void measured(const ICalibModel &model, const char *name, const double *x,
              const double *y, std::size_t n, double qualityLimit) {
  Coefficients c = {};
  FitDiagnostics report;
  const bool ok = model.fit_with_diagnostics(x, y, n, FitOptions(), c, report);
  check(ok, "a useful identifiable candidate is retained");
  if (!ok)
    return;
  check(report.status == FitStatus::Success,
        "accepted fit reports actual solver success");
  const Domain range(x[0], x[n - 1]);
  check(model.valid_on_domain(c, range),
        "stored candidate has a valid concentration domain");
  double error = 0, sse = 0;
  bool finite = true;
  for (std::size_t i = 0; i < n; ++i) {
    const double r = model.forward(c, x[i]) - y[i];
    sse += r * r;
  }
  for (int spacing = 0; spacing < 2; ++spacing)
    for (int i = 0; i <= 1024; ++i) {
      const double fraction = double(i) / 1024.;
      const double xx =
          spacing == 0 ? range.low + (range.high - range.low) * fraction
                       : std::exp(std::log(range.low) +
                                  (std::log(range.high) - std::log(range.low)) *
                                      fraction);
      const double response = model.forward(c, xx),
                   back = model.inverse(c, response, range);
      finite = finite && std::isfinite(response) && std::isfinite(back);
      error = std::max(error, std::fabs(back - xx) / (range.high - range.low));
    }
  std::printf("%s SSE=%.12g roundtrip=%.12g\n", name, sse, error);
  check(finite && error <= 1e-4,
        "serialized curve resolves concentration throughout the range");
  check(sse < qualityLimit,
        "retained identifiable fit keeps useful response accuracy");
  double rx[16], ry[16];
  for (std::size_t i = 0; i < n; ++i) {
    rx[i] = x[n - 1 - i];
    ry[i] = y[n - 1 - i];
  }
  Coefficients reverse = {};
  FitDiagnostics rd;
  check(model.fit_with_diagnostics(rx, ry, n, FitOptions(), reverse, rd),
        "reversed measured rows retain a useful candidate");
  for (unsigned j = 0; j < c.scalar_count; ++j)
    check(c.scalars[j] == reverse.scalars[j],
          "row order preserves stored coefficients");
}

void zeroBlankAndSmallPositiveProbes() {
  const Logist5PModel model;
  const double x[] = {0, .001, .01, .1, 1, 3, 10, 32};
  const double values[] = {102, 1.2, 1, 2, .7};
  Coefficients c = {};
  set_scalars(c, values, 5);
  check(solvers::resolves_concentration(model, c, Domain(0, 32), x, 8),
        "a valid zero blank retains positive-calibrator logarithmic checks");
  const double plateau[] = {100, 1000, .1, 8.3, 2};
  set_scalars(c, plateau, 5);
  const double bx[] = {1, 2, 3, 4, 5, 7};
  check(!solvers::resolves_concentration(model, c, Domain(1, 7), bx, 6),
        "stored response plateau is rejected before candidate publication");
}
} // namespace
int main() {
  const double bx[] = {1, 2, 3, 4, 5, 7},
               by[] = {8.3, 10.3, 19, 16, 15.6, 19.8};
  const double mx[] = {.0287, .0574, .1148, .1722, .2871, .5742, 1.1489, 1.724};
  const double my[] = {1.083333333, 2.527777778,       8.666666666666666,
                       29.73148148, 54.28703703666667, 3.8518518516666664,
                       1.925925926, .748148148};
  zeroBlankAndSmallPositiveProbes();
  const Logist5PModel five;
  const HillModel hill;
  // Standard 5PL includes 4PL at E=1. These independent achievable SSE
  // bounds come from the frozen 4PL audit, not the retired extended formula.
  measured(five, "BOD/Standard5PL", bx, by, 6, 26.37);
  measured(five, "metals/Standard5PL", mx, my, 8, 2298.2);
  measured(hill, "metals/Hill", mx, my, 8, 2700.0);
  return failures ? 1 : 0;
}

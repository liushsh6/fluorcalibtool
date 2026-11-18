// Original complete-4PL numerical fixture, with actual serialized float curves.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "database/calibfit/codec/ModelCodec.hpp"
#include "database/calibfit/models/Logist4PModel.hpp"
#include "database/calibfit/models/MMFModel.hpp"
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
void check(bool ok, const char *s) {
  if (!ok) {
    std::printf("FAILED: %s\n", s);
    ++failures;
  }
}
void vinclozolin(const ICalibModel &model, const char *name) {
  const double x[] = {.025, .05, .1, .2, .39, .78, 1.56, 3.13};
  const double y[] = {908, 997, 744, 567, 314, 325, 146, 113};
  // Actual EXE model13 complete-fit path, maxiter4000/tol.001, no weights.
  const double p[] = {1005.0418656587703, 1.4878545593179067,
                      .19933247435673304, 127.74546936673714};
  Coefficients c = {};
  FitDiagnostics d;
  const bool ok = model.fit_with_diagnostics(x, y, 8, FitOptions(), c, d);
  check(ok, "Vinclozolin compatible curve fits");
  if (!ok)
    return;
  check(d.status == FitStatus::Success,
        "compatible fit retains honest diagnostics");
  const Domain domain(.025, 3.13);
  double responseError = 0, inverseError = 0;
  for (int k = 0; k <= 1024; ++k) {
    double t = double(k) / 1024,
           xx =
               std::exp(std::log(.025) + t * (std::log(3.13) - std::log(.025)));
    double expected = p[3] + (p[0] - p[3]) / (1 + std::pow(xx / p[2], p[1]));
    responseError = std::max(
        responseError, std::fabs(model.forward(c, xx) - expected) / 884.0);
    inverseError = std::max(inverseError,
                            std::fabs(model.inverse(c, expected, domain) - xx) /
                                (3.13 - .025));
  }
  std::printf("%s response=%g inverse=%g\n", name, responseError, inverseError);
  check(responseError < 1e-4, "compatible response matches original curve");
  check(inverseError < 1e-4, "compatible concentration matches original curve");
}

void unusableOriginalPathsAreRejected() {
  solvers::Elisa4Fit compatibility;
  const double x[] = {1, 2, 3, 4, 5, 7}, y[] = {8.3, 10.3, 19, 16, 15.6, 19.8};
  check(compatibility.solve(x, y, 6).status != 0,
        "original negative-C mathematical branch is not a candidate");
  const double flat[] = {2, 2, 2, 2, 2, 2};
  check(compatibility.solve(x, flat, 6).status != 0,
        "original constant curve is not a candidate");
  const double negative[] = {-1, 2, 3, 4, 5, 7};
  check(compatibility.solve(negative, y, 6).status != 0,
        "original path rejects negative concentrations");
}
} // namespace
int main() {
  const calibfit::Logist4PModel four;
  const calibfit::MMFModel mmf;
  vinclozolin(four, "4PL");
  vinclozolin(mmf, "MMF");
  unusableOriginalPathsAreRejected();
  return failures ? 1 : 0;
}

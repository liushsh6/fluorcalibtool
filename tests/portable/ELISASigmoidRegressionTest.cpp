// Fixed, independently validated float32 candidates and numerical inverse
// contracts for the shared portable four-parameter fitting implementation.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include "database/calibfit/iface/CalibEngine.hpp"
#include "database/calibfit/codec/ModelCodec.hpp"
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
void check(bool ok, const char *name, const char *message) {
  if (!ok) {
    ++failures;
    std::printf("FAILED %s: %s\n", name, message);
  }
}
struct Case {
  const char *name;
  FittingAlgo algo;
  unsigned n;
  double x[16], y[16], candidate[4];
};
const Case cases[] = {
    {"nlme.Remifentanil.g62.case7661",
     FittingAlgo::Logist4P,
     11,
     {20.07, 20.600000000000001, 21.100000000000001, 21.600000000000001,
      22.120000000000001, 22.579999999999998, 23.100000000000001,
      23.579999999999998, 24.120000000000001, 24.600000000000001,
      25.120000000000001},
     {27.5, 19.600000000000001, 16.100000000000001, 14.9, 14.1,
      13.300000000000001, 12.6, 12, 11.1, 11.5, 11.6},
     {1104188.75, 22.905300140380859, 12.323718502807164, 11.652125358581543}},
    {"datasets.faithful.g0.case4641",
     FittingAlgo::MMF,
     11,
     {1.883, 2.0329999999999999, 2.383, 2.3999999999999999, 2.4830000000000001,
      3.0670000000000002, 3.8170000000000002, 3.8500000000000001,
      3.9660000000000002, 4.3499999999999996, 4.7830000000000004},
     {54.5, 52, 71, 59, 62, 69, 80, 81, 77, 80.25, 90},
     {-211.3284912109375, 84421.982540936515, 20628432, 0.12785415351390839}},
    {"nlme.Remifentanil.g49.case8667",
     FittingAlgo::Logist4P,
     16,
     {7, 8.0500000000000007, 9, 10, 11, 12.01, 14.01, 17, 22, 27,
      31.989999999999998, 36.990000000000002, 41.979999999999997,
      46.969999999999999, 51.979999999999997, 57},
     {62.219999999999999, 31.370000000000001, 21.190000000000001, 15.82, 13.92,
      11.880000000000001, 9.8499999999999996, 6.9400000000000004,
      4.1900000000000004, 2.7599999999999998, 1.8700000000000001,
      1.0900000000000001, 0.76000000000000001, 0.42999999999999999, 0.25,
      0.14000000000000001},
     {5081880, 3.93479323387146, 0.38761441761591248, 2.1632754802703857}},
    {"nlme.Remifentanil.g38.case7673",
     FittingAlgo::Logist4P,
     14,
     {6.0099999999999998, 7.0199999999999996, 7.9900000000000002,
      8.9800000000000004, 10.02, 11.98, 15.02, 20, 25.02, 29.98,
      34.969999999999999, 40.039999999999999, 44.990000000000002,
      50.009999999999998},
     {73.829999999999998, 33.490000000000002, 21.390000000000001, 15.68, 12.84,
      8.9399999999999995, 7.3899999999999997, 3.2400000000000002,
      1.6499999999999999, 1.02, 0.63, 0.46000000000000002, 0.31,
      0.20000000000000001},
     {5414038.5, 4.3191847801208496, 0.44364452346833239, 2.0906050205230713}},
    {"nlme.Remifentanil.g9.case4531",
     FittingAlgo::Logist4P,
     12,
     {10.529999999999999, 11.029999999999999, 11.529999999999999,
      12.029999999999999, 12.550000000000001, 13.050000000000001,
      13.550000000000001, 14.029999999999999, 14.550000000000001,
      15.050000000000001, 16.050000000000001, 17.199999999999999},
     {69.209999999999994, 43.829999999999998, 35.649999999999999, 30.59,
      27.359999999999999, 25, 23.16, 21.109999999999999, 18.73, 18.82,
      15.869999999999999, 13.81},
     {3801871, 10.025128364562988, 3.4313015010746701, 16.92161750793457}},
    {"nlme.Spruce.g33.case10766",
     FittingAlgo::Logist4P,
     6,
     {227, 258, 469, 496, 528, 556},
     {6.1200000000000001, 6.2400000000000002, 6.4800000000000004, 6.5,
      6.7699999999999996, 7.1399999999999997},
     {6.1865329742431641, 8.3814983367919922, 39559.380379582806,
      3130303698698240}},
    {"nlme.Remifentanil.g1.case8856",
     FittingAlgo::Logist4P,
     7,
     {20.57, 21.07, 21.57, 22.07, 22.579999999999998, 23.079999999999998,
      23.600000000000001},
     {187.80000000000001, 156.30000000000001, 146.5, 136.80000000000001,
      130.69999999999999, 126.2, 112},
     {4307813, 14.546151161193848, 9.7072271892795374, 107.42586517333984}},
    {"datasets.pressure.g0.case6501",
     FittingAlgo::MMF,
     7,
     {240, 260, 280, 300, 320, 340, 360},
     {57, 96, 157, 247, 376, 558, 806},
     {0.22389358282089233, 2.4947477233990758e+18, 23696.029296875,
      6.6281685829162598}},
};
double sse(const CalibEngine &e, const double *x, const double *y, unsigned n) {
  double sum = 0;
  for (unsigned i = 0; i < n; ++i) {
    double r = e.forward(x[i]) - y[i];
    sum += r * r;
  }
  return sum;
}
double inverseError(const CalibEngine &e, double low, double high) {
  double error = 0;
  for (int i = 0; i <= 1024; ++i) {
    const double x = low + (high - low) * double(i) / 1024.;
    const double r = e.inverse(e.forward(x));
    if (!std::isfinite(r))
      return std::numeric_limits<double>::infinity();
    error = std::max(error, std::fabs(r - x) / (high - low));
  }
  return error;
}
void mappedCandidatesRemainAvailable() {
  for (const Case &c : cases) {
    CalibEngine expected, actual, reverse;
    Coefficients coefficients = {};
    set_scalars(coefficients, c.candidate, 4);
    check(expected.load(c.algo, coefficients), c.name,
          "fixed float candidate loads");
    expected.setDomain(c.x[0], c.x[c.n - 1]);
    check(expected.valid_on_domain(expected.domain()), c.name,
          "candidate is valid on entire domain");
    FitDiagnostics report, revReport;
    const bool ok = actual.fit(c.algo, c.x, c.y, c.n, FitOptions(), &report);
    check(ok, c.name,
          "fitting must find a usable curve, rather than reject the case");
    if (!ok)
      continue;
    const double candidate = sse(expected, c.x, c.y, c.n),
                 got = sse(actual, c.x, c.y, c.n);
    double mean = 0, sst = 0;
    for (unsigned i = 0; i < c.n; ++i)
      mean += c.y[i] / c.n;
    for (unsigned i = 0; i < c.n; ++i) {
      double d = c.y[i] - mean;
      sst += d * d;
    }
    check(got <= 1.01 * candidate + 1e-6 * sst, c.name,
          "actual float SSE is close to independently validated candidate");
    const double inverse = inverseError(actual, c.x[0], c.x[c.n - 1]);
    check(inverse <= 1e-4, c.name,
          "stored curve preserves concentration through 1025 inverse round "
          "trips");
    double rx[16], ry[16];
    for (unsigned i = 0; i < c.n; ++i) {
      rx[c.n - 1 - i] = c.x[i];
      ry[c.n - 1 - i] = c.y[i];
    }
    check(reverse.fit(c.algo, rx, ry, c.n, FitOptions(), &revReport), c.name,
          "reversed rows fit");
    for (int j = 0; j < 4; ++j)
      check(actual.coefficients().scalars[j] ==
                reverse.coefficients().scalars[j],
            c.name, "reversal preserves actual saved coefficients");
    std::printf("FIXTURE %s SSE=%.12g candidate=%.12g roundtrip=%.12g\n",
                c.name, got, candidate, inverse);
  }
}
void exactBlankUnitsAndDirections() {
  const double baseX[] = {0, .1, .5, 1, 2, 5, 10, 50};
  for (FittingAlgo algo : {FittingAlgo::Logist4P, FittingAlgo::MMF})
    for (double sx : {1e-6, 1., 1e6})
      for (double sy : {1e-6, 1., 1e6})
        for (bool falling : {false, true}) {
          double x[8], y[8];
          for (int i = 0; i < 8; ++i) {
            x[i] = baseX[i] * sx;
            double a = falling ? 170 : 12, d = falling ? 12 : 170;
            y[i] = (d + (a - d) / (1 + std::pow(baseX[i] / 2, 1.4))) * sy;
          }
          CalibEngine e;
          bool ok = e.fit(algo, x, y, 8, FitOptions());
          check(ok, "blank/units/direction", "finite exact curve fits");
          if (!ok)
            continue;
          double maxError = 0;
          for (int i = 0; i < 8; ++i)
            maxError =
                std::max(maxError, std::fabs(e.forward(x[i]) - y[i]) / sy);
          check(maxError < 1e-3, "blank/units/direction",
                "actual saved response remains accurate");
          check(inverseError(e, x[0], x[7]) < 1e-4, "blank/units/direction",
                "range and blank preserve concentration round trips");
        }
}
void smallObservedTailDoesNotBecomeAnArtificialPlateau() {
  double x[16], y[16];
  const double b = double(float(.0001));
  for (int i = 0; i < 16; ++i) {
    x[i] = std::exp(-2 + 4. * i / 15);
    y[i] = 10000 * b / (b + x[i]);
  }
  for (FittingAlgo algo : {FittingAlgo::Logist4P, FittingAlgo::MMF}) {
    CalibEngine e;
    bool ok = e.fit(algo, x, y, 16, FitOptions());
    check(ok, "small tail", "legitimate saturated tail fits");
    if (ok) {
      check(sse(e, x, y, 16) < 1e-8, "small tail",
            "small-tail response is retained");
      check(inverseError(e, x[0], x[15]) < 1e-4, "small tail",
            "small tail remains numerically invertible");
    }
  }
}
void successfulNoisyFitsCannotCollapseToSteps() {
  const double x[] = {1, 2, 3, 4, 5, 7}, y[] = {8.3, 10.3, 19, 16, 15.6, 19.8};
  for (FittingAlgo algo : {FittingAlgo::Logist4P, FittingAlgo::MMF}) {
    CalibEngine e;
    const double previousX[] = {0, 1, 2, 3}, previousY[] = {2, 5, 8, 11};
    check(e.fit(FittingAlgo::Linear, previousX, previousY, 4, FitOptions()),
          "noisy BOD", "previous calibration fits before attempting the curve");
    FitDiagnostics report;
    bool ok = e.fit(algo, x, y, 6, FitOptions(), &report);
    if (ok)
      check(inverseError(e, 1, 7) < 1e-4, "noisy BOD",
            "a successful fitted curve cannot hide a wide floating-point "
            "plateau");
    else {
      check(report.status == FitStatus::NonInvertible, "noisy BOD",
            "a converged but unresolved curve has an inverse diagnostic");
      check(e.forward(1) == 5, "noisy BOD",
            "an unresolved fitted curve retains the previous calibration");
    }
  }
}
void failuresDoNotOverwriteThePreviousCalibration() {
  CalibEngine e;
  const double x[] = {0, 1, 2, 3}, y[] = {2, 5, 8, 11};
  check(e.fit(FittingAlgo::Linear, x, y, 4, FitOptions()), "failure contract",
        "initial calibration fits");
  const double invalid[] = {-1, 1, 2, 3};
  check(!e.fit(FittingAlgo::MMF, invalid, y, 4, FitOptions()),
        "failure contract", "negative concentration is rejected");
  check(e.forward(1) == 5, "failure contract",
        "failed fitting retains previous calibration");
}
} // namespace
int main() {
  mappedCandidatesRemainAvailable();
  exactBlankUnitsAndDirections();
  smallObservedTailDoesNotBecomeAnArtificialPlateau();
  successfulNoisyFitsCannotCollapseToSteps();
  failuresDoNotOverwriteThePreviousCalibration();
  std::printf("ELISA sigmoid failures=%d\n", failures);
  return failures ? 1 : 0;
}

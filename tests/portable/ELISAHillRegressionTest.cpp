// Direct EXE numerical-code golden fixtures; production keeps no EXE dependency.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include "database/calibfit/codec/ModelCodec.hpp"
#include "database/calibfit/models/HillModel.hpp"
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
void originalOrangeCurve() {
  const double x[] = {118, 484, 664, 1004, 1231, 1372, 1582};
  const double y[] = {30, 58, 87, 115, 120, 142, 145};
  // Original dispatcher13? No: EXE Hill index10, complete fitting 48ca88,
  // default maxiter4000/tol.001. EXE order A,C,B; project order A,B,C.
  const double p[] = {26790.223559459882, 3145665.391117238, .6665819885230051};
  HillModel model;
  Coefficients c = {}, reverse = {};
  FitDiagnostics d, rd;
  check(model.fit_with_diagnostics(x, y, 7, FitOptions(), c, d),
        "Orange Hill fits");
  check(d.status == FitStatus::Success && d.iterations > 0,
        "Orange records actual solver success");
  double maxError = 0;
  for (int k = 0; k < 1025; ++k) {
    const double xx = 118 + (1582 - 118) * k / 1024.;
    const double expected = p[0] / (1 + std::pow(p[1] / xx, p[2]));
    const double prediction = model.forward(c, xx);
    maxError = std::max(maxError, std::fabs(prediction - expected) / 115.);
    check(std::isfinite(prediction), "Orange predicted response finite");
    const double inverse = model.inverse(c, prediction, Domain(118, 1582));
    check(std::isfinite(inverse) &&
              std::fabs(inverse - xx) < 1e-4 * (1582 - 118),
          "Orange serialized response inverts");
  }
  std::printf("Orange/Hill maximum normalized EXE response difference=%.12g\n",
              maxError);
  check(maxError < 1e-4,
        "Orange Hill matches original response within 1e-4 span");
  check(model.valid_on_domain(c, Domain(118, 1582)),
        "Orange coefficients remain legal floats");
  double rx[7], ry[7];
  for (int i = 0; i < 7; ++i) {
    rx[i] = x[6 - i];
    ry[i] = y[6 - i];
  }
  check(model.fit_with_diagnostics(rx, ry, 7, FitOptions(), reverse, rd),
        "Orange reversed samples fit");
  for (int i = 0; i < 3; ++i)
    check(c.scalars[i] == reverse.scalars[i],
          "Orange reversed coefficients identical");
}

void exactBlankAndUnits() {
  const double baseX[] = {0, .1, .3, 1, 3, 8, 16, 32, 64, 128};
  const double scales[] = {1e-6, 1.0, 1e6};
  HillModel model;
  for (double sx : scales)
    for (double sy : scales) {
      double x[10], y[10];
      for (int i = 0; i < 10; ++i) {
        x[i] = baseX[i] * sx;
        y[i] = sy * 140 * baseX[i] * baseX[i] / (64 + baseX[i] * baseX[i]);
      }
      Coefficients c = {};
      FitDiagnostics report;
      const bool ok =
          model.fit_with_diagnostics(x, y, 10, FitOptions(), c, report);
      check(ok && report.status == FitStatus::Success,
            "Hill exact blank and unit conversion remain usable");
      if (!ok)
        continue;
      for (int i = 0; i < 10; ++i)
        check(std::fabs(model.forward(c, x[i]) / sy - y[i] / sy) < .014,
              "Hill exact response remains accurate after unit conversion");
    }
}
void invalidCompatibilityDoesNotClaimSuccess() {
  solvers::ElisaHillFit compatibility;
  const double x[] = {1, 2, 3, 4}, flat[] = {2, 2, 2, 2};
  check(compatibility.solve(x, flat, 4).status != 0,
        "constant original initialization is rejected");
  const double invalid[] = {1, 2, std::numeric_limits<double>::quiet_NaN(), 4};
  check(compatibility.solve(x, invalid, 4).status != 0,
        "undefined original initialization is rejected");
  const double negative[] = {-1, 2, 3, 4};
  check(compatibility.solve(negative, flat, 4).status != 0,
        "negative concentration is rejected");
}

void otherOriginalPositiveFixtures() {
  // Frozen original complete-Hill results from the independently hash-pinned
  // machine-code audit. Only positive, same-domain parameter candidates apply.
  struct Fixture {
    const char *name;
    std::size_t n;
    double x[16], y[16], p[3];
  };
  const Fixture fixtures[] = {
      {"Hill_exact",
       15,
       {1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 40, 48, 64, 96, 128},
       {2.3778003678364974, 6.1258406211607586, 10.499540433908793,
        15.211627450251431, 25.017661129695778, 34.731645557061547,
        52.55369331656474, 67.604607571660196, 90.154931893876082,
        105.4099384455568, 116.03206805184075, 123.68918547060338,
        133.75229820053531, 143.98325520845, 148.92566671783968},
       {160.00000000137697, 20.000000000313182, 1.3999999999594683}},
      {"C01_datasets_Puromycin__Hill",
       6,
       {0.02, 0.059999999999999998, 0.11, 0.22, 0.56000000000000005,
        1.1000000000000001},
       {61.5, 102, 131, 155.5, 196, 203.5},
       {237.94736199974844, 0.085882375118093171, 0.73939528964208301}},
      {"C04_datasets_BOD__Hill",
       6,
       {1, 2, 3, 4, 5, 7},
       {8.3000000000000007, 10.300000000000001, 19, 16, 15.6,
        19.800000000000001},
       {21.40172384447273, 1.5183425665004748, 1.3162550189870037}},
      {"C05_datasets_DNase__Hill",
       8,
       {0.048828120000000003, 0.1953125, 0.390625, 0.78125, 1.5625, 3.125, 6.25,
        12.5},
       {0.017500000000000002, 0.1225, 0.21049999999999999, 0.3755,
        0.61149999999999993, 1.0099999999999998, 1.3490000000000002, 1.72},
       {2.3451812640997396, 4.4065482087336312, 0.96019462699902391}},
      {"C06_datasets_pressure__Hill",
       16,
       {20, 40, 60, 80, 120, 140, 160, 180, 200, 220, 240, 260, 300, 320, 340,
        360},
       {0.0011999999999999999, 0.0060000000000000001, 0.029999999999999999,
        0.089999999999999997, 0.75, 1.8500000000000001, 4.2000000000000002,
        8.8000000000000007, 17.300000000000001, 32.100000000000001, 57, 96, 247,
        376, 558, 806},
       {26770.413487958282, 608.83960176904259, 6.6082608236140734}},
      {"C16_datasets_Loblolly__Hill",
       6,
       {3, 5, 10, 15, 20, 25},
       {4.5099999999999998, 10.890000000000001, 28.719999999999999,
        41.740000000000002, 52.700000000000003, 60.920000000000002},
       {88.27515988442299, 15.752365504081229, 1.6979084926894743}},
  };
  const HillModel model;
  for (const Fixture &f : fixtures) {
    Coefficients c = {};
    FitDiagnostics report;
    const bool ok =
        model.fit_with_diagnostics(f.x, f.y, f.n, FitOptions(), c, report);
    check(ok, "normal original-compatible Hill fixture fits");
    if (!ok)
      continue;
    const double span =
        *std::max_element(f.y, f.y + f.n) - *std::min_element(f.y, f.y + f.n);
    double maxError = 0;
    for (int k = 0; k < 1025; ++k) {
      const double x = f.x[0] + (f.x[f.n - 1] - f.x[0]) * k / 1024.;
      const double expected = f.p[0] / (1 + std::pow(f.p[1] / x, f.p[2]));
      maxError =
          std::max(maxError, std::fabs(model.forward(c, x) - expected) / span);
    }
    if (maxError >= 1e-4)
      std::printf("%s response error=%g\n", f.name, maxError);
    check(maxError < 1e-4,
          "normal Hill original-response compatibility is retained");
  }
}

void originalDecreasingCurves() {
  // Original PE SHA256 4ed1565a7c4e1b06207532d2f16f4e6d69eb04571f5d80b0b49fc552cf9b9bc1.
  // Frozen dispatcher 0x48ca88, unweighted/maxiter4000/tol.001;
  // original parameter order is A,C,B. The EXE is not needed by this test.
  struct Fixture {
    const char *name;
    std::size_t n;
    double x[16], y[16], p[3];
  };
  const Fixture fixtures[] = {
      {"C03_datasets_Indometh__Hill",
       11,
       {0.25, 0.5, 0.75, 1, 1.25, 2, 3, 4, 5, 6, 8},
       {1.5, 0.93999999999999995, 0.78000000000000003, 0.47999999999999998,
        0.37, 0.19, 0.12, 0.11, 0.080000000000000002, 0.070000000000000007,
        0.050000000000000003},
       {2.1545687764113373, 0.44223339551403568, -1.4360213587674684}},
      {"C07_drc_ryegrass__Hill",
       6,
       {0.93999999999999995, 1.8799999999999999, 3.75, 7.5, 15, 30},
       {7.6732804233333338, 6.4145502643333332, 3.014682539666667,
        1.0339285713333333, 0.6791666666666667, 0.30333333333333334},
       {8.412635181489124, 3.0151885012105009, -2.1571277601237737}},
      {"C08_drc_auxins__Hill",
       6,
       {0.03125, 0.0625, 0.125, 0.25, 0.5, 1},
       {1.0666666666666667, 0.62333333333333341, 0.30333333333333334, 0.12,
        0.073333333333333334, 0.046666666666666669},
       {2.1972562442475927, 0.029912024370195765, -1.2735280941739167}},
      {"C09_drc_lepidium__Hill",
       6,
       {0.625, 1.25, 2.5, 7.5, 10, 20},
       {10.466666666666667, 9.8833333333333329, 8.4500000000000011,
        4.8666666666666663, 4.1833333333333336, 3.6999999999999997},
       {12.629583271389222, 5.090737165995451, -0.82692144224474307}},
      {"C10_drc_vinclozolin__Hill",
       8,
       {0.025000000000000001, 0.050000000000000003, 0.10000000000000001,
        0.20000000000000001, 0.39000000000000001, 0.78000000000000003,
        1.5600000000000001, 3.1299999999999999},
       {908, 997, 744, 567, 314, 325, 146, 113},
       {1107.7374599774494, 0.21759842834140461, -0.94670212956471889}},
      {"C11_drc_lettuce__Hill",
       6,
       {0.32000000000000001, 1, 3.2000000000000002, 10, 32, 100},
       {1.101, 1.2495000000000001, 0.86949999999999994, 0.69950000000000001,
        0.52400000000000002, 0.35949999999999999},
       {1.3217476307366307, 14.854862672294406, -0.56849544779205308}},
      {"C13_drc_acidiq__Hill",
       8,
       {39.0625, 78.125, 156.25, 312.5, 625, 1250, 2500, 5000},
       {0.292945399, 0.2840803223333333, 0.28095256366666671,
        0.17337351066666665, 0.087500980999999992, 0.050323108333333338,
        0.040764370000000001, 0.023029505333333335},
       {0.31111189063907962, 397.59724428006166, -1.5636411047952072}},
      {"C14_drc_G_aparine__Hill",
       10,
       {3.1600000000000001, 6.3200000000000003, 12.67, 25.34, 50.68,
        101.34999999999999, 202.69999999999999, 405.39999999999998,
        810.79999999999995, 1621.5999999999999},
       {1019.2, 913.79999999999995, 980, 852.20000000000005, 742.79999999999995,
        646.70000000000005, 533.5, 528.10000000000002, 529.5,
        503.30000000000001},
       {2609.4243476869174, 0.32937286813106514, -0.18303427974294495}},
      {"C15_drc_S_capricornutum__Hill",
       5,
       {5, 10, 20, 40, 80},
       {120.06666666666666, 75.666666666666671, 44.066666666666663,
        14.033333333333331, 4.4433333333333334},
       {168.06287543938066, 9.1149006805675228, -1.494850388536674}},
  };
  const HillModel model;
  for (const Fixture &f : fixtures) {
    Coefficients c = {}, reverse = {};
    FitDiagnostics report, reverseReport;
    check(model.fit_with_diagnostics(f.x, f.y, f.n, FitOptions(), c, report),
          "decreasing original Hill fixture fits");
    if (report.status != FitStatus::Success)
      continue;
    check(c.scalars[0] > 0 && c.scalars[1] < 0 && c.scalars[2] > 0,
          "decreasing fixture retains a negative serialized exponent");
    const Domain domain(f.x[0], f.x[f.n - 1]);
    check(model.valid_on_domain(c, domain),
          "negative exponent remains invertible throughout its domain");
    const double responseSpan =
        *std::max_element(f.y, f.y + f.n) - *std::min_element(f.y, f.y + f.n);
    double maxResponse = 0, maxInverse = 0;
    for (int k = 0; k <= 1024; ++k) {
      const double x =
          std::exp(std::log(domain.low) +
                   (std::log(domain.high) - std::log(domain.low)) * k / 1024.);
      const double expected = f.p[0] / (1 + std::pow(f.p[1] / x, f.p[2]));
      maxResponse =
          std::max(maxResponse,
                   std::fabs(model.forward(c, x) - expected) / responseSpan);
      maxInverse = std::max(maxInverse,
                            std::fabs(model.inverse(c, expected, domain) - x) /
                                (domain.high - domain.low));
    }
    if (maxResponse >= 1e-4 || maxInverse >= 1e-4)
      std::printf("%s response=%g inverse=%g\n", f.name, maxResponse,
                  maxInverse);
    check(maxResponse < 1e-4, "decreasing Hill agrees with original response");
    check(maxInverse < 1e-4,
          "same original response recovers its concentration");
    double rx[16], ry[16];
    for (std::size_t i = 0; i < f.n; ++i) {
      rx[i] = f.x[f.n - 1 - i];
      ry[i] = f.y[f.n - 1 - i];
    }
    check(model.fit_with_diagnostics(rx, ry, f.n, FitOptions(), reverse,
                                     reverseReport),
          "decreasing fixture reversed rows fit");
    for (int j = 0; j < 3; ++j)
      check(c.scalars[j] == reverse.scalars[j],
            "decreasing Hill stored coefficients are row-order invariant");
  }
}

void decreasingBlankAndUnits() {
  const HillModel model;
  const double baseX[] = {0, .1, .3, 1, 3, 8, 16, 32, 64, 128};
  const double scales[] = {1e-6, 1, 1e6};
  for (double sx : scales)
    for (double sy : scales) {
      double x[10], y[10];
      for (int i = 0; i < 10; ++i) {
        x[i] = baseX[i] * sx;
        y[i] = sy * 140 * 64 / (64 + baseX[i] * baseX[i]);
      }
      Coefficients c = {};
      FitDiagnostics report;
      check(model.fit_with_diagnostics(x, y, 10, FitOptions(), c, report),
            "decreasing Hill handles a zero blank and unit conversion");
      if (report.status != FitStatus::Success)
        continue;
      check(c.scalars[1] < 0, "decreasing blank fit chooses negative exponent");
      for (int i = 0; i < 10; ++i) {
        check(std::fabs(model.forward(c, x[i]) / sy - y[i] / sy) < .014,
              "decreasing Hill response survives unit conversion");
        const double recovered =
            model.inverse(c, model.forward(c, x[i]), Domain(0, x[9]));
        check(std::isfinite(recovered) &&
                  std::fabs(recovered - x[i]) < 1e-4 * x[9],
              "decreasing Hill serialized curve round trips concentration");
      }
      check(model.forward(c, 0) == c.scalars[0],
            "decreasing Hill zero-concentration limit is its upper response");
    }
}

void signedExponentDomainAndFailure() {
  const HillModel model;
  Coefficients c = {};
  const double parameters[] = {100, -2, 10};
  set_scalars(c, parameters, 3);
  check(model.valid(c) && model.valid_on_domain(c, Domain(0, 20)),
        "negative exponent is a legal stored Hill model");
  check(model.forward(c, 0) == 100 && model.forward(c, 10) == 50,
        "decreasing Hill obeys zero limit and half concentration");
  check(std::isnan(model.forward(c, -1)),
        "negative concentration is undefined for a loaded Hill curve");
  check(model.inverse(c, 200, Domain(0, 20)) == 0,
        "above decreasing response range clamps to lower concentration");
  check(model.inverse(c, -1, Domain(0, 20)) == 20,
        "below decreasing response range clamps to upper concentration");
  check(std::fabs(model.inverse(c, 50, Domain()) - 10) < 1e-12,
        "negative exponent supports unbounded analytic inverse");
  c.scalars[1] = 0;
  check(!model.valid(c) && std::isnan(model.forward(c, 1)),
        "zero exponent is a constant, invalid Hill curve");
  set_scalars(c, parameters, 3);
  const double x[] = {0, 1, 2, 3}, flat[] = {10, 10, 10, 10};
  FitDiagnostics report;
  check(!model.fit_with_diagnostics(x, flat, 4, FitOptions(), c, report) &&
            report.status == FitStatus::NonInvertible,
        "constant Hill calibration reports noninvertibility");
  for (int i = 0; i < 3; ++i)
    check(c.scalars[i] == parameters[i],
          "failed Hill fit preserves caller coefficients");
  const double duplicates[] = {0, 1, 1, 3}, y[] = {100, 90, 80, 70};
  check(!model.fit_with_diagnostics(duplicates, y, 4, FitOptions(), c, report),
        "direct Hill fitting rejects repeated concentration values");
}

void extremeConcentrationScaleInverse() {
  const HillModel model;
  // Exact binary powers make the reference independent of logarithmic
  // inversion. x/c = 2^(+/-1100) cannot be represented as a double, while
  // both x and c and the response are finite. Test both exponent signs.
  for (int side : {-1, 1})
    for (int direction : {-1, 1}) {
      const int centerPower = side * 100, targetPower = -side * 1000;
      const double exponent = direction / 64.0;
      const double parameters[] = {128, exponent, std::ldexp(1.0, centerPower)};
      Coefficients c = {};
      set_scalars(c, parameters, 3);
      const double response =
          128.0 / (1.0 + std::exp2((centerPower - targetPower) * exponent));
      const double expected = std::ldexp(1.0, targetPower);
      const double recovered = model.inverse(c, response, Domain());
      check(std::isfinite(recovered) && recovered > 0.0 &&
                std::fabs(recovered / expected - 1.0) < 1e-7,
            "Hill inverse avoids intermediate overflow and underflow");
    }
}

} // namespace
int main() {
  originalOrangeCurve();
  originalDecreasingCurves();
  decreasingBlankAndUnits();
  signedExponentDomainAndFailure();
  extremeConcentrationScaleInverse();
  otherOriginalPositiveFixtures();
  exactBlankAndUnits();
  invalidCompatibilityDoesNotClaimSuccess();
  return failures ? 1 : 0;
}

#include "database/calibfit/codec/ModelCodec.hpp"
#include "database/calibfit/models/Exp5PModel.hpp"
#include "database/calibfit/models/ExpModel.hpp"
#include "database/calibfit/models/LinearModel.hpp"
#include "database/calibfit/models/LogModel.hpp"
#include "database/calibfit/models/Logist3PModel.hpp"
#include "database/calibfit/models/Logist4PModel.hpp"
#include "database/calibfit/models/Logist5PModel.hpp"
#include "database/calibfit/models/PowerModel.hpp"

#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <limits>

// The model contract test links the portable core without a wire backend.
namespace calibfit {
namespace codec {
bool encode(const Coefficients &, std::uint8_t *, std::size_t, std::size_t *) {
  return false;
}
bool decode(const std::uint8_t *, std::size_t, Coefficients &) { return false; }
} // namespace codec
} // namespace calibfit

namespace {
int failures = 0;

void check(bool condition, const char *message) {
  if (!condition) {
    std::fprintf(stderr, "FAIL: %s\n", message);
    ++failures;
  }
}

calibfit::Coefficients scalars(std::initializer_list<double> values) {
  calibfit::Coefficients c{};
  double parameters[calibfit::Limits::max_scalars] = {};
  unsigned i = 0;
  for (double value : values)
    parameters[i++] = value;
  calibfit::set_scalars(c, parameters, int(values.size()));
  return c;
}

bool near(double actual, double expected) {
  return std::isfinite(actual) && std::abs(actual - expected) < 1e-5;
}

void fourParameterSlopeDirection() {
  calibfit::Logist4PModel model;
  const auto rising = scalars({101, -1, 50, 1});
  const auto falling = scalars({1, -1, 50, 101});
  const calibfit::Domain domain(10, 100);
  check(near(model.inverse(rising, 51, domain), 50),
        "4P negative exponent rising inverse follows its actual slope");
  check(near(model.inverse(falling, 51, domain), 50),
        "4P negative exponent falling inverse follows its actual slope");
  check(near(model.inverse(rising, -100, domain), 10),
        "4P below-range response maps to the rising low endpoint");
  check(near(model.inverse(rising, 200, domain), 100),
        "4P above-range response maps to the rising high endpoint");
  check(std::isnan(model.inverse(rising, 51, calibfit::Domain(0, 100))),
        "4P rejects an undefined blank for a negative exponent");
  check(std::isnan(model.inverse(
            rising, std::numeric_limits<double>::quiet_NaN(), domain)),
        "4P NaN response cannot become an endpoint concentration");

  const auto zeroBaseline = scalars({100, -1, 50, 0});
  check(near(model.inverse(zeroBaseline, 50, calibfit::Domain()), 50),
        "4P zero-baseline analytic inverse works without a domain");
  check(near(model.inverse(zeroBaseline, 200, domain), 100),
        "4P zero-baseline above-range response reaches the rising endpoint");
  check(near(model.inverse(zeroBaseline, -1, domain), 10),
        "4P zero-baseline below-range response reaches the rising endpoint");
  check(near(model.inverse(scalars({-100, 1, 50, 0}), -50, domain), 50),
        "4P valid-domain inverse also permits negative asymptote responses");
}

void fiveParameterWholeDomain() {
  calibfit::Logist5PModel model;
  const auto falling = scalars({101, 1, 10, 1, 2});
  const calibfit::Domain domain(0, 20);
  // Independently specified standard 5PL: 1+100/(1+x/10)^2.
  const double at16 = 1 + 100 / (2.6 * 2.6);
  check(near(model.forward(falling, 16), at16),
        "5PL uses the standard denominator exponent");
  check(near(model.inverse(falling, at16, domain), 16),
        "5PL inverts an independent standard response");
  check(model.valid_on_domain(falling, domain) &&
            model.forward(falling, 0) == 101,
        "positive-exponent 5PL has a continuous upper blank");
  const auto rising = scalars({101, -1, 10, 1, 2});
  check(model.valid_on_domain(rising, domain) && model.forward(rising, 0) == 1,
        "negative-exponent 5PL has a continuous lower blank");
  check(near(model.inverse(rising, 1 + 100 / 4., domain), 10),
        "negative-exponent 5PL follows its increasing response");
  check(model.inverse(falling, 1000, domain) == 0 &&
            model.inverse(falling, -1000, domain) == 20 &&
            model.inverse(rising, -1000, domain) == 0 &&
            model.inverse(rising, 1000, domain) == 20,
        "5PL clamps outside responses in the correct direction");
  for (const auto &invalid :
       {scalars({101, 0, 10, 1, 2}), scalars({101, 1, 0, 1, 2}),
        scalars({101, 1, 10, 1, 0}), scalars({1, 1, 10, 1, 2})})
    check(!model.valid_on_domain(invalid, domain),
          "5PL rejects singular or constant parameter combinations");
  check(!model.valid_on_domain(falling, calibfit::Domain(-1, 20)),
        "5PL concentration domain excludes negative inputs");
  check(std::isnan(model.inverse(
            falling, std::numeric_limits<double>::quiet_NaN(), domain)),
        "5PL undefined response cannot become an endpoint");
}

void exponentialWholeDomain() {
  calibfit::Exp5PModel model;
  check(std::isnan(model.inverse(scalars({1, 2, -3, 1, 0}), 1.5,
                                 calibfit::Domain(1, 10))),
        "Exp5 inverse checks the interior derivative minimum");
  check(std::isnan(model.inverse(scalars({1, -1, 0, 0, 0}), 1,
                                 calibfit::Domain(0, 10))),
        "Exp5 cannot invert across a divergent blank limit");
  check(std::isnan(model.inverse(scalars({1, 10, 6, 1, 0}), 1,
                                 calibfit::Domain(0, 10))),
        "Exp5 blank checks derivative reversals arbitrarily close to zero");
  check(
      near(model.inverse(scalars({1, 1, 0, 0, 0}), 5, calibfit::Domain(0, 10)),
           5),
      "Exp5 retains a continuous linear blank curve");
  check(near(model.inverse(scalars({1, 1, -1, 0, 0}), std::exp(-2.0),
                           calibfit::Domain(0, 1)),
             std::exp(-1.0)),
        "Exp5 admits a continuous quadratic log polynomial at zero");
  check(
      near(model.inverse(scalars({-1, 1, 0, 0, 5}), 0, calibfit::Domain(0, 10)),
           5),
      "Exp5 supports a decreasing continuous blank with negative amplitude");
  check(
      model.valid_on_domain(scalars({1, 3, -3, 1, 0}), calibfit::Domain(1, 10)),
      "Exp5 isolated zero derivatives preserve strict monotonicity");
  check(std::isnan(
            model.inverse(scalars({1, 1, 0, 0, 0}), 5, calibfit::Domain())),
        "Exp5 bisection requires a configured search domain");
}

void scalarParameterDomains() {
  const calibfit::Domain positive(1, 10), blank(0, 10), point(1, 1);
  calibfit::LinearModel linear;
  check(!linear.valid_on_domain(scalars({0, 1}), point),
        "linear inverse rejects a singular slope even for a point range");
  check(linear.valid_on_domain(scalars({-2, 1}), calibfit::Domain(-10, -1)),
        "linear calibration permits decreasing curves and negative inputs");

  calibfit::ExpModel exponential;
  check(!exponential.valid_on_domain(scalars({-1, 1}), positive),
        "exponential inverse requires a positive amplitude");
  check(!exponential.valid_on_domain(scalars({1, 0}), point),
        "exponential inverse requires a nonzero exponent coefficient");
  check(exponential.valid_on_domain(scalars({2, -1}), blank),
        "exponential calibration permits a decreasing curve and a blank");

  calibfit::LogModel logarithm;
  check(!logarithm.valid_on_domain(scalars({1, 0}), point),
        "logarithmic inverse rejects a singular slope in a point range");
  check(!logarithm.valid_on_domain(scalars({1, 2}), blank),
        "logarithmic calibration requires strictly positive concentrations");
  check(logarithm.valid_on_domain(scalars({1, -2}), positive),
        "logarithmic calibration permits a decreasing response");

  calibfit::PowerModel power;
  check(!power.valid_on_domain(scalars({-1, 2}), positive),
        "power inverse requires a positive amplitude");
  check(!power.valid_on_domain(scalars({1, 2}), calibfit::Domain(-1, 10)),
        "power calibration cannot silently turn negative inputs into blanks");
  check(!power.valid_on_domain(scalars({1, 0}), point),
        "power inverse rejects a zero exponent in a point range");
  check(power.valid_on_domain(scalars({1, 2}), blank),
        "positive power curves have a continuous blank");
  check(!power.valid_on_domain(scalars({1, -2}), blank),
        "negative power curves cannot contain zero");
  check(power.valid_on_domain(scalars({1, -2}), positive),
        "negative power curves remain available on a positive domain");

  calibfit::Logist3PModel logistic;
  check(!logistic.valid_on_domain(scalars({100, -1, 1}), positive),
        "3P calibration rejects a nonpositive denominator coefficient");
  check(logistic.valid_on_domain(scalars({100, 1, 1}), calibfit::Domain(-1, 1)),
        "3P mathematical domain includes finite negative concentrations");
}

void analyticEndpointResponses() {
  const double largest = std::numeric_limits<double>::max();
  const calibfit::Domain domain(1, 10);
  calibfit::ExpModel exponential;
  check(exponential.inverse(scalars({1e-30, 1}), largest, domain) == 10,
        "exponential response beyond a finite endpoint avoids ratio overflow");
  check(exponential.inverse(scalars({1, -1}), largest, domain) == 1,
        "decreasing exponential maps a high response to the low endpoint");
  check(
      near(exponential.inverse(scalars({1, 1}), std::exp(20.0),
                               calibfit::Domain(10, 1)),
           20),
      "exponential analytic inverse stays unbounded without an ordered domain");

  calibfit::PowerModel power;
  check(power.inverse(scalars({1, 0.5}), largest, domain) == 10,
        "power response beyond a finite endpoint avoids exponent overflow");
  check(power.inverse(scalars({1, -0.5}), largest, domain) == 1,
        "negative power exponent maps a high response to the low endpoint");
  check(near(power.inverse(scalars({1, 0.5}), 4, calibfit::Domain(10, 1)), 16),
        "power analytic inverse stays unbounded without an ordered domain");

  calibfit::LogModel logarithm;
  check(logarithm.inverse(scalars({0, 1}), largest, domain) == 10,
        "logarithmic high response returns the exact configured endpoint");
  check(logarithm.inverse(scalars({0, -1}), -largest, domain) == 10,
        "decreasing logarithm returns the exact upper concentration endpoint");
  check(near(logarithm.inverse(scalars({0, 1}), std::log(120.0),
                               calibfit::Domain(100, 10)),
             120),
        "logarithmic analytic inverse stays unbounded for a reversed domain");
  check(std::isnan(
            logarithm.inverse(scalars({0, 1}), 1, calibfit::Domain(0, 10))),
        "logarithmic inverse rejects a configured domain containing zero");
}
} // namespace

int main() {
  fourParameterSlopeDirection();
  fiveParameterWholeDomain();
  exponentialWholeDomain();
  scalarParameterDomains();
  analyticEndpointResponses();
  if (failures)
    return 1;
  std::puts("Model domain contracts passed");
  return 0;
}

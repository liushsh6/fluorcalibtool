// The firmware adapter over the real nanopb backend, built as strict C++11
// without exceptions or RTTI. Run by tools/verify-calibfit.sh.
#include "../portable/CoefficientCodecChecks.hpp"
#include <cmath>
#include <cstdio>
#include <cstring>

#include "database/calibfit/iface/McuModelAdapter.hpp"

namespace {

using namespace calibfit;

int failures = 0;

void check(bool condition, const char *what, int algo = 0) {
  if (condition)
    return;
  std::printf("FAILED: %s (algo %d)\n", what, algo);
  ++failures;
}

const double kX[] = {1, 2, 4, 8, 16, 32, 64, 128};
const double kKnots[] = {8.0, 32.0};

void samples(int id, double *y) {
  for (int i = 0; i < 8; ++i) {
    const double x = kX[i];
    y[i] = id >= 11 ? 4.0 + x + 0.5 * (x > 8 ? x - 8 : 0) +
                          0.2 * (x > 32 ? x - 32 : 0)
                    : 1.0 + 100.0 * x / (20.0 + x);
  }
}

FitOptions optionsFor(int id) {
  FitOptions options;
  if (id >= 11) {
    options.knots = kKnots;
    options.knot_count = 2;
  }
  return options;
}

void everyModelRoundTrips() {
  for (int id = 1; id <= 13; ++id) {
    const FittingAlgo algo = static_cast<FittingAlgo>(id);
    double y[8];
    samples(id, y);
    McuModelAdapter fitted;
    fitted.setDomain(1.0, 128.0);
    check(fitted.fit(algo, kX, y, 8, optionsFor(id)), "fit", id);
    check(std::isfinite(fitted.calculate_deviation_r2()), "deviation", id);

    // The call sequence of the firmware measurement page.
    std::uint8_t bytes[Limits::max_proto_bytes];
    std::size_t size = 0;
    check(fitted.serialize(bytes, sizeof(bytes), &size), "serialize", id);
    McuModelAdapter stored;
    check(stored.create(algo, bytes, size), "create", id);
    stored.setDomain(1.0, 128.0);
    check(stored.forward(10.0) == fitted.forward(10.0), "forward after create",
          id);
    check(stored.inverse(y[3]) == fitted.inverse(y[3]), "inverse after create",
          id);

    static fluor_Fitting message;
    check(fitted.toProto(message), "toProto", id);
    check(message.method == id, "message method", id);
    McuModelAdapter decoded;
    check(decoded.createFromProto(message), "createFromProto", id);
    check(decoded.inverse(y[3]) == fitted.inverse(y[3]),
          "inverse after message", id);
  }
}

void repeatedFitsDoNotGrow() {
  const double degree5Knot = 16.0;
  double y[8];
  for (int i = 0; i < 8; ++i)
    y[i] = 2.0 + 3.0 * kX[i];
  FitOptions options;
  options.degree = 5;
  options.knots = &degree5Knot;
  options.knot_count = 1;
  McuModelAdapter model;
  model.setDomain(1.0, 128.0);
  std::uint8_t first[Limits::max_proto_bytes], second[Limits::max_proto_bytes];
  std::size_t firstSize = 0, secondSize = 0;
  if (!model.fit(FittingAlgo::Poly, kX, y, 8, options)) {
    // A linear response may fail the degree-5 monotonicity proof; degree 2
    // cannot.
    options.degree = 2;
    check(model.fit(FittingAlgo::Poly, kX, y, 8, options), "poly fit");
  }
  check(model.serialize(first, sizeof(first), &firstSize), "first serialize");
  check(model.fit(FittingAlgo::Poly, kX, y, 8, options), "poly refit");
  check(model.serialize(second, sizeof(second), &secondSize),
        "second serialize");
  check(firstSize == secondSize && !std::memcmp(first, second, firstSize),
        "refit encodes the same bytes");
}

void failuresKeepTheCalibration() {
  double y[8];
  samples(1, y);
  McuModelAdapter model;
  model.setDomain(1.0, 128.0);
  check(model.fit(FittingAlgo::Linear, kX, y, 8), "valid fit");
  const double before = model.forward(10.0);

  const std::uint8_t garbage[] = {0xff, 0xff, 0xff};
  // The previous format: two fixed32 fields.
  const std::uint8_t oldFormat[] = {0x0d, 0, 0, 0x80, 0x3f,
                                    0x15, 0, 0, 0x80, 0x3f};
  check(!model.create(FittingAlgo::Linear, nullptr, 0), "empty load");
  check(!model.create(FittingAlgo::Linear, garbage, sizeof(garbage)),
        "garbage");
  check(!model.create(FittingAlgo::Linear, oldFormat, sizeof(oldFormat)),
        "old format");
  check(!model.fit(FittingAlgo::MMF, kX, y, 3), "too few points");
  check(model.forward(10.0) == before, "calibration survives");
  check(model.algo() == FittingAlgo::Linear, "algorithm survives");
  check(std::isfinite(model.calculate_deviation_r2()), "samples survive");

  std::uint8_t bytes[Limits::max_proto_bytes];
  std::size_t size = 0;
  check(model.serialize(bytes, sizeof(bytes), &size), "serialize");
  check(model.create(FittingAlgo::Linear, bytes, size), "reload");
  check(std::isnan(model.calculate_deviation_r2()), "loading discards samples");
}

} // namespace

int main() {
  check(coefficientCodecChecks(), "coefficient codec metadata");
  everyModelRoundTrips();
  repeatedFitsDoNotGrow();
  failuresKeepTheCalibration();
  std::printf("sizeof(McuModelAdapter)=%u sizeof(fluor_Fitting)=%u\n",
              unsigned(sizeof(McuModelAdapter)),
              unsigned(sizeof(fluor_Fitting)));
  if (!failures)
    std::printf("PASS\n");
  return failures ? 1 : 0;
}

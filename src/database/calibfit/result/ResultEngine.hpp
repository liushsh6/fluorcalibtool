#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

#include "../core/Domain.hpp"

// Portable, allocation-free result calculation used by Qt and STM32H7.
// The fitting model is provided by the existing shared CalibEngine adapters.
namespace calibfit {
namespace result {
enum class Status : std::uint8_t {
  Valid = 0,
  BelowMeasuringRange,
  AboveMeasuringRange,
  InvalidResponse,
  InvalidCurve,
  InverseFailed,
  NotClassified
};

struct Range {
  double minValue;
  double maxValue;
  bool isNormal;
};

struct Result {
  double response = std::numeric_limits<double>::quiet_NaN();
  double concentration = std::numeric_limits<double>::quiet_NaN();
  Status status = Status::InvalidResponse;
  bool isNormal = false;
  int matchedRange = -1;
};

namespace detail {
// Shared adapters expose the full model contract. Plain application-specific
// models that only provide forward/inverse retain their existing interface.
template <class Model>
auto usable_domain(const Model &model, const Domain &domain, int)
    -> decltype(model.valid_on_domain(domain), bool()) {
  return model.valid_on_domain(domain);
}
template <class Model> bool usable_domain(const Model &, const Domain &, long) {
  return true;
}
} // namespace detail

// Boundaries refer to *concentration* even on decreasing response curves.
// Outside the calibrated domain, expose an explicit status instead of
// presenting the endpoint as a valid concentration.
template <class Model>
Result evaluate(const Model &model, double response, double lineMin,
                double lineMax, const Range *ranges, std::size_t count) {
  Result out;
  out.response = response;
  if (!std::isfinite(response))
    return out;
  if (!std::isfinite(lineMin) || !std::isfinite(lineMax) ||
      !(lineMin < lineMax)) {
    out.status = Status::InvalidCurve;
    return out;
  }
  if (!detail::usable_domain(model, Domain(lineMin, lineMax), 0)) {
    out.status = Status::InvalidCurve;
    return out;
  }
  const double yLow = model.forward(lineMin);
  const double yHigh = model.forward(lineMax);
  if (!std::isfinite(yLow) || !std::isfinite(yHigh) || yLow == yHigh) {
    out.status = Status::InvalidCurve;
    return out;
  }
  const bool increasing = yHigh > yLow;
  if ((increasing && response < yLow) || (!increasing && response > yLow)) {
    out.concentration = lineMin;
    out.status = Status::BelowMeasuringRange;
    return out;
  }
  if ((increasing && response > yHigh) || (!increasing && response < yHigh)) {
    out.concentration = lineMax;
    out.status = Status::AboveMeasuringRange;
    return out;
  }
  out.concentration = model.inverse(response);
  if (!std::isfinite(out.concentration)) {
    out.status = Status::InverseFailed;
    return out;
  }
  if (out.concentration < lineMin || out.concentration > lineMax) {
    out.status = Status::InverseFailed;
    return out;
  }
  if (!ranges || count == 0) {
    out.status = Status::NotClassified;
    return out;
  }
  // Adjacent ranges are [min,max), with the global highest max inclusive.
  double highest = -std::numeric_limits<double>::infinity();
  for (std::size_t i = 0; i < count; ++i) {
    if (!std::isfinite(ranges[i].minValue) ||
        !std::isfinite(ranges[i].maxValue) ||
        !(ranges[i].minValue < ranges[i].maxValue)) {
      out.status = Status::InvalidCurve;
      return out;
    }
    if (ranges[i].maxValue > highest)
      highest = ranges[i].maxValue;
  }
  // Overlapping intervals can describe different patient groups.
  // Without a patient-group discriminator, do not infer a classification.
  for (std::size_t i = 0; i < count; ++i)
    for (std::size_t j = 0; j < i; ++j)
      if (ranges[i].minValue < ranges[j].maxValue &&
          ranges[j].minValue < ranges[i].maxValue) {
        out.status = Status::NotClassified;
        return out;
      }
  for (std::size_t i = 0; i < count; ++i) {
    const auto &r = ranges[i];
    if (out.concentration >= r.minValue &&
        (out.concentration < r.maxValue ||
         (out.concentration == r.maxValue && r.maxValue == highest))) {
      if (out.matchedRange >= 0) {
        out.status = Status::NotClassified;
        out.isNormal = false;
        out.matchedRange = -1;
        return out;
      }
      out.matchedRange = static_cast<int>(i);
      out.isNormal = r.isNormal;
    }
  }
  out.status = out.matchedRange >= 0 ? Status::Valid : Status::NotClassified;
  return out;
}

} // namespace result
} // namespace calibfit

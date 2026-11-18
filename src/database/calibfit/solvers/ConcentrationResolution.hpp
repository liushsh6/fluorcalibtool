#pragma once

#include <algorithm>
#include <cmath>
#include <limits>

#include "../iface/ICalibModel.hpp"

namespace calibfit {
namespace solvers {

// A finite monotone formula can still lose concentration information when its
// stored float coefficients make broad response plateaus. Inspect the actual
// model forward/inverse pair before publishing such a fitted candidate.
inline bool resolves_concentration(const ICalibModel &model,
                                   const Coefficients &candidate,
                                   const Domain &domain, const double *samples,
                                   std::size_t count) {
  if (!samples || !count || !model.valid_on_domain(candidate, domain))
    return false;
  const double span = domain.high - domain.low;
  if (!(span > 0.0))
    return false;
  const double tolerance =
      1e-4 * span + 32.0 * std::numeric_limits<double>::epsilon() *
                        std::max(std::fabs(domain.low), std::fabs(domain.high));
  const auto identifiable = [&](double concentration) {
    const double response = model.forward(candidate, concentration);
    const double recovered = model.inverse(candidate, response, domain);
    return std::isfinite(response) && std::isfinite(recovered) &&
           std::fabs(recovered - concentration) <= tolerance;
  };
  double minPositive =
      domain.low > 0.0 ? domain.low : std::numeric_limits<double>::infinity();
  for (std::size_t i = 0; i < count; ++i) {
    if (!identifiable(samples[i]))
      return false;
    if (samples[i] > 0.0)
      minPositive = std::min(minPositive, samples[i]);
  }
  for (int i = 0; i <= 64; ++i) {
    const double fraction = double(i) / 64.0;
    if (!identifiable(domain.low + span * fraction))
      return false;
    // A zero blank remains valid. Logarithmic probes begin at the smallest
    // positive calibrator rather than dropping that part of the inspection.
    if (std::isfinite(minPositive) && minPositive < domain.high &&
        !identifiable(std::exp(std::log(minPositive) +
                               (std::log(domain.high) - std::log(minPositive)) *
                                   fraction)))
      return false;
  }
  return true;
}

} // namespace solvers
} // namespace calibfit

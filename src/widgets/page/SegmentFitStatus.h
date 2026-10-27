#pragma once

namespace calibfit {

enum class SegmentFitStatus {
  Unconfigured,
  Configured,
  Fitted,
};

constexpr SegmentFitStatus resolveSegmentFitStatus(bool hasConfiguration,
                                                   bool hasMatchingFit) {
  return hasMatchingFit ? SegmentFitStatus::Fitted
       : hasConfiguration ? SegmentFitStatus::Configured
                          : SegmentFitStatus::Unconfigured;
}

} // namespace calibfit

#ifndef NORMALRANGE_H
#define NORMALRANGE_H

#include "RangePo.h"
#include <cmath>

// One normal range is required within each reusable reference range profile.
namespace normal_range {

inline int count(const RangePtrVect &ranges) {
  int checked = 0;
  for (const auto &range : ranges)
    if (range && range->m_isNormal) ++checked;
  return checked;
}

inline bool isValid(const RangePtrVect &ranges) {
  if (ranges.isEmpty()) return false;
  for (const auto &range : ranges)
    if (!range) return false;
  if (count(ranges) != 1) return false;
  for (int i = 0; i < ranges.size(); ++i) {
    const auto &a = ranges[i];
    if (!a || !std::isfinite(a->m_minValue) ||
        !std::isfinite(a->m_maxValue) || !(a->m_minValue < a->m_maxValue) ||
        a->m_resultCode > 6) return false;
    for (int j = i + 1; j < ranges.size(); ++j) {
      const auto &b = ranges[j];
      if (!b || (a->m_minValue < b->m_maxValue &&
                 b->m_minValue < a->m_maxValue)) return false;
    }
  }
  return true;
}

inline bool select(const RangePtrVect &ranges, int index) {
  if (index < 0 || index >= ranges.size()) return false;
  for (const auto &range : ranges)
    if (!range) return false;
  for (int i = 0; i < ranges.size(); ++i)
    ranges[i]->m_isNormal = i == index;
  return true;
}

} // namespace normal_range
#endif // NORMALRANGE_H

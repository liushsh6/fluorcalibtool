#ifndef NORMALRANGE_H
#define NORMALRANGE_H

#include "RangePo.h"
#include <cmath>

// At least one normal range is required per reusable reference range profile.
namespace normal_range {

inline int count(const RangePtrVect &ranges) {
  int checked = 0;
  for (const auto &range : ranges)
    if (range && range->m_isNormal) ++checked;
  return checked;
}

inline bool isValid(const RangePtrVect &ranges) {
  if (ranges.isEmpty() || ranges.size() > 6) return false;
  for (const auto &range : ranges)
    if (!range) return false;
  if (count(ranges) < 1) return false;
  for (int i = 0; i < ranges.size(); ++i) {
    const auto &a = ranges[i];
    if (!a || !std::isfinite(a->m_minValue) ||
        !std::isfinite(a->m_maxValue) || !(a->m_minValue < a->m_maxValue))
      return false;
    for (int j = i + 1; j < ranges.size(); ++j) {
      const auto &b = ranges[j];
      if (!b || (a->m_minValue < b->m_maxValue &&
                 b->m_minValue < a->m_maxValue)) return false;
    }
  }
  return true;
}

inline bool setChecked(const RangePtrVect &ranges, int index, bool checked) {
  if (index < 0 || index >= ranges.size()) return false;
  for (const auto &range : ranges)
    if (!range) return false;
  if (!checked && ranges[index]->m_isNormal && count(ranges) == 1)
    return false;
  ranges[index]->m_isNormal = checked;
  return true;
}

} // namespace normal_range
#endif // NORMALRANGE_H

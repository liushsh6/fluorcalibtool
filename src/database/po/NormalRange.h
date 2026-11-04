#ifndef NORMALRANGE_H
#define NORMALRANGE_H

#include "RangePo.h"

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
  return count(ranges) == 1;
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

#include "database/po/ItemPo.h"

#include <algorithm>
#include <limits>
#include <tuple>

TemporaryIdAllocator::TemporaryIdAllocator(const ItemPo &document) {
  const auto consider = [this](EntityId id) {
    if (id < 0 && id <= nextId)
      nextId = id == std::numeric_limits<EntityId>::min() ? 0 : id - 1;
  };
  consider(document.id);
  const auto scan = [&](const auto &entities) {
    for (const auto &entity : entities)
      consider(entity.id);
  };
  scan(document.subItems);
  scan(document.sampleTypes);
  scan(document.curves);
  scan(document.rangeProfiles);
  scan(document.measurements);
}

EntityId TemporaryIdAllocator::next() {
  const EntityId id = nextId;
  if (nextId < 0)
    nextId = nextId == std::numeric_limits<EntityId>::min() ? 0 : nextId - 1;
  return id;
}

ItemPo makeDefaultItemPo() {
  ItemPo document;
  TemporaryIdAllocator ids;
  document.id = ids.next();
  document.subItems.append(SubItemPo{ids.next()});
  document.sampleTypes.append(SampTypePo{ids.next()});
  RangeProfilePo profile;
  profile.id = ids.next();
  profile.name = QString::fromUtf8("参考范围组1");
  for (int i = 0; i < 6; ++i)
    profile.ranges.append({double(i * 10), double((i + 1) * 10), {}, i == 0});
  document.rangeProfiles.append(profile);
  document.peaks = {{PeakType::PT_C, 40, 145, 60},
                    {PeakType::PT_T1, 146, 300, 60}};
  return document;
}

void normalizeEmptyBindings(ItemPo &document) {
  document.bindings.erase(
      std::remove_if(document.bindings.begin(), document.bindings.end(),
                     [](const BindingPo &binding) { return binding.empty(); }),
      document.bindings.end());
}

bool operator==(const SubItemPo &a, const SubItemPo &b) {
  return std::tie(a.id, a.name, a.unit, a.decimal, a.hideConcentration, a.p1,
                  a.p2, a.p3, a.formulaType) ==
         std::tie(b.id, b.name, b.unit, b.decimal, b.hideConcentration, b.p1,
                  b.p2, b.p3, b.formulaType);
}
bool operator==(const SampTypePo &a, const SampTypePo &b) {
  return std::tie(a.id, a.sampleType) == std::tie(b.id, b.sampleType);
}
bool operator==(const PeakPo &a, const PeakPo &b) {
  return std::tie(a.peakType, a.startPos, a.endPos, a.number) ==
         std::tie(b.peakType, b.startPos, b.endPos, b.number);
}
bool operator==(const FittPointPo &a, const FittPointPo &b) {
  const auto equal = [](const QVariant &x, const QVariant &y) {
    return x.isNull() == y.isNull() &&
           (x.isNull() || x.toDouble() == y.toDouble());
  };
  return equal(a.concentration, b.concentration) &&
         equal(a.response, b.response);
}
namespace {
bool equalCoefficients(const calibfit::Coefficients &a,
                       const calibfit::Coefficients &b) {
  if (std::tie(a.scalar_count, a.segment_count, a.coeff_count, a.degree) !=
      std::tie(b.scalar_count, b.segment_count, b.coeff_count, b.degree))
    return false;
  // Ignore unused storage; only model state participates in document equality.
  if (a.scalar_count > calibfit::Limits::max_scalars ||
      a.segment_count > calibfit::Limits::max_spline_segments ||
      a.coeff_count > calibfit::Limits::max_segment_coefficients)
    return false;
  for (int i = 0; i < a.scalar_count; ++i)
    if (a.scalars[i] != b.scalars[i])
      return false;
  for (int i = 0; i < a.segment_count; ++i) {
    if (a.segments[i].x0 != b.segments[i].x0)
      return false;
    for (int j = 0; j < a.coeff_count; ++j)
      if (a.segments[i].coeffs[j] != b.segments[i].coeffs[j])
        return false;
  }
  return true;
}
} // namespace
bool operator==(const FittingPo &a, const FittingPo &b) {
  return std::tie(a.id, a.name, a.method, a.lineMin, a.lineMax, a.points,
                  a.breakpoints, a.degree) ==
             std::tie(b.id, b.name, b.method, b.lineMin, b.lineMax, b.points,
                      b.breakpoints, b.degree) &&
         a.coefficients.has_value() == b.coefficients.has_value() &&
         (!a.coefficients ||
          equalCoefficients(*a.coefficients, *b.coefficients));
}
bool operator==(const RangePo &a, const RangePo &b) {
  return std::tie(a.minValue, a.maxValue, a.label, a.isNormal, a.tag) ==
         std::tie(b.minValue, b.maxValue, b.label, b.isNormal, b.tag);
}
bool operator==(const RangeProfilePo &a, const RangeProfilePo &b) {
  return std::tie(a.id, a.name, a.ranges) == std::tie(b.id, b.name, b.ranges);
}
bool operator==(const BindingPo &a, const BindingPo &b) {
  return std::tie(a.subItemId, a.sampleTypeId, a.curveId, a.rangeProfileId,
                  a.calibrationFactor) ==
         std::tie(b.subItemId, b.sampleTypeId, b.curveId, b.rangeProfileId,
                  b.calibrationFactor);
}
bool operator==(const RawDataPo &a, const RawDataPo &b) {
  return std::tie(a.id, a.sampleTypeId, a.solutionIndex, a.newPayload) ==
         std::tie(b.id, b.sampleTypeId, b.solutionIndex, b.newPayload);
}
bool operator==(const ItemPo &a, const ItemPo &b) {
  return std::tie(a.id, a.deviceType, a.name, a.code, a.batchNumber,
                  a.serialNumber, a.expiration, a.collectingPoints,
                  a.isRemoveBase, a.incubationTime, a.peakAlgor, a.isToTop,
                  a.topThreshold, a.topPeakType, a.isToBottom,
                  a.bottomThreshold, a.bottomPeakType, a.subItems,
                  a.sampleTypes, a.peaks, a.curves, a.rangeProfiles, a.bindings,
                  a.measurements) ==
         std::tie(b.id, b.deviceType, b.name, b.code, b.batchNumber,
                  b.serialNumber, b.expiration, b.collectingPoints,
                  b.isRemoveBase, b.incubationTime, b.peakAlgor, b.isToTop,
                  b.topThreshold, b.topPeakType, b.isToBottom,
                  b.bottomThreshold, b.bottomPeakType, b.subItems,
                  b.sampleTypes, b.peaks, b.curves, b.rangeProfiles, b.bindings,
                  b.measurements);
}

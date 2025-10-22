#include "ItemPo.h"

#include <QxOrm_Impl.h>

#include <algorithm>

#include "../Base/precompiled.h"
#include "FittingPo.h"
#include "PeakPo.h"
#include "SampTypePo.h"
#include "SubItemPo.h"

QX_REGISTER_CPP_PO(ItemPo)
QX_PERSISTABLE_CPP(ItemPo)

ItemPo::ItemPo() = default;

const SampTypePtrVect &ItemPo::sampTypePtrs() const {
  return m_sampTypePtrVect;
}

void ItemPo::setSampTypePtrs(const SampTypePtrVect &types) {
  m_sampTypePtrVect = types;
}

void ItemPo::appendSampType(const SampTypePtr &type) {
  m_sampTypePtrVect.append(type);
}

SampTypePtr ItemPo::takeLastSampType() {
  if (m_sampTypePtrVect.isEmpty()) return SampTypePtr();
  return m_sampTypePtrVect.takeLast();
}

void ItemPo::clearSampTypes() {
  m_sampTypePtrVect.clear();
}

int ItemPo::sampTypeCount() const {
  return m_sampTypePtrVect.size();
}

bool ItemPo::sampTypesEmpty() const {
  return m_sampTypePtrVect.isEmpty();
}

SampTypePtr ItemPo::sampTypeAt(int index) const {
  if (index < 0 || index >= m_sampTypePtrVect.size()) return SampTypePtr();
  return m_sampTypePtrVect.at(index);
}

void ItemPo::resyncSampTypeList() {
  // 保留旧接口，现已无需额外同步逻辑
}

FittingPtrVect ItemPo::calibrationsForSubItem(qint64 subItemId) const {
  FittingPtrVect result;
  result.reserve(m_calibrationPtrVect.size());
  for (const auto &fit : m_calibrationPtrVect) {
    if (fit && fit->m_subItemPtr && fit->m_subItemPtr->m_id == subItemId) {
      result.append(fit);
    }
  }
  return result;
}

FittingPtrVect ItemPo::calibrationsForSampleType(qint64 sampTypeId) const {
  FittingPtrVect result;
  result.reserve(m_calibrationPtrVect.size());
  for (const auto &fit : m_calibrationPtrVect) {
    if (fit && fit->m_sampTypePtr && fit->m_sampTypePtr->m_id == sampTypeId) {
      result.append(fit);
    }
  }
  return result;
}

FittingPtrVect ItemPo::calibrationsForPair(qint64 subItemId,
                                           qint64 sampTypeId) const {
  FittingPtrVect result;
  result.reserve(m_calibrationPtrVect.size());
  for (const auto &fit : m_calibrationPtrVect) {
    if (!fit) continue;
    const bool subMatch =
        fit->m_subItemPtr && fit->m_subItemPtr->m_id == subItemId;
    const bool sampMatch =
        fit->m_sampTypePtr && fit->m_sampTypePtr->m_id == sampTypeId;
    if (subMatch && sampMatch) {
      result.append(fit);
    }
  }
  return result;
}

void ItemPo::addCalibration(const FittingPtr &fit) {
  if (!fit) return;
  auto it = std::find_if(m_calibrationPtrVect.begin(),
                         m_calibrationPtrVect.end(),
                         [&](const FittingPtr &existing) {
                           return existing && existing->m_id == fit->m_id &&
                                  fit->m_id != 0;
                         });
  if (it == m_calibrationPtrVect.end()) {
    m_calibrationPtrVect.append(fit);
  } else {
    *it = fit;
  }
}

void ItemPo::removeCalibrationById(qint64 fittingId) {
  if (fittingId == 0) return;
  auto it = std::remove_if(m_calibrationPtrVect.begin(),
                           m_calibrationPtrVect.end(),
                           [&](const FittingPtr &fit) {
                             return fit && fit->m_id == fittingId;
                           });
  m_calibrationPtrVect.erase(it, m_calibrationPtrVect.end());
}

namespace qx {

template <> void register_class(QxClass<ItemPo> &t) {
  t.setName("t_item");

  t.data(&ItemPo::m_deviceType, "device_type");

  t.data(&ItemPo::m_code, "code");
  t.data(&ItemPo::m_name, "name");

  t.data(&ItemPo::m_batchNumber, "batch_number");
  t.data(&ItemPo::m_serialNumber, "serial_number");
  t.data(&ItemPo::m_expiration, "expiration");

  t.data(&ItemPo::m_isRemoveBase, "is_remove_base");
  t.data(&ItemPo::m_incubationTime, "incubation_time");
  t.data(&ItemPo::m_peakAlgor, "peak_calc_methon");

  t.data(&ItemPo::m_isToTop, "is_to_top");
  t.data(&ItemPo::m_topThreshold, "top_threshold");
  t.data(&ItemPo::m_isToBottom, "is_to_bottom");
  t.data(&ItemPo::m_bottomThreshold, "bottom_threshold");

  t.data(&ItemPo::m_collectingPoints, "collecting_points");

  t.relationOneToMany(&ItemPo::m_peakPtrVect, "list_peak", "item_id");
  t.relationOneToMany(&ItemPo::m_subItemPtrVect, "list_subitem", "item_id");
  t.relationOneToMany(&ItemPo::m_sampTypePtrVect, "list_samp_type", "item_id");
}

} // namespace qx

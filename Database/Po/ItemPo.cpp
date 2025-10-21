#include "ItemPo.h"

#include <QxOrm_Impl.h>

#include <algorithm>
#include <QStringList>

#include "../Base/precompiled.h"
#include "FittingPo.h"
#include "PeakPo.h"
#include "SampTypePo.h"
#include "SubItemPo.h"

QX_REGISTER_CPP_PO(ItemPo)
// 用于将某个C++类声明为可以持久化的对象
QX_PERSISTABLE_CPP(ItemPo)

namespace {

QString serializeSampTypes(const SampTypePtrVect &types) {
  if (types.isEmpty()) return {};

  QStringList tokens;
  tokens.reserve(types.size());
  for (const auto &samp : types) {
    if (!samp) {
      tokens.append(QStringLiteral("-1:-1"));
      continue;
    }
    tokens.append(QStringLiteral("%1:%2")
                      .arg(static_cast<qint64>(samp->m_id))
                      .arg(static_cast<int>(samp->m_sampType)));
  }
  return tokens.join(';');
}

SampTypePtrVect deserializeSampTypes(const QString &serialized) {
  SampTypePtrVect result;
  if (serialized.isEmpty()) return result;

  const QStringList tokens = serialized.split(';', Qt::SkipEmptyParts);
  result.reserve(tokens.size());
  for (const QString &token : tokens) {
    const QStringList parts = token.split(':');
    if (parts.size() != 2) continue;

    bool okId = false;
    bool okType = false;
    const qint64 id = parts[0].toLongLong(&okId);
    const int typeInt = parts[1].toInt(&okType);
    if (!okType) continue;

    auto samp = QSharedPointer<SampTypePo>::create();
    samp->m_id = okId ? id : -1;
    samp->m_sampType = static_cast<SampType>(typeInt);
    result.append(samp);
  }
  return result;
}

}  // namespace

ItemPo::ItemPo() = default;

namespace qx {

template <>
void register_class(QxClass<ItemPo> &t) {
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

  t.data(&ItemPo::m_sampTypeList, "samp_type_list");

  t.data(&ItemPo::m_collectingPoints, "collecting_points");

  t.relationOneToMany(&ItemPo::m_subItemPtrVect, "list_subitem", "item_id");
  t.relationOneToMany(&ItemPo::m_peakPtrVect, "list_peak", "item_id");
}

}  // namespace qx

const SampTypePtrVect &ItemPo::sampTypePtrs() const {
  ensureSampTypeCache();
  return m_sampTypeCache;
}

void ItemPo::setSampTypePtrs(const SampTypePtrVect &types) {
  m_sampTypeCache = types;
  syncSampTypeListFromCache();
}

void ItemPo::appendSampType(const SampTypePtr &type) {
  ensureSampTypeCache();
  m_sampTypeCache.append(type);
  syncSampTypeListFromCache();
}

SampTypePtr ItemPo::takeLastSampType() {
  ensureSampTypeCache();
  if (m_sampTypeCache.isEmpty()) return SampTypePtr();
  SampTypePtr value = m_sampTypeCache.takeLast();
  syncSampTypeListFromCache();
  return value;
}

void ItemPo::clearSampTypes() {
  ensureSampTypeCache();
  if (m_sampTypeCache.isEmpty()) {
    if (!m_sampTypeList.isEmpty()) {
      m_sampTypeList.clear();
      m_sampTypeCacheSnapshot.clear();
    }
    return;
  }
  m_sampTypeCache.clear();
  syncSampTypeListFromCache();
}

int ItemPo::sampTypeCount() const {
  ensureSampTypeCache();
  return m_sampTypeCache.size();
}

bool ItemPo::sampTypesEmpty() const {
  return sampTypeCount() == 0;
}

SampTypePtr ItemPo::sampTypeAt(int index) const {
  ensureSampTypeCache();
  if (index < 0 || index >= m_sampTypeCache.size()) return SampTypePtr();
  return m_sampTypeCache.at(index);
}

void ItemPo::resyncSampTypeList() {
  ensureSampTypeCache();
  syncSampTypeListFromCache();
}

void ItemPo::ensureSampTypeCache() const {
  if (m_sampTypeCacheSnapshot == m_sampTypeList) return;
  m_sampTypeCache = deserializeSampTypes(m_sampTypeList);
  m_sampTypeCacheSnapshot = m_sampTypeList;
}

void ItemPo::syncSampTypeListFromCache() {
  m_sampTypeList = serializeSampTypes(m_sampTypeCache);
  m_sampTypeCacheSnapshot = m_sampTypeList;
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
    const bool subMatch = fit->m_subItemPtr &&
                          fit->m_subItemPtr->m_id == subItemId;
    const bool sampMatch = fit->m_sampTypePtr &&
                           fit->m_sampTypePtr->m_id == sampTypeId;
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

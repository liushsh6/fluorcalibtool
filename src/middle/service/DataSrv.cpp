#include "DataSrv.h"

#include <QSqlError>
#include <QStringList>
#include <QVector>
#include <algorithm>

#include <QxOrm_Impl.h>

#include "database/po/FittingPo.h"
#include "database/po/BindingPo.h"
#include "database/po/FittPointPo.h"
#include "database/po/RangePo.h"
#include "database/po/RangeProfilePo.h"
#include "database/po/RawDataPo.h"
#include "database/po/SampTypePo.h"

// 构造函数保持不变
DataSrv::DataSrv(QObject *parent) : QObject{parent} {
  m_model = new ItemModel(this);
}

namespace {
template <typename Vec>
auto byId(const Vec &values, long id) -> typename Vec::value_type {
  if (id <= 0) return {};
  for (const auto &value : values)
    if (value && value->m_id == id) return value;
  return {};
}

// Persisted rows are ordered by ID; duplicate ORM hydration is discarded.
// New rows retain their insertion order until an ID is assigned.
template <typename Vec> void sortUniqueById(Vec &values) {
  std::stable_sort(values.begin(), values.end(), [](const auto &a, const auto &b) {
    if (!a) return false;
    if (!b) return true;
    if (a->m_id <= 0) return false;
    if (b->m_id <= 0) return true;
    return a->m_id < b->m_id;
  });
  values.erase(std::unique(values.begin(), values.end(),
      [](const auto &a, const auto &b) {
        return a && b && (a == b || (a->m_id > 0 && a->m_id == b->m_id));
      }), values.end());
}

// Read independent profiles; database ownership is item_id, not sub/samp.
QVector<FittingPtr> profilesForItem(const ItemPtr &item) {
  if (!item) return {};
  if (item->m_id <= 0)
    return item->m_fittingPtrVect;
  // Unsaved edits must not be replaced by another database fetch.
  for (const auto &profile : item->m_fittingPtrVect)
    if (profile && profile->m_id <= 0)
      return item->m_fittingPtrVect;
  QVector<FittingPtr> fits;
  qx_query query;
  query.where("d_fitting.item_id").isEqualTo(static_cast<qlonglong>(item->m_id));
  qx::QxCollection<long, FittingPtr> records;
  const auto error = qx::dao::fetch_by_query_with_all_relation(query, records);
  if (error.isValid()) {
    LOG_WARN << "Fetch calibration profiles failed:" << error.text();
    return {};
  }
  for (auto it = records.begin(); it != records.end(); ++it)
    if (it->second) fits.append(it->second);
  std::sort(fits.begin(), fits.end(), [](const FittingPtr &a, const FittingPtr &b) {
    return a->m_id < b->m_id;
  });
  return fits;
}

void attachProfilesAndBindings(const ItemPtr &item,
                               QMap<QString, FittingPtr> &cache) {
  cache.clear();
  if (!item) return;
  item->m_fittingPtrVect = profilesForItem(item);
  for (int i = 0; i < item->m_fittingPtrVect.size(); ++i) {
    const auto &fit = item->m_fittingPtrVect.at(i);
    if (!fit) continue;
    fit->m_itemPtr = item;
    sortUniqueById(fit->m_fittingPointVect);
    for (const auto &point : fit->m_fittingPointVect)
      if (point) point->m_fittingPtr = fit;
    cache.insert(QString::number(i), fit);
  }
  sortUniqueById(item->m_subItemPtrVect);
  sortUniqueById(item->m_sampTypePtrVect);
  sortUniqueById(item->m_rangeProfilePtrVect);
  for (const auto &profile : item->m_rangeProfilePtrVect) {
    if (!profile) continue;
    profile->m_itemPtr = item;
    sortUniqueById(profile->m_rangePtrVect);
    for (const auto &range : profile->m_rangePtrVect)
      if (range) range->m_rangeProfilePtr = profile;
  }
  for (const auto &binding : item->m_bindingPtrVect) {
    if (!binding) continue;
    binding->m_itemPtr = item;
    if (binding->m_subItemPtr) {
      auto sub = byId(item->m_subItemPtrVect, binding->m_subItemPtr->m_id);
      if (sub) binding->m_subItemPtr = sub;
    }
    if (binding->m_sampTypePtr) {
      auto sample = byId(item->m_sampTypePtrVect, binding->m_sampTypePtr->m_id);
      if (sample) binding->m_sampTypePtr = sample;
    }
    if (binding->m_fittingPtr) {
      auto fit = byId(item->m_fittingPtrVect, binding->m_fittingPtr->m_id);
      if (fit) binding->m_fittingPtr = fit;
    }
    if (binding->m_rangeProfilePtr) {
      auto profile = byId(item->m_rangeProfilePtrVect, binding->m_rangeProfilePtr->m_id);
      if (profile) binding->m_rangeProfilePtr = profile;
    }
  }
}
} // namespace

ItemModel *DataSrv::model() { return m_model; }

void DataSrv::setSelectRow(int row) {
  m_selectRow = row;
  m_fittingMap.clear();
  m_rawDataMap.clear();
  m_itemPtr = row < 0 ? ItemPtr() : m_model->atRow(row);
  m_itemLoaded = false;
}

ItemPtr DataSrv::itemPtr() {
  if (!m_itemPtr || m_itemLoaded) return m_itemPtr;
  qx::QxSession session;
  for (auto &profile : m_itemPtr->m_rangeProfilePtrVect)
    if (profile) {
      profile->m_rangePtrVect.clear();
      session += qx::dao::fetch_by_id_with_all_relation(profile);
    }
  if (session.isValid()) session.commit();
  else {
    LOG_WARN << "Fetch item relations failed:" << session.lastError().text();
    session.rollback();
  }
  attachProfilesAndBindings(m_itemPtr, m_fittingMap);
  m_itemLoaded = true;
  return m_itemPtr;
}

void DataSrv::resetItemPtr() {
  if (!m_itemPtr || m_itemPtr->m_id <= 0) return;
  const long id = m_itemPtr->m_id;
  ItemPtr loaded = QSharedPointer<ItemPo>::create();
  loaded->m_id = id;
  qx::QxSession session;
  session += qx::dao::fetch_by_id_with_all_relation(loaded);
  if (session.isValid()) {
    for (auto &profile : loaded->m_rangeProfilePtrVect)
      if (profile) {
        profile->m_rangePtrVect.clear();
        session += qx::dao::fetch_by_id_with_all_relation(profile);
      }
  }
  if (!session.isValid()) {
    LOG_WARN << "Reset item failed:" << session.lastError().text();
    session.rollback();
    return;
  }
  session.commit();
  m_itemPtr = loaded;
  attachProfilesAndBindings(m_itemPtr, m_fittingMap);
  m_rawDataMap.clear();
  m_itemLoaded = true;
  m_model->setRowItem(m_selectRow, m_itemPtr);
}

QMap<QString, FittingPtr> &DataSrv::fittingMap() { return m_fittingMap; }
const QMap<QString, FittingPtr> &DataSrv::fittingMap() const {
  return m_fittingMap;
}
FittingPtr DataSrv::fitting(const QString &key) const {
  return m_fittingMap.value(key);
}
QVector<FittingPtr> DataSrv::allFittings() const {
  if (m_itemPtr) return m_itemPtr->m_fittingPtrVect;
  return {};
}
QVector<FittingPtr> DataSrv::fetchCalibrations(const ItemPtr &item) {
  return profilesForItem(item);
}
void DataSrv::clearFittingMap() { m_fittingMap.clear(); }
void DataSrv::loadFittings(const QVector<FittingPtr> &fittings,
                           const ItemPtr &referenceItem) {
  ItemPtr owner = referenceItem.isNull() ? itemPtr() : referenceItem;
  if (!owner) return;
  owner->m_fittingPtrVect = fittings;
  attachProfilesAndBindings(owner, m_fittingMap);
}

QMap<QString, QVector<RawDataPtr>> &DataSrv::rawDataMap() {
  return m_rawDataMap;
}

const QMap<QString, QVector<RawDataPtr>> &DataSrv::rawDataMap() const {
  return m_rawDataMap;
}

QVector<RawDataPtr> DataSrv::rawData(const QString &key) const {
  return m_rawDataMap.value(key);
}

void DataSrv::clearRawDataMap() { m_rawDataMap.clear(); }

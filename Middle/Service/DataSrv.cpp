#include "DataSrv.h"

#include <QSqlError>
#include <QStringList>
#include <QVector>
#include <algorithm>

#include <QxOrm_Impl.h>

#include "Database/Po/FittingPo.h"
#include "Database/Po/RangePo.h"
#include "Database/Po/RawDataPo.h"
#include "Database/Po/SampTypePo.h"

DataSrv::DataSrv(QObject *parent) : QObject{parent} {
  m_model = new ItemModel(this);
}

namespace {

template <typename PtrVector>
auto findById(const PtrVector &vect, qint64 id) ->
    typename PtrVector::value_type {
  for (const auto &ptr : vect) {
    if (ptr && ptr->m_id == id) {
      return ptr;
    }
  }
  return typename PtrVector::value_type();
}

QVector<FittingPtr> fetchCalibrationsForItem(const ItemPtr &item) {
  QVector<FittingPtr> result;
  if (item.isNull())
    return result;

  QList<qint64> subIds;
  subIds.reserve(item->m_subItemPtrVect.size());
  for (const auto &sub : item->m_subItemPtrVect) {
    if (sub && sub->m_id > 0)
      subIds.append(sub->m_id);
  }
  if (subIds.isEmpty())
    return result;

  QStringList idStrings;
  for (qint64 id : subIds)
    idStrings << QString::number(id);
  qx_query query(
      QString("WHERE d_fitting.sub_item_id IN (%1)").arg(idStrings.join(',')));

  qx::QxCollection<long, FittingPtr> records;
  QSqlError err = qx::dao::fetch_by_query_with_all_relation(query, records);
  if (err.isValid()) {
    LOG_WARN << "fetch fittings failed:" << err.text();
    return result;
  }

  for (auto it = records.begin(); it != records.end(); ++it) {
    const FittingPtr &fit = it->second;
    if (!fit)
      continue;

    LOG_DEBUG << "POINTSIZE" << fit->m_fittingPointVect.size();

    if (fit->m_subItemPtr) {
      fit->m_subItemPtr =
          findById(item->m_subItemPtrVect, fit->m_subItemPtr->m_id);
    }

    if (fit->m_sampTypePtr) {
      fit->m_sampTypePtr =
          findById(item->sampTypePtrs(), fit->m_sampTypePtr->m_id);
    }

    result.append(fit);
  }

  std::sort(
      result.begin(), result.end(),
      [](const FittingPtr &lhs, const FittingPtr &rhs) {
        auto lhsSub = lhs && lhs->m_subItemPtr ? lhs->m_subItemPtr->m_id : 0;
        auto rhsSub = rhs && rhs->m_subItemPtr ? rhs->m_subItemPtr->m_id : 0;
        if (lhsSub != rhsSub)
          return lhsSub < rhsSub;
        auto lhsSamp = lhs && lhs->m_sampTypePtr ? lhs->m_sampTypePtr->m_id : 0;
        auto rhsSamp = rhs && rhs->m_sampTypePtr ? rhs->m_sampTypePtr->m_id : 0;
        if (lhsSamp != rhsSamp)
          return lhsSamp < rhsSamp;
        auto lhsId = lhs ? lhs->m_id : 0;
        auto rhsId = rhs ? rhs->m_id : 0;
        return lhsId < rhsId;
      });

  return result;
}

} // namespace

ItemModel *DataSrv::model() { return m_model; }

void DataSrv::setSelectRow(int row) {
  m_selectRow = row;
  m_fittingMap.clear();
  m_rawDataMap.clear();
  if (m_selectRow == -1) {
    m_itemPtr = nullptr;
    m_itemLoaded = false;
    return;
  }

  m_itemPtr = m_model->atRow(m_selectRow);
  m_itemLoaded = false;
}

ItemPtr DataSrv::itemPtr() {
  if (!m_itemPtr)
    return m_itemPtr;

  if (m_itemLoaded)
    return m_itemPtr;

  qx::QxSession session;

  /*
    试剂：
      峰值列表
      子项目列表
        区间列表
      样本类型列表

      定标数据列表
        点列表
  */

  // 加载区间列表
  for (auto subItem : m_itemPtr->m_subItemPtrVect) {
    if (subItem->m_rangePtrVect.size() == 0) {
      session += qx::dao::fetch_by_id_with_all_relation(subItem);
    }
  }

  if (session.isValid()) {
    session.commit();
  } else {
    session.rollback();
    LOG_DEBUG << session.lastError().text();
  }

  m_fittingMap.clear();
  const auto fittings = fetchCalibrationsForItem(m_itemPtr);
  for (const auto &fit : fittings) {
    if (fit && fit->m_subItemPtr && fit->m_sampTypePtr) {
      const QString key = QStringLiteral("%1-%2")
                              .arg(fit->m_subItemPtr->m_id)
                              .arg(fit->m_sampTypePtr->m_id);
      LOG_DEBUG << key;
      m_fittingMap.insert(key, fit);
    }
  }
  m_itemLoaded = true;

  return m_itemPtr;
}

void DataSrv::resetItemPtr() {
  m_itemLoaded = false;
  ItemPtr itemPtr(new ItemPo);
  itemPtr->m_id = m_itemPtr->m_id;

  qx::QxSession session;
  session += qx::dao::fetch_by_id_with_all_relation(itemPtr);
  for (auto subItem : itemPtr->m_subItemPtrVect) {
    session += qx::dao::fetch_by_id_with_all_relation(subItem);
  }

  if (session.isValid()) {
    // 这里要先断开关系，避免循环引用导致的内存泄漏
    // for (auto stPtr : m_itemPtr->m_sampTypePtrVect) {
    //   stPtr->m_itemPtr.clear();
    //   for (auto ftPtr : stPtr->m_fittingPtrVect) {
    //     ftPtr->m_sampTypePtr.clear();
    //   }
    // }
    // for (auto siPtr : m_itemPtr->m_subItemPtrVect) {
    //   siPtr->m_itemPtr.clear();
    // }
    // for (auto pkPtr : m_itemPtr->m_peakPtrVect) {
    //   pkPtr->m_itemPtr.clear();
    // }

    m_itemPtr = itemPtr;
    session.commit();
    LOG_DEBUG << "RESET OK";
  } else {
    session.rollback();
    LOG_DEBUG << session.lastError().text();
  }

  m_fittingMap.clear();
  const auto fittings = fetchCalibrationsForItem(m_itemPtr);
  for (const auto &fit : fittings) {
    if (fit && fit->m_subItemPtr && fit->m_sampTypePtr) {
      const QString key = QStringLiteral("%1-%2")
                              .arg(fit->m_subItemPtr->m_id)
                              .arg(fit->m_sampTypePtr->m_id);
      m_fittingMap.insert(key, fit);
    }
  }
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
  QVector<FittingPtr> list;
  list.reserve(m_fittingMap.size());
  for (auto it = m_fittingMap.cbegin(); it != m_fittingMap.cend(); ++it)
    list.append(it.value());
  return list;
}

QVector<FittingPtr> DataSrv::fetchCalibrations(const ItemPtr &item) {
  return fetchCalibrationsForItem(item);
}

void DataSrv::clearFittingMap() { m_fittingMap.clear(); }

void DataSrv::loadFittings(const QVector<FittingPtr> &fittings) {
  m_fittingMap.clear();
  for (const auto &fit : fittings) {
    if (fit.isNull() || fit->m_subItemPtr.isNull() ||
        fit->m_sampTypePtr.isNull())
      continue;
    const QString key = QStringLiteral("%1-%2")
                            .arg(fit->m_subItemPtr->m_id)
                            .arg(fit->m_sampTypePtr->m_id);
    LOG_DEBUG << "LOAD FITTING" << key;
    m_fittingMap.insert(key, fit);
  }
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

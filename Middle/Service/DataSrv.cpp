#include "DataSrv.h"

#include <QStringList>
#include <QSqlError>
#include <QVector>
#include <algorithm>

#include <QxOrm_Impl.h>

#include "Database/Po/FittingPo.h"
#include "Database/Po/RangePo.h"
#include "Database/Po/SampTypePo.h"

DataSrv::DataSrv(QObject *parent) : QObject{parent} {
  m_model = new ItemModel(this);
}

namespace {

template <typename PtrVector>
auto findById(const PtrVector &vect, qint64 id)
    -> typename PtrVector::value_type {
  for (const auto &ptr : vect) {
    if (ptr && ptr->m_id == id) {
      return ptr;
    }
  }
  return typename PtrVector::value_type();
}

void loadCalibrationsForItem(const ItemPtr &item) {
  if (item.isNull()) return;

  item->m_calibrationPtrVect.clear();
  QList<qint64> subIds;
  subIds.reserve(item->m_subItemPtrVect.size());
  for (const auto &sub : item->m_subItemPtrVect) {
    if (sub && sub->m_id > 0) subIds.append(sub->m_id);
  }
  if (subIds.isEmpty()) return;

  QStringList idStrings;
  for (qint64 id : subIds) idStrings << QString::number(id);
  qx_query query(QString("WHERE d_fitting.sub_item_id IN (%1)")
                     .arg(idStrings.join(',')));

  qx::QxCollection<long, FittingPtr> records;
  QSqlError err = qx::dao::fetch_by_query(query, records);
  if (err.isValid()) {
    LOG_WARN << "fetch fittings failed:" << err.text();
    return;
  }

  for (auto it = records.begin(); it != records.end(); ++it) {
    const FittingPtr &fit = it->second;
    if (!fit) continue;

    if (fit->m_subItemPtr) {
      fit->m_subItemPtr =
          findById(item->m_subItemPtrVect, fit->m_subItemPtr->m_id);
    }

    if (fit->m_sampTypePtr) {
      fit->m_sampTypePtr =
          findById(item->sampTypePtrs(), fit->m_sampTypePtr->m_id);
    }

    item->m_calibrationPtrVect.append(fit);
  }

  std::sort(item->m_calibrationPtrVect.begin(), item->m_calibrationPtrVect.end(),
            [](const FittingPtr &lhs, const FittingPtr &rhs) {
              auto lhsSub = lhs && lhs->m_subItemPtr ? lhs->m_subItemPtr->m_id : 0;
              auto rhsSub = rhs && rhs->m_subItemPtr ? rhs->m_subItemPtr->m_id : 0;
              if (lhsSub != rhsSub) return lhsSub < rhsSub;
              auto lhsSamp = lhs && lhs->m_sampTypePtr ? lhs->m_sampTypePtr->m_id : 0;
              auto rhsSamp = rhs && rhs->m_sampTypePtr ? rhs->m_sampTypePtr->m_id : 0;
              if (lhsSamp != rhsSamp) return lhsSamp < rhsSamp;
              auto lhsId = lhs ? lhs->m_id : 0;
              auto rhsId = rhs ? rhs->m_id : 0;
              return lhsId < rhsId;
            });
}

}  // namespace

ItemModel *DataSrv::model() { return m_model; }

void DataSrv::setSelectRow(int row) {
  m_selectRow = row;
  if (m_selectRow == -1) {
    m_itemPtr = nullptr;
    return;
  }

  m_itemPtr = m_model->atRow(m_selectRow);
}

ItemPtr DataSrv::itemPtr() {
  qx::QxSession session;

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

  loadCalibrationsForItem(m_itemPtr);

  return m_itemPtr;
}

void DataSrv::resetItemPtr() {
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

  loadCalibrationsForItem(m_itemPtr);

  m_model->setRowItem(m_selectRow, m_itemPtr);
}

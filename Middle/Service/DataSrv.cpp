#include "DataSrv.h"

#include <QVector>

#include "Database/Po/FittingPo.h"
#include "Database/Po/RangePo.h"
#include "Database/Po/SampTypePo.h"

DataSrv::DataSrv(QObject *parent) : QObject{parent} {
  m_model = new ItemModel(this);
}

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

      for (auto fitting : subItem->m_fittingPtrVect) {
        for (auto stPtr : m_itemPtr->m_sampTypePtrVect) {
          if (stPtr->m_id == fitting->m_sampTypePtr->m_id) {
            fitting->m_sampTypePtr = stPtr;
            fitting->m_subItemPtr = subItem;
            // stPtr->m_fittingPtrVect << fitting;
          }
        }
        // session += qx::dao::fetch_by_id(fitting->m_sampTypePtr);
      }
    }
  }

  // if (session.isValid()) {
  //   // m_itemPtr = itemPtr;
  //   session.commit();
  //   LOG_DEBUG << "FETCH OK";
  // } else {
  //   session.rollback();
  //   LOG_DEBUG << session.lastError().text();
  // }

  return m_itemPtr;
}

void DataSrv::resetItemPtr() {
  ItemPtr itemPtr(new ItemPo);
  itemPtr->m_id = m_itemPtr->m_id;

  qx::QxSession session;
  session += qx::dao::fetch_by_id_with_all_relation(itemPtr);
  for (auto subItem : itemPtr->m_subItemPtrVect) {
    session += qx::dao::fetch_by_id_with_all_relation(subItem);

    for (auto fitting : subItem->m_fittingPtrVect) {
      for (auto stPtr : itemPtr->m_sampTypePtrVect) {
        if (stPtr->m_id == fitting->m_sampTypePtr->m_id) {
          fitting->m_sampTypePtr = stPtr;
          fitting->m_subItemPtr = subItem;
          // stPtr->m_fittingPtrVect << fitting;
        }
      }
      // session += qx::dao::fetch_by_id(fitting->m_sampTypePtr);
    }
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

  m_model->setRowItem(m_selectRow, m_itemPtr);
}

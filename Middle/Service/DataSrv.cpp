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
    }
  }

  return m_itemPtr;
}

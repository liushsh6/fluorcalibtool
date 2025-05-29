#include "DataSrv.h"

#include "Database/Po/CalibDataPo.h"
#include "Database/Po/RangePo.h"

DataSrv::DataSrv(QObject *parent) : QObject{parent} {
  m_model = new IGroupModel(this);
}

IGroupModel *DataSrv::model() { return m_model; }

void DataSrv::setItemGroup(ItemGroupPtr ptr) {
  m_igPtr = ptr;
  for (auto SampTypePtr : m_igPtr->m_sampTypePtrVect) {
    m_sampTypePtrMap[SampTypePtr->m_id] = SampTypePtr;
  }

  for (auto itemPtr : m_igPtr->m_itemPtrVect) {
    m_itemPtrMap[itemPtr->m_itemType] = itemPtr;
  }
  for (auto peakPtr : m_igPtr->m_peakValuePtrVect) {
    m_peakPtrMap[peakPtr->m_peakType] = peakPtr;
  }
}

const ItemGroupPtr DataSrv::itemGroup() { return m_igPtr; }

const QMap<PeakType, PeakValuePtr> &DataSrv::peakPtrMap() {
  return m_peakPtrMap;
}

void DataSrv::initItemData() {
  qx::QxSession session;

  std::sort(m_igPtr->m_sampTypePtrVect.begin(),
            m_igPtr->m_sampTypePtrVect.end(),
            [](SampTypePtr s1, SampTypePtr s2) -> bool {
              return s1->m_id < s2->m_id;
            });

  if (m_igPtr->m_itemPtrVect.first()->m_rangePtrVect.size() == 0) {
    session += qx::dao::fetch_by_id_with_all_relation(m_igPtr->m_itemPtrVect);
  }

  for (auto itemPtr : m_igPtr->m_itemPtrVect) {
    m_itemPtrMap[itemPtr->m_itemType] = itemPtr;

    for (auto sampPtr : itemPtr->m_sampPtrVect) {
      m_sampPtrMap[{sampPtr->m_sampTypePtr->m_id, itemPtr->m_itemType}] =
          sampPtr;
      session += qx::dao::fetch_by_id_with_all_relation(sampPtr);
    }
  }

  if (!session.isValid()) {
    session.commit();
  }
}

size_t DataSrv::itemCount() { return m_itemPtrMap.count(); }

const QMap<long, SampTypePtr> &DataSrv::sampTypePtrMap() {
  return m_sampTypePtrMap;
}

const QMap<QPair<long, ItemType>, SampPtr> &DataSrv::sampPtrMap() {
  return m_sampPtrMap;
}

const QMap<ItemType, ItemPtr> &DataSrv::itemPtrMap() { return m_itemPtrMap; }

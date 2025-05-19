#include "ReaCardSrv.h"

#include "Database/Po/CalibDataPo.h"
#include "Database/Po/RangePo.h"

ReaCardSrv::ReaCardSrv(QObject *parent) : QObject{parent} {}

void ReaCardSrv::setItemGroup(ItemGroupPtr ptr) {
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

const ItemGroupPtr ReaCardSrv::itemGroup() { return m_igPtr; }

const QMap<PeakValuePo::PeakType, PeakValuePtr> &ReaCardSrv::peakPtrMap() {
  return m_peakPtrMap;
}

void ReaCardSrv::initItemData() {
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

size_t ReaCardSrv::itemCount() { return m_itemPtrMap.count(); }

const QMap<long, SampTypePtr> &ReaCardSrv::sampTypePtrMap() {
  return m_sampTypePtrMap;
}

const QMap<QPair<long, ItemPo::ItemType>, SampPtr> &ReaCardSrv::sampPtrMap() {
  return m_sampPtrMap;
}

const QMap<ItemPo::ItemType, ItemPtr> &ReaCardSrv::itemPtrMap() {
  return m_itemPtrMap;
}

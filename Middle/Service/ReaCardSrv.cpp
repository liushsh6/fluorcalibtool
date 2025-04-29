#include "ReaCardSrv.h"

#include "Database/Po/CalibDataPo.h"
#include "Database/Po/RangePo.h"

ReaCardSrv::ReaCardSrv(QObject *parent) : QObject{parent} {}

void ReaCardSrv::setItemGroup(ItemGroupPtr ptr) {
  m_igPtr = ptr;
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
  if (m_igPtr->m_itemPtrVect.first()->m_rangePtrVect.size() == 0) {
    qx::dao::fetch_by_id_with_all_relation(m_igPtr->m_itemPtrVect);
  }

  // LOG_DEBUG << m_igPtr->m_itemPtrVect.size()
  //           << m_igPtr->m_itemPtrVect.first()->m_calibDataPtrVect.size()
  //           << m_igPtr->m_itemPtrVect.first()->m_rangePtrVect.size();
  // for (auto itemPtr : m_igPtr->m_itemPtrVect) {
  //   for (auto calibPtr : itemPtr->m_calibDataPtrVect) {
  //     LOG_DEBUG << calibPtr->m_id;
  //   }
  // }
}

size_t ReaCardSrv::itemCount() { return m_itemPtrMap.count(); }

const QMap<ItemPo::ItemType, ItemPtr> &ReaCardSrv::itemPtrMap() {
  return m_itemPtrMap;
}

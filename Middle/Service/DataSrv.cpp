#include "DataSrv.h"

#include <QVector>

#include "Database/Po/RangePo.h"
#include "Database/Po/FittingPo.h"
#include "Database/Po/SampTypePo.h"

DataSrv::DataSrv(QObject *parent) : QObject{parent} {
  // m_model = new IGroupModel(this);
}

// IGroupModel *DataSrv::model() { return m_model; }

// void DataSrv::setItem(ItemPtr ptr) {
//   m_igPtr = ptr;
//   m_sampTypePtrMap.clear();
//   for (auto SampTypePtr : m_igPtr->m_sampTypePtrVect) {
//     m_sampTypePtrMap[SampTypePtr->m_id] = SampTypePtr;
//   }

//   for (auto itemPtr : m_igPtr->m_itemPtrVect) {
//     m_itemPtrMap[itemPtr->m_itemType] = itemPtr;
//   }
//   for (auto peakPtr : m_igPtr->m_peakValuePtrVect) {
//     m_peakPtrMap[peakPtr->m_peakType] = peakPtr;
//   }
// }

// const ItemPtr DataSrv::Item() { return m_igPtr; }

// const QMap<PeakType, PeakValuePtr> &DataSrv::peakPtrMap() {
//   return m_peakPtrMap;
// }

// void DataSrv::initItemData() {
//   qx::QxSession session;

//   std::sort(m_igPtr->m_sampTypePtrVect.begin(),
//             m_igPtr->m_sampTypePtrVect.end(),
//             [](SampTypePtr s1, SampTypePtr s2) -> bool {
//               return s1->m_id < s2->m_id;
//             });

//   if (m_igPtr->m_itemPtrVect.first()->m_rangePtrVect.size() == 0) {
//     session +=
//     qx::dao::fetch_by_id_with_all_relation(m_igPtr->m_itemPtrVect);
//   }

//   for (auto itemPtr : m_igPtr->m_itemPtrVect) {
//     m_itemPtrMap[itemPtr->m_itemType] = itemPtr;

//     if (itemPtr->m_sampPtrVect.size() == m_igPtr->m_sampTypePtrVect.size()) {
//       std::sort(
//           itemPtr->m_sampPtrVect.begin(), itemPtr->m_sampPtrVect.end(),
//           [](SampPtr s1, SampPtr s2) -> bool { return s1->m_id < s2->m_id;
//           });
//       for (int i = 0; i < itemPtr->m_sampPtrVect.size(); i++) {
//         auto sampPtr = itemPtr->m_sampPtrVect[i];
//         session += qx::dao::fetch_by_id_with_all_relation(sampPtr);
//         sampPtr->m_sampTypePtr = m_igPtr->m_sampTypePtrVect[i];

//         QVector<double> slobVect, reacVect;
//         sampPtr->getCalibData(slobVect, reacVect);

//         m_sampPtrMap[{sampPtr->m_sampTypePtr->m_id, itemPtr->m_itemType}] =
//             sampPtr;
//       }
//     }

//     /*
//   int i = 0;
//   for (auto sampPtr : itemPtr->m_sampPtrVect) {
//     session += qx::dao::fetch_by_id_with_all_relation(sampPtr);
//     sampPtr->m_sampTypePtr = m_igPtr->m_sampTypePtrVect[i];

//     QVector<double> slobVect, reacVect;
//     sampPtr->getCalibData(slobVect, reacVect);
//     LOG_INFO << QString("============== %1,%2")
//                     .arg((int)itemPtr->m_itemType)
//                     .arg(sampPtr->m_sampTypePtr->m_id)
//              << slobVect << reacVect;

//     m_sampPtrMap[{sampPtr->m_sampTypePtr->m_id, itemPtr->m_itemType}] =
//         sampPtr;
//     i++;
//   }
// */
//   }

//   if (!session.isValid()) {
//     session.commit();
//   }
// }

// size_t DataSrv::itemCount() { return m_itemPtrMap.count(); }

// const QMap<long, SampTypePtr> &DataSrv::sampTypePtrMap() {
//   return m_sampTypePtrMap;
// }

// const QMap<QPair<long, ItemType>, SampPtr> &DataSrv::sampPtrMap() {
//   return m_sampPtrMap;
// }

// const QMap<ItemType, ItemPtr> &DataSrv::itemPtrMap() { return m_itemPtrMap; }

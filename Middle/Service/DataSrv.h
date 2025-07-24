#ifndef DATASRV_H
#define DATASRV_H

#include <QObject>

#include "Database/Po/PeakPo.h"
#include "Database/Po/SubItemPo.h"
#include "Middle/Model/IGroupModel.h"
#include "Singleton.h"

class DataSrv : public QObject, public Singleton<DataSrv> {
  Q_OBJECT
 public:
  explicit DataSrv(QObject* parent = nullptr);

  //  IGroupModel* model();
  //  void setSelectRow(int row) { m_selectRow = row; }
  //  int selectRow() { return m_selectRow; }

  //  //[0]
  //  void setItem(ItemPtr ptr);
  //  const ItemPtr Item();

  //  //[1]
  //  const QMap<PeakType, PeakValuePtr>& peakPtrMap();

  //  //[2]
  //  void initItemData();
  //  const QMap<ItemType, ItemPtr>& itemPtrMap();
  //  size_t itemCount();

  //  //[3]
  //  const QMap<long, SampTypePtr>& sampTypePtrMap();
  //  const QMap<QPair<long, ItemType>, SampPtr>& sampPtrMap();

  // private:
  //  IGroupModel* m_model;
  //  ItemPtr m_igPtr;
  //  int m_selectRow = -1;

  //  QMap<PeakType, PeakValuePtr> m_peakPtrMap;
  //  QMap<ItemType, ItemPtr> m_itemPtrMap;
  //  QMap<long, SampTypePtr> m_sampTypePtrMap;
  //  QMap<QPair<long, ItemType>, SampPtr> m_sampPtrMap;
};

#endif  // DATASRV_H

#ifndef REACARDSRV_H
#define REACARDSRV_H

#include <QObject>
#include <QStandardItemModel>

#include "Database/Po/ItemGroupPo.h"
#include "Database/Po/ItemPo.h"
#include "Database/Po/PeakValuePo.h"
#include "Singleton.h"

class ReaCardSrv : public QObject, public Singleton<ReaCardSrv> {
  Q_OBJECT
  friend class Singleton<ReaCardSrv>;
  explicit ReaCardSrv(QObject* parent = nullptr);

 public:
  //[0]
  void setItemGroup(ItemGroupPtr ptr);
  const ItemGroupPtr itemGroup();

  //[1]
  const QMap<PeakValuePo::PeakType, PeakValuePtr>& peakPtrMap();

  //[2]
  void initItemData();
  const QMap<ItemPo::ItemType, ItemPtr>& itemPtrMap();
  size_t itemCount();

 private:
  ItemGroupPtr m_igPtr;
  QMap<PeakValuePo::PeakType, PeakValuePtr> m_peakPtrMap;
  QMap<ItemPo::ItemType, ItemPtr> m_itemPtrMap;
};

#endif  // REACARDSRV_H

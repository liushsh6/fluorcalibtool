#ifndef ITEMGROUPPO_H
#define ITEMGROUPPO_H

#include <QObject>

#include "../Base/APo.h"

class ItemPo;
class PeakValuePo;

typedef QSharedPointer<ItemPo> ItemPtr;
typedef QVector<ItemPtr> ItemPoPtrVect;

typedef QSharedPointer<PeakValuePo> PeakValuePtr;
typedef QVector<PeakValuePtr> PeakValuePtrVect;

class APP_DLL_EXPORT ItemGroupPo : public APo {
  QX_PERSISTABLE_HPP(ItemGroupPo)
 public:
  QString m_code; /** 项目代号 **/
  QString m_name; /** 项目名称 **/

  QString m_batchNumber;  /** 批次 **/
  quint32 m_serialNumber; /** 试剂序列 **/
  QDate m_expiration;     /** 过期时间 **/

  ItemPoPtrVect m_itemPtrVect;         /** 项目列表 1->n **/
  PeakValuePtrVect m_peakValuePtrVect; /** 峰值列表 1->n **/
};

typedef QSharedPointer<ItemGroupPo> ItemGroupPtr;

QX_REGISTER_HPP_PO(ItemGroupPo, APo, 0)

#endif  // ITEMGROUPPO_H

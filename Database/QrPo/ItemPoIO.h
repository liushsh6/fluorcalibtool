#ifndef ITEMPOIO_H
#define ITEMPOIO_H

#include <QDataStream>

#include "../Po/FittingPo.h"
#include "../Po/ItemPo.h"
#include "../Po/PeakPo.h"
#include "../Po/RangePo.h"
#include "../Po/SubItemPo.h"

namespace item_io {

/*———————————————— 辅助宏 ————————————————*/
#define WRITE_ENUM(e) out << static_cast<quint32>(e)
#define READ_ENUM(e, type)         \
  {                                \
    quint32 _tmp;                  \
    in >> _tmp;                    \
    (e) = static_cast<type>(_tmp); \
  }

/*───────────── 前置声明：子对象的序列化函数 ─────────────*/
inline void serializeSubItemPo(QDataStream &, const SubItemPtr &);
inline void deserializeSubItemPo(QDataStream &, SubItemPtr &,
                                 SampTypePtrVect &);

inline void serializeSampTypePo(QDataStream &, const SampTypePtr &);
inline void deserializeSampTypePo(QDataStream &, SampTypePtr &);

inline void serializePeakPo(QDataStream &, const PeakPtr &);
inline void deserializePeakPo(QDataStream &, PeakPtr &);

/*────────────────────────────
 *  ItemPo  ->   QDataStream
 *───────────────────────────*/
inline void serializeItemPo(QDataStream &out, const ItemPtr &item) {
  /* 写一个存在标志位，允许 nullptr */
  out << static_cast<quint8>(item ? 1 : 0);
  if (!item) return;

  /* ---- 基本字段 ---- */
  WRITE_ENUM(item->m_deviceType);
  out << item->m_batchNumber << item->m_serialNumber << item->m_expiration
      << item->m_name << item->m_code << item->m_collectingPoints;

  /* ---- 测试参数 ---- */
  out << item->m_isRemoveBase << item->m_incubationTime;
  WRITE_ENUM(item->m_peakAlgor);

  out << item->m_isToTop << item->m_topThreshold;
  WRITE_ENUM(item->m_topPeakType);

  out << item->m_isToBottom << item->m_bottomThreshold;
  WRITE_ENUM(item->m_bottomPeakType);

  /* ---- 关联关系 ---- */
  /* 2) SampTypePo 列表 */
  out << quint32(item->m_sampTypePtrVect.size());
  for (const SampTypePtr &samp : item->m_sampTypePtrVect)
    serializeSampTypePo(out, samp);

  /* 1) SubItemPo 列表 */
  out << quint32(item->m_subItemPtrVect.size());
  for (const SubItemPtr &sub : item->m_subItemPtrVect)
    serializeSubItemPo(out, sub);

  /* 3) PeakPo 列表 */
  out << quint32(item->m_peakPtrVect.size());
  for (const PeakPtr &pk : item->m_peakPtrVect) serializePeakPo(out, pk);
}

/*────────────────────────────
 *  QDataStream  ->  ItemPo
 *───────────────────────────*/
inline void deserializeItemPo(QDataStream &in, ItemPtr &item) {
  quint8 hasData = 0;
  in >> hasData;
  if (!hasData) {
    item.clear();
    return;
  }

  // item.reset(new ItemPo);  // 分配实例
  item = QSharedPointer<ItemPo>::create();

  /* ---- 基本字段 ---- */
  READ_ENUM(item->m_deviceType, DeviceType);
  in >> item->m_batchNumber >> item->m_serialNumber >> item->m_expiration >>
      item->m_name >> item->m_code >> item->m_collectingPoints;

  /* ---- 测试参数 ---- */
  in >> item->m_isRemoveBase >> item->m_incubationTime;
  READ_ENUM(item->m_peakAlgor, PeakAlgor);

  in >> item->m_isToTop >> item->m_topThreshold;
  READ_ENUM(item->m_topPeakType, PeakType);

  in >> item->m_isToBottom >> item->m_bottomThreshold;
  READ_ENUM(item->m_bottomPeakType, PeakType);

  /* ---- 关联关系 ---- */
  quint32 cnt = 0;

  /* 2) SampTypePo 列表 */
  in >> cnt;
  item->m_sampTypePtrVect.resize(cnt);
  for (quint32 i = 0; i < cnt; ++i) {
    deserializeSampTypePo(in, item->m_sampTypePtrVect[i]);
    if (item->m_sampTypePtrVect[i])
      item->m_sampTypePtrVect[i]->m_itemPtr = item;
  }

  /* 1) SubItemPo 列表 */
  in >> cnt;
  item->m_subItemPtrVect.resize(cnt);
  for (quint32 i = 0; i < cnt; ++i) {
    deserializeSubItemPo(in, item->m_subItemPtrVect[i],
                         item->m_sampTypePtrVect);
    if (item->m_subItemPtrVect[i])  // 回填父指针
      item->m_subItemPtrVect[i]->m_itemPtr = item;
  }

  /* 3) PeakPo 列表 */
  in >> cnt;
  item->m_peakPtrVect.resize(cnt);
  for (quint32 i = 0; i < cnt; ++i) {
    deserializePeakPo(in, item->m_peakPtrVect[i]);
    if (item->m_peakPtrVect[i]) item->m_peakPtrVect[i]->m_itemPtr = item;
  }
}

/*══════════════════════════════════════════════════════
 *  RangePo  ↔  QDataStream
 *══════════════════════════════════════════════════════*/
inline void serializeRangePo(QDataStream &out, const RangePtr &range) {
  out << static_cast<quint8>(range ? 1 : 0);
  if (!range) return;

  out << range->m_id << range->m_minValue << range->m_maxValue
      << range->m_label;
}

inline void deserializeRangePo(QDataStream &in, RangePtr &range) {
  quint8 hasData;
  in >> hasData;
  if (!hasData) {
    range.clear();
    return;
  }

  // range.reset(new RangePo);
  range = QSharedPointer<RangePo>::create();

  in >> range->m_id >> range->m_minValue >> range->m_maxValue >> range->m_label;
}

/*══════════════════════════════════════════════════════
 *  FittingPo  ↔  QDataStream
 *══════════════════════════════════════════════════════*/
inline void serializeFittingPo(QDataStream &out, const FittingPtr &fit) {
  out << static_cast<quint8>(fit ? 1 : 0);
  if (!fit) return;

  WRITE_ENUM(fit->m_calibMethon);
  out << fit->m_calibPara << fit->m_calibData;
}

inline void deserializeFittingPo(QDataStream &in, FittingPtr &fit) {
  quint8 hasData;
  in >> hasData;
  if (!hasData) {
    fit.clear();
    return;
  }

  // fit.reset(new FittingPo);
  fit = QSharedPointer<FittingPo>::create();

  READ_ENUM(fit->m_calibMethon, calib::FiitingAlgo);
  in >> fit->m_calibPara >> fit->m_calibData;
}

/*══════════════════════════════════════════════════════
 *  SubItemPo  ↔  QDataStream
 *══════════════════════════════════════════════════════*/
inline void serializeSubItemPo(QDataStream &out, const SubItemPtr &sub) {
  out << static_cast<quint8>(sub ? 1 : 0);
  if (!sub) return;

  out << sub->m_name << sub->m_unit << sub->m_decimal;
  WRITE_ENUM(sub->m_calcType);
  out << sub->m_lineMin << sub->m_lineMax;

  /* -- RangePo 列表 -- */
  out << quint32(sub->m_rangePtrVect.size());
  for (const RangePtr &r : sub->m_rangePtrVect) serializeRangePo(out, r);

  /* -- FittingPo 列表 -- */
  std::sort(sub->m_fittingPtrVect.begin(), sub->m_fittingPtrVect.end(),
            [](const FittingPtr &a, const FittingPtr &b) {
              return a->m_id < b->m_id;
            });
  out << quint32(sub->m_fittingPtrVect.size());
  for (const FittingPtr &f : sub->m_fittingPtrVect) serializeFittingPo(out, f);
}

inline void deserializeSubItemPo(QDataStream &in, SubItemPtr &sub,
                                 SampTypePtrVect &stPtrVect) {
  quint8 hasData;
  in >> hasData;
  if (!hasData) {
    sub.clear();
    return;
  }

  // sub.reset(new SubItemPo);
  sub = QSharedPointer<SubItemPo>::create();

  in >> sub->m_name >> sub->m_unit >> sub->m_decimal;
  READ_ENUM(sub->m_calcType, CalculateType);
  in >> sub->m_lineMin >> sub->m_lineMax;

  /* -- RangePo 列表 -- */
  quint32 cnt;
  in >> cnt;
  sub->m_rangePtrVect.resize(cnt);
  for (quint32 i = 0; i < cnt; ++i) {
    deserializeRangePo(in, sub->m_rangePtrVect[i]);
    if (sub->m_rangePtrVect[i]) sub->m_rangePtrVect[i]->m_subItemPtr = sub;
  }

  /* -- FittingPo 列表 -- */
  // auto &stPtrVect = sub->m_itemPtr->m_sampTypePtrVect;

  in >> cnt;
  sub->m_fittingPtrVect.resize(cnt);
  for (quint32 i = 0; i < cnt; ++i) {
    deserializeFittingPo(in, sub->m_fittingPtrVect[i]);
    if (sub->m_fittingPtrVect[i]) sub->m_fittingPtrVect[i]->m_subItemPtr = sub;
    if (i < stPtrVect.size())
      sub->m_fittingPtrVect[i]->m_sampTypePtr = stPtrVect[i];
  }
}

/*══════════════════════════════════════════════════════
 *  SampTypePo  ↔  QDataStream
 *══════════════════════════════════════════════════════*/
inline void serializeSampTypePo(QDataStream &out, const SampTypePtr &samp) {
  out << static_cast<quint8>(samp ? 1 : 0);
  if (!samp) return;

  WRITE_ENUM(samp->m_sampType);

  /* -- FittingPo 列表 -- */
  out << quint32(samp->m_fittingPtrVect.size());
  for (const FittingPtr &f : samp->m_fittingPtrVect) serializeFittingPo(out, f);
}

inline void deserializeSampTypePo(QDataStream &in, SampTypePtr &samp) {
  quint8 hasData;
  in >> hasData;
  if (!hasData) {
    samp.clear();
    return;
  }

  // samp.reset(new SampTypePo);
  samp = QSharedPointer<SampTypePo>::create();

  READ_ENUM(samp->m_sampType, SampType);

  /* -- FittingPo 列表 -- */
  quint32 cnt;
  in >> cnt;
  samp->m_fittingPtrVect.resize(cnt);
  for (quint32 i = 0; i < cnt; ++i) {
    deserializeFittingPo(in, samp->m_fittingPtrVect[i]);
    if (samp->m_fittingPtrVect[i])
      samp->m_fittingPtrVect[i]->m_sampTypePtr = samp;
  }
}

/*══════════════════════════════════════════════════════
 *  PeakPo  ↔  QDataStream
 *══════════════════════════════════════════════════════*/
inline void serializePeakPo(QDataStream &out, const PeakPtr &pk) {
  out << static_cast<quint8>(pk ? 1 : 0);
  if (!pk) return;

  out << pk->m_id;
  WRITE_ENUM(pk->m_peakType);
  out << pk->m_startPos << pk->m_endPos << pk->m_number;
}

inline void deserializePeakPo(QDataStream &in, PeakPtr &pk) {
  quint8 hasData;
  in >> hasData;
  if (!hasData) {
    pk.clear();
    return;
  }

  // pk.reset(new PeakPo);
  pk = QSharedPointer<PeakPo>::create();

  in >> pk->m_id;
  READ_ENUM(pk->m_peakType, PeakType);
  in >> pk->m_startPos >> pk->m_endPos >> pk->m_number;
}

}  // namespace item_io

#endif  // ITEMPOIO_H

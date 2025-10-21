#ifndef ITEMPO_H
#define ITEMPO_H

#include <QObject>

#include "../Base/APo.h"
#include "MacrosLog.h"

class SubItemPo;
class SampTypePo;
class PeakPo;
class FittingPo;

typedef QSharedPointer<SubItemPo> SubItemPtr;
typedef QVector<SubItemPtr> SubItemPtrVect;

typedef QSharedPointer<SampTypePo> SampTypePtr;
typedef QVector<SampTypePtr> SampTypePtrVect;

typedef QSharedPointer<PeakPo> PeakPtr;
typedef QVector<PeakPtr> PeakPtrVect;

typedef QSharedPointer<FittingPo> FittingPtr;
typedef QVector<FittingPtr> FittingPtrVect;

class APP_DLL_EXPORT ItemPo : public APo {
  QX_PERSISTABLE_HPP(ItemPo)

public:
  ItemPo();
  ~ItemPo() { LOG_DEBUG << "~ItemPo()"; }

public:
  /*-------- 基本参数 --------*/
  DeviceType m_deviceType;    /** 适用机型 **/
  QString m_name;             /** 项目名称 **/
  QString m_code;             /** 项目代号 **/
  QString m_batchNumber;      /** 批次号 **/
  quint32 m_serialNumber;     /** 试剂序列 **/
  QDate m_expiration;         /** 过期时间 **/
  quint32 m_collectingPoints; /** 采集点数 **/

  /*-------- 测试参数 --------*/
  bool m_isRemoveBase = true;                  /** 是否去除本底 **/
  quint32 m_incubationTime = 100;              /** 孵育时间 **/
  PeakAlgor m_peakAlgor = PeakAlgor::PCM_Area; /** 峰值算法 **/

  bool m_isToTop = false;                      /** 是否冲顶 **/
  quint32 m_topThreshold = 6000;               /** 冲顶阈值 **/
  PeakType m_topPeakType = PeakType::PT_X1;    /** 冲顶峰值类别 **/
  bool m_isToBottom = false;                   /** 是否加样 **/
  quint32 m_bottomThreshold = 0;               /** 加样阈值 **/
  PeakType m_bottomPeakType = PeakType::PT_X1; /** 加样峰值类别 **/

  /*-------- 关联参数 --------*/
  QString m_sampTypeList;          /** 样本类型列表 **/
  SubItemPtrVect m_subItemPtrVect; /** 项目列表 1->n **/
  PeakPtrVect m_peakPtrVect;       /** 峰值列表 1->n **/

  /*-------- 定标参数（独立块） --------*/
  FittingPtrVect m_calibrationPtrVect; /** 定标数据集合 **/

  const SampTypePtrVect &sampTypePtrs() const;
  void setSampTypePtrs(const SampTypePtrVect &types);
  void appendSampType(const SampTypePtr &type);
  SampTypePtr takeLastSampType();
  void clearSampTypes();
  int sampTypeCount() const;
  bool sampTypesEmpty() const;
  SampTypePtr sampTypeAt(int index) const;
  void resyncSampTypeList();

  FittingPtrVect calibrationsForSubItem(qint64 subItemId) const;
  FittingPtrVect calibrationsForSampleType(qint64 sampTypeId) const;
  FittingPtrVect calibrationsForPair(qint64 subItemId, qint64 sampTypeId) const;
  void addCalibration(const FittingPtr &fit);
  void removeCalibrationById(qint64 fittingId);

private:
  void ensureSampTypeCache() const;
  void syncSampTypeListFromCache();

private:
  mutable QString m_sampTypeCacheSnapshot;
  mutable SampTypePtrVect m_sampTypeCache;
};

typedef QSharedPointer<ItemPo> ItemPtr;

QX_REGISTER_HPP_PO(ItemPo, APo, 0)

#endif // ITEMPO_H

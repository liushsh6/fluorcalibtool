#ifndef ITEMPO_H
#define ITEMPO_H

#include <QObject>

#include "../base/APo.h"
#include "utils/MacrosLog.h"

class SubItemPo;
class SampTypePo;
class FittingPo;
class CalibrationBindingPo;
class RangeProfilePo;
class PeakPo;

typedef QSharedPointer<SubItemPo> SubItemPtr;
typedef QVector<SubItemPtr> SubItemPtrVect;

typedef QSharedPointer<SampTypePo> SampTypePtr;
typedef QVector<SampTypePtr> SampTypePtrVect;

typedef QSharedPointer<PeakPo> PeakPtr;
typedef QVector<PeakPtr> PeakPtrVect;

typedef QSharedPointer<FittingPo> FittingPtr;
typedef QVector<FittingPtr> FittingPtrVect;
typedef QSharedPointer<CalibrationBindingPo> CalibrationBindingPtr;
typedef QVector<CalibrationBindingPtr> CalibrationBindingPtrVect;
typedef QSharedPointer<RangeProfilePo> RangeProfilePtr;
typedef QVector<RangeProfilePtr> RangeProfilePtrVect;

class APP_DLL_EXPORT ItemPo : public APo {
  QX_PERSISTABLE_HPP(ItemPo)

public:
  ItemPo() = default;
  ~ItemPo() { LOG_DEBUG << "~ItemPo()"; }

public:
  /*-------- 基本参数 --------*/
  DeviceType m_deviceType = DeviceType::DT_Fluor; /** 适用机型 **/
  QString m_name;                                 /** 项目名称 **/
  QString m_code;                                 /** 项目代号 **/
  QString m_batchNumber;                          /** 批次号 **/
  quint32 m_serialNumber;                         /** 试剂序列 **/
  QDate m_expiration;                             /** 过期时间 **/
  quint32 m_collectingPoints;                     /** 采集点数 **/

  /*-------- 测试参数 --------*/
  bool m_isRemoveBase = true;                  /** 是否去除本底 **/
  quint32 m_incubationTime = 100;              /** 孵育时间 **/
  PeakAlgor m_peakAlgor = PeakAlgor::PCM_Area; /** 峰值算法 **/

  bool m_isToTop = false;                      /** 是否冲顶 **/
  quint32 m_topThreshold = 60000;              /** 冲顶阈值 **/
  PeakType m_topPeakType = PeakType::PT_C;    /** 冲顶峰值类别 **/
  bool m_isToBottom = false;                   /** 是否加样 **/
  quint32 m_bottomThreshold = 100;             /** 加样阈值 **/
  PeakType m_bottomPeakType = PeakType::PT_C; /** 加样峰值类别 **/

  /*-------- 关联参数 --------*/
  PeakPtrVect m_peakPtrVect;         /** 峰值列表 1->n **/
  SubItemPtrVect m_subItemPtrVect;   /** 项目列表 1->n **/
  SampTypePtrVect m_sampTypePtrVect; /** 项目类型 1->n **/
  FittingPtrVect m_fittingPtrVect; /** 独立拟合曲线库 **/
  RangeProfilePtrVect m_rangeProfilePtrVect; /** 共享参考范围配置库 **/
  CalibrationBindingPtrVect m_bindingPtrVect; /** 项目 × 样本类型绑定 **/
};

typedef QSharedPointer<ItemPo> ItemPtr;

QX_REGISTER_HPP_PO(ItemPo, APo, 0)

#endif // ITEMPO_H

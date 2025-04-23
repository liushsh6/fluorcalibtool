#ifndef ITEMGROUPPO_H
#define ITEMGROUPPO_H

#include <QObject>

#include "../Base/APo.h"
#include "Public/Common/GlobalEnum.h"

class ItemPo;
class PeakValuePo;

typedef QSharedPointer<ItemPo> ItemPtr;
typedef QVector<ItemPtr> ItemPoPtrVect;

typedef QSharedPointer<PeakValuePo> PeakValuePtr;
typedef QVector<PeakValuePtr> PeakValuePtrVect;

class APP_DLL_EXPORT ItemGroupPo : public APo {
  QX_PERSISTABLE_HPP(ItemGroupPo)

 public:
  // 适用机型
  enum DeviceType { DT_Fluor = 0, DT_HandHeld };

  // 峰值算法
  enum PeakAlgor { PCM_Area = 0, PCM_Mean };

  // 样本类型
  enum SampleType {
    None = 0,            // 无
    WholeBlood,          // 全血
    Serum,               // 血清
    Plasma,              // 血浆
    Hair,                // 毛发
    Urine,               // 尿液
    Feces,               // 粪便
    CerebrospinalFluid,  // 脑脊液
    JointFluid,          // 关节液
    Tears,               // 泪液
    Semen,               // 精液
    ProstateFluid,       // 前列腺液
    VaginalSecretions,   // 阴道分泌物
    Sputum,              // 痰液
    Saliva,              // 唾液
    SerosalFluid,        // 浆膜腔积液
    Others               // 其他
  };

  enum PeakType { PT_C = 0, PT_T1, PT_T2, PT_T3 };

 public:
  DeviceType m_deviceType; /** 适用机型 **/

  QString m_batchNumber;  /** 批次号 **/
  quint32 m_serialNumber; /** 试剂序列 **/
  QDate m_expiration;     /** 过期时间 **/

  QString m_code; /** 项目代号 **/
  QString m_name; /** 项目名称 **/

  bool m_isRemoveBase = true;       /** 是否去除本底 **/
  quint32 m_incubationTime = 100;   /** 孵育时间 **/
  PeakAlgor m_peakAlgor = PCM_Area; /** 峰值算法 **/

  bool m_isToTop = false;            /** 是否冲顶 **/
  quint32 m_topThreshold = 6000;     /** 冲顶阈值 **/
  PeakType m_topPeakType = PT_T1;    /** 冲顶峰值类别 **/
  bool m_isToBottom = false;         /** 是否加样 **/
  quint32 m_bottomThreshold = 0;     /** 加样阈值 **/
  PeakType m_bottomPeakType = PT_T1; /** 加样峰值类别 **/

  SampleType m_sampleType = None; /** 样本类型 **/
  quint32 m_collectingPoints;     /** 采集点数 **/

  ECalibrateMethod m_calibMethon; /** 定标方法 **/

  ItemPoPtrVect m_itemPtrVect;         /** 项目列表 1->n **/
  PeakValuePtrVect m_peakValuePtrVect; /** 峰值列表 1->n **/
};

typedef QSharedPointer<ItemGroupPo> ItemGroupPtr;

QX_REGISTER_HPP_PO(ItemGroupPo, APo, 0)

#endif  // ITEMGROUPPO_H

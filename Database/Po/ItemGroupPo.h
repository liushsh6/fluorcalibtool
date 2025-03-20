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
  // 峰值算法
  enum PeakAlgor { PCM_Area, PCM_Mean };

  // 样本类型
  enum SampleType {
    None,                // 无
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

 public:
  QString m_batchNumber;  /** 批次号 **/
  quint32 m_serialNumber; /** 试剂序列 **/
  QDate m_expiration;     /** 过期时间 **/

  QString m_code; /** 项目代号 **/
  QString m_name; /** 项目名称 **/

  bool m_isRemoveBase;      /** 是否去除本底 **/
  quint32 m_incubationTime; /** 孵育时间 **/
  PeakAlgor m_peakAlgor;    /** 峰值算法 **/

  bool m_isToTop;            /** 是否冲顶 **/
  quint32 m_topThreshold;    /** 冲顶阈值 **/
  bool m_isToBottom;         /** 是否加样 **/
  quint32 m_bottomThreshold; /** 加样阈值 **/

  SampleType m_sampleType; /** 样本类型 **/

  ItemPoPtrVect m_itemPtrVect;         /** 项目列表 1->n **/
  PeakValuePtrVect m_peakValuePtrVect; /** 峰值列表 1->n **/
};

typedef QSharedPointer<ItemGroupPo> ItemGroupPtr;

QX_REGISTER_HPP_PO(ItemGroupPo, APo, 0)

#endif  // ITEMGROUPPO_H

#ifndef TITEMGROUPPO_H
#define TITEMGROUPPO_H

#include "Public/Common/GlobalEnum.h"

class TItemPo;
class TPeakValuePo;

typedef QSharedPointer<TItemPo> TItemPtr;
typedef QVector<TItemPtr> TItemPoPtrVect;

typedef QSharedPointer<TPeakValuePo> TPeakValuePtr;
typedef QVector<TPeakValuePtr> TPeakValuePtrVect;

class TItemGroupPo {
  QX_PERSISTABLE_HPP(ItemGroupPo)

 public:
  // 适用机型
  enum DeviceType { DT_Fluor, DT_HandHeld };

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

  enum PeakType { PT_C, PT_T1, PT_T2, PT_T3 };

 public:
};

#endif  // TITEMGROUPPO_H

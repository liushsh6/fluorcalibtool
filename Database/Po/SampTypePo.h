#ifndef SAMPTYPEPO_H
#define SAMPTYPEPO_H

#include <QObject>

#include "../Base/APo.h"
#include "ItemGroupPo.h"

class SampPo;
typedef QSharedPointer<SampPo> SampPtr;
typedef QVector<SampPtr> SampPtrVect;

class APP_DLL_EXPORT SampTypePo : public APo {
  QX_PERSISTABLE_HPP(SampTypePo)
 public:
  // 样本类型
  enum SampType {
    WholeBlood = 0,      // 全血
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
    Others,              // 其他
    Cat,                 // 猫
    Dog,                 // 狗
  };

 public:
  // int m_sampIndex;     /** 样本索引 **/
  SampType m_sampType; /** 样本类别 **/

  bool m_isDelete;

  ItemGroupPtr m_itemGroupPtr; /** 所属项目组 **/
  SampPtrVect m_sampPtrVect;   /** 样本实例 1->n **/
};

QX_REGISTER_HPP_PO(SampTypePo, APo, 0)

typedef QSharedPointer<SampTypePo> SampTypePtr;

QString enumToUiString(SampTypePo::SampType t);

#endif  // SAMPTYPEPO_H

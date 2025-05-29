#include "SampTypePo.h"

#include <QxOrm_Impl.h>

#include "Database/Base/precompiled.h"
#include "SampPo.h"

QX_REGISTER_CPP_PO(SampTypePo)
QX_PERSISTABLE_CPP(SampTypePo)

namespace qx {

template <>
void register_class(QxClass<SampTypePo> &t) {
  t.setName("t_samp_type");

  // t.data(&SampTypePo::m_sampIndex, "samp_index");
  t.data(&SampTypePo::m_sampType, "samp_type");

  t.data(&SampTypePo::m_isDelete, "is_delete");

  t.relationManyToOne(&SampTypePo::m_itemGroupPtr, "item_group_id");
  t.relationOneToMany(&SampTypePo::m_sampPtrVect, "list_samp", "samp_id");
}
}  // namespace qx

QString enumToUiString(SampType t) {
  static QMap<SampType, QString> sampleItems = {
      {SampType::WholeBlood, QObject::tr("全血")},
      {SampType::Serum, QObject::tr("血清")},
      {SampType::Plasma, QObject::tr("血浆")},
      {SampType::Hair, QObject::tr("毛发")},
      {SampType::Urine, QObject::tr("尿液")},
      {SampType::Feces, QObject::tr("粪便")},
      {SampType::CerebrospinalFluid, QObject::tr("脑脊液")},
      {SampType::JointFluid, QObject::tr("关节液")},
      {SampType::Tears, QObject::tr("泪液")},
      {SampType::Semen, QObject::tr("精液")},
      {SampType::ProstateFluid, QObject::tr("前列腺液")},
      {SampType::VaginalSecretions, QObject::tr("阴道分泌物")},
      {SampType::Sputum, QObject::tr("痰液")},
      {SampType::Saliva, QObject::tr("唾液")},
      {SampType::SerosalFluid, QObject::tr("浆膜腔积液")},
      {SampType::Others, QObject::tr("其他")},
      {SampType::Cat, QObject::tr("猫")},
      {SampType::Dog, QObject::tr("狗")}};

  return sampleItems[t];
}

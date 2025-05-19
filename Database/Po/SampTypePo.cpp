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

QString enumToUiString(SampTypePo::SampType t) {
  static QMap<SampTypePo::SampType, QString> sampleItems = {
      {SampTypePo::WholeBlood, QObject::tr("全血")},
      {SampTypePo::Serum, QObject::tr("血清")},
      {SampTypePo::Plasma, QObject::tr("血浆")},
      {SampTypePo::Hair, QObject::tr("毛发")},
      {SampTypePo::Urine, QObject::tr("尿液")},
      {SampTypePo::Feces, QObject::tr("粪便")},
      {SampTypePo::CerebrospinalFluid, QObject::tr("脑脊液")},
      {SampTypePo::JointFluid, QObject::tr("关节液")},
      {SampTypePo::Tears, QObject::tr("泪液")},
      {SampTypePo::Semen, QObject::tr("精液")},
      {SampTypePo::ProstateFluid, QObject::tr("前列腺液")},
      {SampTypePo::VaginalSecretions, QObject::tr("阴道分泌物")},
      {SampTypePo::Sputum, QObject::tr("痰液")},
      {SampTypePo::Saliva, QObject::tr("唾液")},
      {SampTypePo::SerosalFluid, QObject::tr("浆膜腔积液")},
      {SampTypePo::Others, QObject::tr("其他")},
      {SampTypePo::Cat, QObject::tr("猫")},
      {SampTypePo::Dog, QObject::tr("狗")}};

  return sampleItems[t];
}

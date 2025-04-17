#include "APo.h"

QX_REGISTER_CPP_PO(APo)

namespace qx {
template <>
void register_class(QxClass<APo>& t) {
  IxDataMember* pData = NULL;

  pData = t.id(&APo::m_id, "id");

  // pData = t.data(&APo::m_createTime, "create_time");
  // pData = t.data(&APo::m_updateTime, "update_time");
}
}  // namespace qx

void APo::onBeforeInsert(qx::dao::detail::IxDao_Helper* dao) {
  Q_UNUSED(dao);
  m_updateTime = QDateTime::currentDateTime();
  m_createTime = QDateTime::currentDateTime();
}

void APo::onBeforeUpdate(qx::dao::detail::IxDao_Helper* dao) {
  Q_UNUSED(dao);
  m_updateTime = QDateTime::currentDateTime();
}

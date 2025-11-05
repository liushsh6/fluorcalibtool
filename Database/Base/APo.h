#ifndef _QX_APO_H_
#define _QX_APO_H_

#include <QxOrm.h>

#include <QSharedPointer>

#include "Database/calibfit/Fluor/PoDef.h"
#include "export.h"

class APP_DLL_EXPORT APo : public qx::IxPersistable {
  QX_REGISTER_FRIEND_CLASS(APo)
public:
  APo() : m_id(-1) {}
  APo(long id) : m_id{id} {}
  APo(long id, QDateTime createTime, QDateTime updateTime)
      : m_id{id}, m_createTime{createTime}, m_updateTime{updateTime} {}
  virtual ~APo() {}
  void onBeforeInsert(qx::dao::detail::IxDao_Helper *dao);
  void onBeforeUpdate(qx::dao::detail::IxDao_Helper *dao);

public:
  long m_id;
  QDateTime m_createTime;
  QDateTime m_updateTime;
};

QX_REGISTER_ABSTRACT_CLASS(APo)
QX_REGISTER_HPP_PO(APo, qx::trait::no_base_class_defined, 0)

/************************************************************
 * QxDao_Trigger<APo> 是一个特化的模板结构体
 * 主要用于处理持久化操作（如插入、更新、删除、获取）的前后触发器。
 * ***********************************************************/
namespace qx {
namespace dao {
namespace detail {

template <> struct QxDao_Trigger<APo> {
  static inline void onBeforeInsert(APo *t,
                                    qx::dao::detail::IxDao_Helper *dao) {
    if (t) {
      t->onBeforeInsert(dao);
    }
  }
  static inline void onBeforeUpdate(APo *t,
                                    qx::dao::detail::IxDao_Helper *dao) {
    if (t) {
      t->onBeforeUpdate(dao);
    }
  }
  static inline void onBeforeDelete(APo *t,
                                    qx::dao::detail::IxDao_Helper *dao) {
    Q_UNUSED(t);
    Q_UNUSED(dao);
  }
  static inline void onBeforeFetch(APo *t, qx::dao::detail::IxDao_Helper *dao) {
    Q_UNUSED(t);
    Q_UNUSED(dao);
  }
  static inline void onAfterInsert(APo *t, qx::dao::detail::IxDao_Helper *dao) {
    Q_UNUSED(t);
    Q_UNUSED(dao);
  }
  static inline void onAfterUpdate(APo *t, qx::dao::detail::IxDao_Helper *dao) {
    Q_UNUSED(t);
    Q_UNUSED(dao);
  }
  static inline void onAfterDelete(APo *t, qx::dao::detail::IxDao_Helper *dao) {
    Q_UNUSED(t);
    Q_UNUSED(dao);
  }
  static inline void onAfterFetch(APo *t, qx::dao::detail::IxDao_Helper *dao) {
    Q_UNUSED(t);
    Q_UNUSED(dao);
  }
};

} // namespace detail
} // namespace dao
} // namespace qx

#endif // APO_H

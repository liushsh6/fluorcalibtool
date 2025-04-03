#include "RangePo.h"

#include <QxOrm_Impl.h>

QX_REGISTER_CPP_PO(RangePo)
// 用于将某个C++类声明为可以持久化的对象
QX_PERSISTABLE_CPP(RangePo)

namespace qx {

template <>
void register_class(QxClass<RangePo> &t) {
  t.setName("t_range");

  t.data(&RangePo::m_maxValue, "max_value");
  t.data(&RangePo::m_minValue, "min_value");
  t.data(&RangePo::m_label, "label");

  t.data(&RangePo::m_isDelete, "is_delete");

  t.relationManyToOne(&RangePo::m_itemPtr, "range_id");
}

}  // namespace qx

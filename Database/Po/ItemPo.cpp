#include "ItemPo.h"

#include <QxOrm_Impl.h>

#include "Database/Po/CalibDataPo.h"
#include "Database/Po/RangePo.h"

QX_REGISTER_CPP_PO(ItemPo)
//用于将某个C++类声明为可以持久化的对象
QX_PERSISTABLE_CPP(ItemPo)

namespace qx {

template <>
void register_class(QxClass<ItemPo> &t) {
  t.setName("t_item");

  t.data(&ItemPo::m_name, "name");
  t.data(&ItemPo::m_unit, "unit");
  t.data(&ItemPo::m_decimal, "decimal");
  t.data(&ItemPo::m_calcType, "calc_type");
  // t.data(&ItemPo::m_sampleType, "sample_type");
  t.data(&ItemPo::m_calibMethon, "calib_methon");
  t.data(&ItemPo::m_lineMin, "line_min");
  t.data(&ItemPo::m_lineMax, "line_max");

  t.relationManyToOne(&ItemPo::m_itemGroupPtr, "item_id");

  t.relationOneToMany(&ItemPo::m_rangePtrVect, "list_range", "range_id");
  t.relationOneToMany(&ItemPo::m_calibDataPtrVect, "list_calib_data",
                      "calib_data_id");

  // m_calibDataPtrVect
}

}  // namespace qx

#include "ItemPo.h"
#include <QxOrm_Impl.h>

QX_REGISTER_CPP(ItemPo)
QX_REGISTER_SERIALIZE_QDATASTREAM_CPP(ItemPo)

namespace qx {
template <> void register_class(QxClass<ItemPo> &t) {
  t.setName("t_item");
  t.id(&ItemPo::id, "id");
  t.data(&ItemPo::code, "code");
  t.data(&ItemPo::name, "name");
  t.data(&ItemPo::batchNumber, "batch_number");
  t.data(&ItemPo::expiration, "expiration");
  t.data(&ItemPo::deviceType, "device_type");
  t.data(&ItemPo::serialNumber, "serial_number");
  t.data(&ItemPo::collectingPoints, "collecting_points");
  t.data(&ItemPo::isRemoveBase, "is_remove_base");
  t.data(&ItemPo::incubationTime, "incubation_time");
  t.data(&ItemPo::peakAlgor, "peak_calc_method");
  t.data(&ItemPo::isToTop, "is_to_top");
  t.data(&ItemPo::topThreshold, "top_threshold");
  t.data(&ItemPo::topPeakType, "top_peak_type");
  t.data(&ItemPo::isToBottom, "is_to_bottom");
  t.data(&ItemPo::bottomThreshold, "bottom_threshold");
  t.data(&ItemPo::bottomPeakType, "bottom_peak_type");
  t.relationOneToMany(&ItemPo::subItems, "subItems", "item_id");
  t.relationOneToMany(&ItemPo::sampleTypes, "sampleTypes", "item_id");
  t.relationOneToMany(&ItemPo::peaks, "peaks", "item_id");
  t.relationOneToMany(&ItemPo::curves, "curves", "item_id");
  t.relationOneToMany(&ItemPo::rangeProfiles, "rangeProfiles", "item_id");
  t.relationOneToMany(&ItemPo::bindings, "bindings", "item_id");
  t.relationOneToMany(&ItemPo::measurements, "measurements", "item_id");
}
} // namespace qx

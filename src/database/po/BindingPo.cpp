#include "BindingPo.h"
#include <QxOrm_Impl.h>
QX_REGISTER_CPP(BindingPo)
QX_REGISTER_SERIALIZE_QDATASTREAM_CPP(BindingPo)
namespace qx {
template <> void register_class(QxClass<BindingPo> &t) {
  t.setName("d_binding");
  t.id(&BindingPo::id, "id");
  t.data(&BindingPo::itemId, "item_id");
  t.data(&BindingPo::subItemId, "sub_item_id")->setSqlType("INTEGER");
  t.data(&BindingPo::sampleTypeId, "samp_type_id")->setSqlType("INTEGER");
  t.data(&BindingPo::curveId, "fitting_id")->setSqlType("INTEGER");
  t.data(&BindingPo::rangeProfileId, "range_profile_id")->setSqlType("INTEGER");
  t.data(&BindingPo::calibrationFactor, "calibration_factor")
      ->setSqlType("REAL NOT NULL DEFAULT 1");
}
} // namespace qx

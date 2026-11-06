#include "FittingPo.h"
#include <QxOrm_Impl.h>

QX_REGISTER_CPP(FittingPo)
QX_REGISTER_SERIALIZE_QDATASTREAM_CPP(FittingPo)

namespace qx {
template <> void register_class(QxClass<FittingPo> &t) {
  t.setName("d_fitting");
  t.id(&FittingPo::id, "id");
  t.data(&FittingPo::itemId, "item_id");
  t.data(&FittingPo::name, "name");
  t.data(&FittingPo::method, "calib_method");
  t.data(&FittingPo::lineMin, "line_min");
  t.data(&FittingPo::lineMax, "line_max");
  t.data(&FittingPo::coefficientBlob, "calib_para");
  t.data(&FittingPo::breakpointsBlob, "breakpoints");
  t.data(&FittingPo::degree, "degree");
  t.relationOneToMany(&FittingPo::points, "points", "fitting_id");
}
} // namespace qx

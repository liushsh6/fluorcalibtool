#include "FittPointPo.h"
#include <QxOrm_Impl.h>

QX_REGISTER_CPP(FittPointPo)
QX_REGISTER_SERIALIZE_QDATASTREAM_CPP(FittPointPo)

namespace qx {
template <> void register_class(QxClass<FittPointPo> &t) {
  t.setName("d_fitt_point");
  t.id(&FittPointPo::id, "id");
  t.data(&FittPointPo::curveId, "fitting_id");
  t.data(&FittPointPo::concentration, "solubility")->setSqlType("FLOAT");
  t.data(&FittPointPo::response, "reactivity")->setSqlType("FLOAT");
}
} // namespace qx

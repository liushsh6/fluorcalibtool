#include "SampTypePo.h"
#include <QxOrm_Impl.h>

QX_REGISTER_CPP(SampTypePo)
QX_REGISTER_SERIALIZE_QDATASTREAM_CPP(SampTypePo)

namespace qx {
template <> void register_class(QxClass<SampTypePo> &t) {
  t.setName("t_samp_type");
  t.id(&SampTypePo::id, "id");
  t.data(&SampTypePo::itemId, "item_id");
  t.data(&SampTypePo::sampleType, "samp_type");
}
} // namespace qx

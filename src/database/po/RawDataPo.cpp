#include "RawDataPo.h"
#include <QxOrm_Impl.h>

QX_REGISTER_CPP(RawDataPo)
QX_REGISTER_SERIALIZE_QDATASTREAM_CPP(RawDataPo)

namespace qx {
template <> void register_class(QxClass<RawDataPo> &t) {
  t.setName("d_raw_data");
  t.id(&RawDataPo::id, "id");
  t.data(&RawDataPo::itemId, "item_id");
  t.data(&RawDataPo::sampleTypeId, "samp_type_id");
  t.data(&RawDataPo::solutionIndex, "solub_idx");
  t.data(&RawDataPo::newPayload, "raw_data");
}
} // namespace qx

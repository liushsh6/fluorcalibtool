#include "PeakPo.h"
#include <QxOrm_Impl.h>

QX_REGISTER_CPP(PeakPo)
QX_REGISTER_SERIALIZE_QDATASTREAM_CPP(PeakPo)

namespace qx {
template <> void register_class(QxClass<PeakPo> &t) {
  t.setName("d_peak");
  t.id(&PeakPo::id, "id");
  t.data(&PeakPo::itemId, "item_id");
  t.data(&PeakPo::peakType, "peak_type");
  t.data(&PeakPo::startPos, "start_pos");
  t.data(&PeakPo::endPos, "end_pos");
  t.data(&PeakPo::number, "number");
}
} // namespace qx

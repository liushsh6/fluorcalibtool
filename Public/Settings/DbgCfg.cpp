#include "DbgCfg.h"

namespace cfg {

template <>
void register_config(CfgClass<DbgCfg> &t) {
  t.bindItem(&DbgCfg::m_isRemoveBase, "removeBase", true);
  t.bindItem(&DbgCfg::m_peakAlgor, "peakAlgor", PeakAlgor::PCM_Area);
  t.bindItem(&DbgCfg::m_pos1Vect, "pos1Vect", {0, 150, 300, 450});
  t.bindItem(&DbgCfg::m_pos2Vect, "pos2Vect", {150, 300, 450, 600});
  t.bindItem(&DbgCfg::m_numberVect, "numberVect", {20, 20, 20, 20});
}

}  // namespace cfg

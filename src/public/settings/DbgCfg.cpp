#include "DbgCfg.h"

namespace cfg {

template <> void register_config(CfgClass<DbgCfg> &t) {
  t.bindItem(&DbgCfg::m_pointCount, "pointCount", 600);
  t.bindItem(&DbgCfg::m_isRemoveBase, "removeBase", true);
  t.bindItem(&DbgCfg::m_peakAlgor, "peakAlgor", PeakAlgor::PCM_Area);
  t.bindItem(&DbgCfg::m_pos1Vect, "pos1Vect", {0, 150, 300, 450});
  t.bindItem(&DbgCfg::m_pos2Vect, "pos2Vect", {150, 300, 450, 600});
  t.bindItem(&DbgCfg::m_numberVect, "numberVect", {20, 20, 20, 20});

  t.bindItem(&DbgCfg::m_formulaTypeVect, "formulaTypeVect", {0});
  t.bindItem(&DbgCfg::m_formulaP1Vect, "formulaP1Vect", {0});
  t.bindItem(&DbgCfg::m_formulaP2Vect, "formulaP2Vect", {1});
  t.bindItem(&DbgCfg::m_formulaP3Vect, "formulaP3Vect", {2});

  //
}

} // namespace cfg

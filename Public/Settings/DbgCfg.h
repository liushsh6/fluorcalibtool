#ifndef DBGCFG_H
#define DBGCFG_H

#include "AppConfig.h"
#include "Database/calibfit/Fluor/PoDef.h"

class DbgCfg {
public:
  bool m_isRemoveBase;
  PeakAlgor m_peakAlgor;
  std::vector<int> m_pos1Vect;
  std::vector<int> m_pos2Vect;
  std::vector<int> m_numberVect;

  bool operator==(const DbgCfg &other) const {
    return cfg::CfgClass<DbgCfg>::equals(*this, other);
  }
  bool operator!=(const DbgCfg &other) const { return !(*this == other); }
};

REGISTER_APP_CONFIG(DbgCfg)

#endif // DBGCFG_H

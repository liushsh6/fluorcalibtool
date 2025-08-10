#ifndef SYSCFG_H
#define SYSCFG_H

#include "AppConfig.h"
#include "EnumSets.h"

class SysCfg {
 public:
  QString m_ipAddress;

  bool operator==(const SysCfg& other) const {
    return cfg::CfgClass<SysCfg>::equals(*this, other);
  }
  bool operator!=(const SysCfg& other) const { return !(*this == other); }
};

REGISTER_APP_CONFIG(SysCfg)

#endif  // SYSCFG_H

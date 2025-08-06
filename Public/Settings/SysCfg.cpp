#include "SysCfg.h"

#include "AppConfig.h"

namespace cfg {

template <>
inline void register_config(CfgClass<SysCfg> &t) {
  t.bindItem(&SysCfg::m_ipAddress, "ipAddress", QString("192.168.3.240"));
}

}  // namespace cfg

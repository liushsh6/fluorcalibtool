#include "SysCfg.h"

namespace cfg {

template <>
void register_config(CfgClass<SysCfg> &t) {
  t.bindItem(&SysCfg::m_ipAddress, "ipAddress", QString("192.168.3.240"));
  t.bindItem(&SysCfg::m_language, "language", Language::Chinese);
}

}  // namespace cfg

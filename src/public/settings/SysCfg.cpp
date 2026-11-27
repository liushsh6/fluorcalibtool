#include "SysCfg.h"

namespace cfg {

template <> void register_config(CfgClass<SysCfg> &t) {
  t.bindItem(&SysCfg::m_ipAddress, "ipAddress", QString("192.168.3.240"));
  t.bindItem(&SysCfg::m_language, "language", Language::Chinese);
  t.bindItem(&SysCfg::m_theme, "theme", ThemeMode::VsLight);
  t.bindItem(&SysCfg::m_onboardingSeen, "onboardingSeen", false);
}

} // namespace cfg

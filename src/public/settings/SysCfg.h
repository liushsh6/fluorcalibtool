#ifndef SYSCFG_H
#define SYSCFG_H

#include "AppConfig.h"
#include "EnumSets.h"

enum class Language { Chinese = 0, English = 1, Spanish = 2 };
enum class ThemeMode { VsDark = 0, VsLight = 1 };

class SysCfg {
public:
  QString m_ipAddress;
  Language m_language;
  ThemeMode m_theme;
  bool m_onboardingSeen = false;

  bool operator==(const SysCfg &other) const {
    return cfg::CfgClass<SysCfg>::equals(*this, other);
  }
  bool operator!=(const SysCfg &other) const { return !(*this == other); }
};

REGISTER_APP_CONFIG(SysCfg)

#endif // SYSCFG_H

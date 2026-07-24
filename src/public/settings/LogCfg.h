#ifndef LOGCFG_H
#define LOGCFG_H

#include "AppConfig.h"

class LogCfg {
 public:
  quint32 m_maxFileNum;  // 最大文件个数数量
  quint32 m_maxLineNum;  // 最大单文件行数
  quint32 m_maxStgSize;  // 最大单文件存储大小

  bool operator==(const LogCfg& other) const {
    return cfg::CfgClass<LogCfg>::equals(*this, other);
  }
  bool operator!=(const LogCfg& other) const { return !(*this == other); }
};

REGISTER_APP_CONFIG(LogCfg)

#endif  // LOGCFG_H

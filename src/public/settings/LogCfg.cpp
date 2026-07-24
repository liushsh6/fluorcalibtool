#include "LogCfg.h"

namespace cfg {

template <>
void register_config(CfgClass<LogCfg> &t) {
  t.bindItem(&LogCfg::m_maxFileNum, "maxFileNum", 5u);
  t.bindItem(&LogCfg::m_maxLineNum, "maxLineNum", 5001u);
  t.bindItem(&LogCfg::m_maxStgSize, "maxStgSize", 2100000u);
}

}  // namespace cfg

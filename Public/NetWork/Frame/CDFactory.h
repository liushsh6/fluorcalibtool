#ifndef CDFACTORY_H
#define CDFACTORY_H

#include <functional>
#include <stdexcept>
#include <unordered_map>

#include "InstrDef.h"
#include "Public/Utils/Singleton.h"

namespace cdt {

class ICmdData;

class CDFactory : public Singleton<CDFactory> {
  friend class Singleton<CDFactory>;

 public:
  using CreatorFunc = std::function<std::unique_ptr<ICmdData>()>;

  template <typename T>
  void registerCmd(Instruction instr) {
    m_creators[instr] = []() { return std::make_unique<T>(); };
  }

  std::unique_ptr<ICmdData> create(Instruction type) {
    auto it = m_creators.find(type);
    return (it != m_creators.end()) ? it->second() : nullptr;
  }

 private:
  std::unordered_map<Instruction, CreatorFunc> m_creators;
};

}  // namespace cdt

#define REGISTER_RQS(Instr, CmdData) \
  cdt::CDFactory::instance().registerCmd<CmdData>(Instr)

#endif  // CDFACTORY_H

#ifndef APPCONFIG_H
#define APPCONFIG_H

#include <QDebug>
#include <QObject>
#include <QSettings>
#include <QVariant>
#include <functional>
#include <memory>
#include <type_traits>
// #include <poiner>

#include "utils/Singleton.h"

template <class T>
struct is_std_vector : std::false_type {};
template <class U, class Alloc>
struct is_std_vector<std::vector<U, Alloc>> : std::true_type {
  using value_type = U;
};

template <class U>
using PersistScalar_t =
    typename std::conditional<std::is_enum<U>::value, qint32, U>::type;

namespace cfg {
template <class Config>
class CfgClass;

class App : public Singleton<App> {
 public:
  void setFileName(QString fileName) {
    m_settingsPtr.reset(new QSettings(fileName, QSettings::IniFormat));
  }

  template <class Config>
  void createSettings(QString groupName) {
    auto& cfgClass = CfgClass<Config>::instance();
    cfgClass.registerConfig();
    cfgClass.m_groupName = groupName;

    // 初始化数据
    for (auto& binding : cfgClass.m_bindings) {
      QString keyStr =
          QString("%1/%2").arg(cfgClass.m_groupName).arg(binding.m_key);

      if (!m_settingsPtr->contains(keyStr)) {
        m_settingsPtr->setValue(keyStr, binding.m_defaultValue);
      }
    }

    // 加载数据
    for (auto& binding : cfgClass.m_bindings) {
      QString keyStr =
          QString("%1/%2").arg(cfgClass.m_groupName).arg(binding.m_key);

      QVariant val = m_settingsPtr->value(keyStr);
      binding.m_setter(&cfgClass.m_config, val);
    }
  }

  template <class Config>
  void read(Config& cfg) {
    cfg = CfgClass<Config>::instance().config();
  }

  template <class Config>
  const Config& read() {
    return CfgClass<Config>::instance().config();
  }

  template <class Config>
  void write(const Config& cfg) {
    auto& cfgClass = CfgClass<Config>::instance();
    cfgClass.m_config = cfg;
    for (const auto& binding : cfgClass.m_bindings) {
      QString fullKey = cfgClass.getFullKey(binding.m_key);
      m_settingsPtr->setValue(fullKey, binding.m_getter(&cfg));
    }
  }

  template <class Config>
  void restore() {
    auto& cfgClass = CfgClass<Config>::instance();
    for (auto& binding : cfgClass.m_bindings) {
      binding.m_setter(&cfgClass.m_config, binding.defaultValue);
      QString fullKey = cfgClass.getFullKey(binding.key);
      m_settingsPtr->setValue(fullKey, binding.defaultValue);
    }
  }

 private:
  std::shared_ptr<QSettings> m_settingsPtr;
};

template <class T>
void register_config(T& t) {
  Q_UNUSED(t)
  LOG_INFO;
}

template <class Config>
class CfgClass : public Singleton<CfgClass<Config>> {
  friend class App;

 public:
  template <typename T,
            typename std::enable_if<!is_std_vector<T>::value, int>::type = 0>
  void bindItem(T Config::*memberPtr, const QString& key, T defaultVal) {
    using PersistT = PersistScalar_t<T>;  // int / qint32 / bool / double …
    m_bindings.push_back(Binding{
        key, static_cast<PersistT>(defaultVal),
        [memberPtr](const Config* po) -> QVariant {
          return QVariant::fromValue(static_cast<PersistT>(po->*memberPtr));
        },
        [memberPtr](Config* po, const QVariant& v) {
          po->*memberPtr = static_cast<T>(v.value<PersistT>());
        }});
  }

  template <typename VecT,
            std::enable_if_t<is_std_vector<VecT>::value, int> = 0>
  void bindItem(VecT Config::*memberPtr, const QString& key,
                const VecT& defaultVal) {
    using U = typename VecT::value_type;
    using PersistU = PersistScalar_t<U>;

    auto toVariant = [](const VecT& vec) {
      QVariantList list;
      list.reserve(int(vec.size()));  // Qt4.2+ OK
      for (const auto& x : vec)
        list << QVariant::fromValue(static_cast<PersistU>(x));
      return list;
    };
    auto fromVariant = [](const QVariant& var) {
      VecT v;
      const auto list = var.toList();
      v.reserve(size_t(list.size()));
      for (const auto& item : list)
        v.push_back(static_cast<U>(item.value<PersistU>()));
      return v;
    };

    m_bindings.emplace_back(
        Binding{key, toVariant(defaultVal),
                [memberPtr, toVariant](const Config* po) {
                  return toVariant(po->*memberPtr);
                },
                [memberPtr, fromVariant](Config* po, const QVariant& var) {
                  po->*memberPtr = fromVariant(var);
                }});
  }

  const Config& config() { return m_config; }

  size_t size() { return m_bindings.size(); }

  void registerConfigIfNeeded() {
    if (!m_registered) {
      register_config<CfgClass<Config>>(*this);
      // register_config(*this);
      m_registered = true;
    }
  }

  static bool equals(const Config& a, const Config& b) {
    auto& cfgClass = CfgClass<Config>::instance();
    cfgClass.registerConfigIfNeeded();  // 确保 m_bindings 已经填好

    for (const auto& binding : cfgClass.m_bindings) {
      QVariant va = binding.m_getter(&a);
      QVariant vb = binding.m_getter(&b);
      if (va != vb) {
        return false;
      }
    }
    return true;
  }

 private:
  void registerConfig() { register_config<CfgClass<Config>>(*this); }

  QString getFullKey(const QString& key) const {
    return QString("%1/%2").arg(m_groupName, key);
  }

 private:
  struct Binding {
    QString m_key;
    QVariant m_defaultValue;
    std::function<QVariant(const Config*)> m_getter;
    std::function<void(Config*, const QVariant&)> m_setter;
  };

  Config m_config;
  QString m_groupName;
  std::vector<Binding> m_bindings;

  bool m_registered = false;  // 防止重复注册
};

}  // namespace cfg

#define REGISTER_APP_CONFIG(Config) \
  template <>                       \
  void cfg::register_config(cfg::CfgClass<Config>&);

#endif  // APPCONFIG_H

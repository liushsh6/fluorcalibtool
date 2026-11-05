#pragma once
#include <QCoreApplication>
#include <QSet>
#include <QString>
#include <cmath>
#include "../po/BindingPo.h"
#include "../po/PeakPo.h"
#include "../po/FittingPo.h"
#include "../po/RangeProfilePo.h"
#include "../po/SampTypePo.h"
#include "../po/SubItemPo.h"
#include "../po/NormalRange.h"

// Software-only integrity checks, shared by every Qt write entrypoint.
// Incomplete projects may be saved as drafts, but referenced profiles
// must be valid. Full matrix validation is enforced by QR export.
class ItemValidator {
public:
  static QString check(const ItemPtr &item) {
    auto tr = [](const char *s) {
      return QCoreApplication::translate("ItemValidator", s);
    };
    if (!item) return tr("试剂数据为空。");
    if (item->m_subItemPtrVect.size() > 5 || item->m_sampTypePtrVect.size() > 6)
      return tr("检测项目或样本类型超出上限。");
    for (const auto &sub : item->m_subItemPtrVect)
      if (!sub) return tr("存在无效检测项目。");
    QSet<quint32> kinds;
    for (const auto &sample : item->m_sampTypePtrVect) {
      if (!sample) return tr("存在无效样本类型。");
      auto kind = static_cast<quint32>(sample->m_sampType);
      if (kinds.contains(kind)) return tr("样本类型重复。");
      kinds.insert(kind);
    }
    QSet<quint32> peakTypes;
    for (const auto &peak : item->m_peakPtrVect) {
      if (!peak) return tr("存在无效峰值配置。");
      const auto pt = static_cast<quint32>(peak->m_peakType);
      if (pt >= 6 || peakTypes.contains(pt))
        return tr("峰值类型无效或重复。");
      peakTypes.insert(pt);
    }
    QSet<QString> names;
    for (const auto &profile : item->m_rangeProfilePtrVect) {
      if (!profile || profile->m_name.trimmed().isEmpty())
        return tr("参考范围配置名称不能为空。");
      const auto name = profile->m_name.trimmed();
      if (names.contains(name)) return tr("参考范围配置名称重复。");
      if (!normal_range::isValid(profile->m_rangePtrVect))
        return tr("每组参考范围必须有1至6个有效区间，且至少一个为正常范围。");
      names.insert(name);
    }
    QSet<int> cells;
    for (const auto &binding : item->m_bindingPtrVect) {
      if (!binding || !binding->m_subItemPtr || !binding->m_sampTypePtr)
        return tr("存在无效绑定记录。");
      if (!binding->m_fittingPtr && !binding->m_rangeProfilePtr)
        return tr("存在空绑定记录。");
      const int sub = findByIdentity(item->m_subItemPtrVect, binding->m_subItemPtr);
      const int sample = findByIdentity(item->m_sampTypePtrVect, binding->m_sampTypePtr);
      const int fit = findByIdentity(item->m_fittingPtrVect, binding->m_fittingPtr);
      const int range = findByIdentity(item->m_rangeProfilePtrVect, binding->m_rangeProfilePtr);
      if (sub < 0 || sample < 0 ||
          (binding->m_fittingPtr && fit < 0) ||
          (binding->m_rangeProfilePtr && range < 0))
        return tr("绑定引用不属于当前试剂。");
      const int cell = sub * 6 + sample;
      if (cells.contains(cell)) return tr("检测项目和样本类型存在重复绑定。");
      cells.insert(cell);
      if (binding->m_rangeProfilePtr &&
          !normal_range::isValid(binding->m_rangeProfilePtr->m_rangePtrVect))
        return tr("绑定的参考范围区间无效。");
    }
    return {};
  }

private:
  template<typename Vec>
  static int findByIdentity(const Vec &values,
                            const typename Vec::value_type &target) {
    for (int i = 0; i < values.size(); ++i) {
      const auto &v = values[i];
      if (v && target &&
          (v == target || (v->m_id > 0 && target->m_id > 0 &&
                           v->m_id == target->m_id)))
        return i;
    }
    return -1;
  }
};

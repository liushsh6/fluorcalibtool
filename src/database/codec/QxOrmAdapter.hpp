#pragma once

#ifdef QT_CORE_LIB
#include <QDate>
#include <QCoreApplication>
#include <QSet>
#include <cmath>
#include <QDebug>
#include <QSharedPointer>
#include <QString>
#include <QVector>
#include <algorithm>
#include <array>
#include <string>

#include "../po/FittPointPo.h"
#include "../po/BindingPo.h"
#include "../po/FittingPo.h"
#include "../po/ItemPo.h"
#include "../po/NormalRange.h"
#include "../store/ItemValidator.hpp"
#include "../po/PeakPo.h"
#include "../po/RangePo.h"
#include "../po/RangeProfilePo.h"
#include "../po/SampTypePo.h"
// Model meta
#include "../calibfit/iface/FittingEnumDef.hpp"
#include "../calibfit/iface/PcModelAdapter.hpp"
#endif

namespace item_io {

class QxOrmAdapter {
public:
#ifdef QT_CORE_LIB
  using ItemPtr = ::ItemPtr;       // from your Po headers
  using FittingPtr = ::FittingPtr; // from your Po headers
  using PeakPtrVect = decltype(ItemPtr()->m_peakPtrVect);
  using RangePtrVect = ::RangePtrVect;
  using FittPointPtrVect = decltype(FittingPtr()->m_fittingPointVect);

  static QString validationError(const ItemPtr &item,
                                 const QVector<FittingPtr> &fittings);

  // ---- outward API ----
  bool itemWithFittingsToProto(const ItemPtr &item,
                               const QVector<FittingPtr> &fittings,
                               ProtoMessage &proto);
  bool fromProto(const ProtoMessage &proto, /*out*/ ItemPtr &item,
                 /*out*/ QVector<FittingPtr> &fittings);

private:
  // ===== helpers ported from DefaultBackend.cpp =====
  static std::string toStdString(const QString &text) {
    QByteArray utf8 = text.toUtf8();
    return std::string(utf8.constData(), static_cast<size_t>(utf8.size()));
  }
  static QString toQString(const std::string &text) {
    return QString::fromUtf8(text.data(), static_cast<int>(text.size()));
  }
  static int toDateNumber(const QDate &date) {
    if (!date.isValid())
      return 0;
    return date.year() * 10000 + date.month() * 100 + date.day();
  }
  static QDate fromDateNumber(int value) {
    if (value <= 0)
      return {};
    const int year = value / 10000;
    const int month = (value / 100) % 100;
    const int day = value % 100;
    QDate date(year, month, day);
    return date.isValid() ? date : QDate();
  }

  // ----- fill Item -----
  static void fillRanges(const RangePtrVect &ranges, fluor::RangeProfile *sub_msg) {
    for (const auto &rangePtr : ranges) {
      if (rangePtr.isNull())
        continue;
      auto *range_msg = sub_msg->add_ranges();
      range_msg->set_minvalue(static_cast<float>(rangePtr->m_minValue));
      range_msg->set_maxvalue(static_cast<float>(rangePtr->m_maxValue));
      range_msg->set_label(toStdString(rangePtr->m_label));
      range_msg->set_isnormal(rangePtr->m_isNormal);
      range_msg->set_sortorder(static_cast<uint32_t>(sub_msg->ranges_size() - 1));
      range_msg->set_resultcode(rangePtr->m_resultCode);
    }
  }
  static void fillSubItems(const ItemPtr &item, fluor::Item *item_msg) {
    for (const auto &subPtr : item->m_subItemPtrVect) {
      if (subPtr.isNull())
        continue;
      auto *sub_msg = item_msg->add_subitems();
      sub_msg->set_name(toStdString(subPtr->m_name));
      sub_msg->set_unit(toStdString(subPtr->m_unit));
      sub_msg->set_decimal(subPtr->m_decimal);
      sub_msg->set_flags(subPtr->m_flags);
      sub_msg->set_sortorder(static_cast<uint32_t>(item_msg->subitems_size() - 1));

      sub_msg->set_p1(static_cast<int32_t>(subPtr->m_p1));
      sub_msg->set_p2(static_cast<int32_t>(subPtr->m_p2));
      sub_msg->set_p3(static_cast<int32_t>(subPtr->m_p3));
      sub_msg->set_formulatype(static_cast<int32_t>(subPtr->m_formulaType));

      // Reference ranges are stored in shared RangeProfile payloads.
    }
  }
  static void fillPeaks(const PeakPtrVect &peaks, fluor::Item *item_msg) {
    for (const auto &peakPtr : peaks) {
      if (peakPtr.isNull())
        continue;
      auto *peak_msg = item_msg->add_peaks();
      peak_msg->set_peaktype(static_cast<int32_t>(peakPtr->m_peakType));
      peak_msg->set_startpos(peakPtr->m_startPos);
      peak_msg->set_endpos(peakPtr->m_endPos);
      peak_msg->set_number(peakPtr->m_number);
    }
  }
  static void fillSampleTypes(const ItemPtr &item, fluor::Item *item_msg) {
    const auto &sampVect = item->m_sampTypePtrVect;
    for (const auto &sampPtr : sampVect) {
      if (sampPtr.isNull())
        continue;
      item_msg->add_samptypes(static_cast<int32_t>(sampPtr->m_sampType));
    }
  }
  static void fillItemMessage(const ItemPtr &item, fluor::Item *item_msg) {
    item_msg->set_devicetype(static_cast<int32_t>(item->m_deviceType));
    item_msg->set_name(toStdString(item->m_name));
    item_msg->set_code(toStdString(item->m_code));
    item_msg->set_batchnumber(toStdString(item->m_batchNumber));
    item_msg->set_serialnumber(static_cast<int32_t>(item->m_serialNumber));
    item_msg->set_expiration(toDateNumber(item->m_expiration));
    item_msg->set_isremovebase(item->m_isRemoveBase);
    item_msg->set_incubationtime(item->m_incubationTime);
    item_msg->set_peakalgor(static_cast<int32_t>(item->m_peakAlgor));
    item_msg->set_istotop(item->m_isToTop);
    item_msg->set_topthreshold(item->m_topThreshold);
    item_msg->set_toppeaktype(static_cast<int32_t>(item->m_topPeakType));
    item_msg->set_istobottom(item->m_isToBottom);
    item_msg->set_bottomthreshold(item->m_bottomThreshold);
    item_msg->set_bottompeaktype(static_cast<int32_t>(item->m_bottomPeakType));
    item_msg->set_collectingpoints(item->m_collectingPoints);
    fillSampleTypes(item, item_msg);
    fillPeaks(item->m_peakPtrVect, item_msg);
    fillSubItems(item, item_msg);
  }

  // ----- indices -----
  static int subItemIndex(const ItemPtr &item, const SubItemPtr &subItem) {
    if (subItem.isNull())
      return -1;
    ItemPtr owner = item.isNull() ? subItem->m_itemPtr : item;
    if (owner.isNull())
      return -1;
    const auto &subs = owner->m_subItemPtrVect;
    for (int idx = 0; idx < subs.size(); ++idx) {
      const auto &ptr = subs.at(idx);
      if (ptr == subItem)
        return idx;
      if (!ptr.isNull() && ptr->m_id != 0 && ptr->m_id == subItem->m_id)
        return idx;
    }
    return -1;
  }
  static int sampTypeIndex(const ItemPtr &item, const SampTypePtr &sampType) {
    if (sampType.isNull())
      return -1;
    ItemPtr owner = item.isNull() ? sampType->m_itemPtr : item;
    if (owner.isNull())
      return -1;
    const auto &types = owner->m_sampTypePtrVect;
    for (int idx = 0; idx < types.size(); ++idx) {
      const auto &ptr = types.at(idx);
      if (ptr == sampType)
        return idx;
      if (!ptr.isNull() && ptr->m_id != 0 && ptr->m_id == sampType->m_id)
        return idx;
    }
    return -1;
  }

  static bool sameFit(const FittingPtr &a, const FittingPtr &b) {
    return a && b && (a == b ||
         (a->m_id > 0 && b->m_id > 0 && a->m_id == b->m_id));
  }
  static int profileIndex(const QVector<FittingPtr> &profiles, const FittingPtr &fit) {
    for (int i = 0; i < profiles.size(); ++i)
      if (sameFit(profiles.at(i), fit)) return i;
    return -1;
  }
  static QVector<FittingPtr> hydrateFittings(const fluor::ItemPackage &package,
                                             const ItemPtr &item) {
    QVector<FittingPtr> list;
    list.reserve(package.fittings_size());
    for (const auto &payload : package.fittings()) {
      auto fit = QSharedPointer<FittingPo>::create();
      fit->m_id = -1;
      fit->m_name = QCoreApplication::translate(
          "QxOrmAdapter", "导入曲线 %1").arg(list.size() + 1);
      fit->m_itemPtr = item;
      calibfit::PcModelAdapter adapter;
      if (!adapter.createFromProto(payload) || !fit->fromCalibModel(adapter))
        return {};
      list.append(fit);
    }
    return list;
  }

  static bool hydrateRangeProfiles(const fluor::ItemPackage &package,
                                   const ItemPtr &item) {
    item->m_rangeProfilePtrVect.clear();
    for (const auto &entry : package.rangeprofiles()) {
      auto profile = QSharedPointer<RangeProfilePo>::create();
      profile->m_id = -1;
      profile->m_name = QCoreApplication::translate("QxOrmAdapter", "导入范围 %1")
                            .arg(item->m_rangeProfilePtrVect.size() + 1);
      profile->m_itemPtr = item;
      for (const auto &src : entry.ranges()) {
        auto range = QSharedPointer<RangePo>::create();
        range->m_id = -1;
        range->m_minValue = src.minvalue();
        range->m_maxValue = src.maxvalue();
        range->m_label = toQString(src.label());
        range->m_isNormal = src.isnormal();
        range->m_sortOrder = src.sortorder();
        range->m_resultCode = src.resultcode();
        range->m_rangeProfilePtr = profile;
        profile->m_rangePtrVect.append(range);
      }
      item->m_rangeProfilePtrVect.append(profile);
    }
    return true;
  }

  static bool hydrateBindings(const fluor::ItemPackage &package,
                              const ItemPtr &item, const QVector<FittingPtr> &fits) {
    item->m_bindingPtrVect.clear();
    for (const auto &entry : package.bindings()) {
      const auto subIdx = static_cast<int>(entry.subitemindex());
      const auto sampleIdx = static_cast<int>(entry.samptypeindex());
      const auto fitIdx = static_cast<int>(entry.fittingindex());
      const auto rangeIdx = static_cast<int>(entry.rangeprofileindex());
      if (subIdx < 0 || subIdx >= item->m_subItemPtrVect.size() ||
          sampleIdx < 0 || sampleIdx >= item->m_sampTypePtrVect.size() ||
          fitIdx < 0 || fitIdx >= fits.size() ||
          rangeIdx < 0 || rangeIdx >= item->m_rangeProfilePtrVect.size())
        return false;
      auto binding = QSharedPointer<BindingPo>::create();
      binding->m_id = -1;
      binding->m_itemPtr = item;
      binding->m_subItemPtr = item->m_subItemPtrVect.at(subIdx);
      binding->m_sampTypePtr = item->m_sampTypePtrVect.at(sampleIdx);
      binding->m_fittingPtr = fits.at(fitIdx);
      binding->m_rangeProfilePtr = item->m_rangeProfilePtrVect.at(rangeIdx);
      item->m_bindingPtrVect.append(binding);
    }
    return true;
  }

  static SubItemPtr makeSubItem(const ItemPtr &owner,
                                const fluor::SubItem &sub_msg) {
    auto sub = QSharedPointer<SubItemPo>::create();
    sub->m_id = -1;
    sub->m_name = toQString(sub_msg.name());
    sub->m_unit = toQString(sub_msg.unit());
    sub->m_decimal = static_cast<quint32>(sub_msg.decimal());
    sub->m_flags = static_cast<quint32>(sub_msg.flags());
    sub->m_sortOrder = static_cast<quint32>(sub_msg.sortorder());
    sub->m_p1 = static_cast<PeakType>(sub_msg.p1());
    sub->m_p2 = static_cast<PeakType>(sub_msg.p2());
    sub->m_p3 = static_cast<PeakType>(sub_msg.p3());
    sub->m_formulaType = static_cast<FormulaType>(sub_msg.formulatype());
    sub->m_itemPtr = owner;
    return sub;
  }
  static void hydrateSubItems(const ItemPtr &item,
                              const fluor::Item &item_msg) {
    item->m_subItemPtrVect.clear();
    item->m_subItemPtrVect.reserve(item_msg.subitems_size());
    for (const auto &sub_msg : item_msg.subitems())
      item->m_subItemPtrVect.append(makeSubItem(item, sub_msg));
  }
  static PeakPtr makePeak(const ItemPtr &owner, const fluor::Peak &peak_msg) {
    auto peak = QSharedPointer<PeakPo>::create();
    peak->m_id = -1;
    peak->m_peakType = static_cast<PeakType>(peak_msg.peaktype());
    peak->m_startPos = peak_msg.startpos();
    peak->m_endPos = peak_msg.endpos();
    peak->m_number = peak_msg.number();
    peak->m_itemPtr = owner;
    return peak;
  }
  static void hydratePeaks(const ItemPtr &item, const fluor::Item &item_msg) {
    item->m_peakPtrVect.clear();
    item->m_peakPtrVect.reserve(item_msg.peaks_size());
    for (const auto &peak_msg : item_msg.peaks())
      item->m_peakPtrVect.append(makePeak(item, peak_msg));
  }
  static void hydrateSampleTypes(const ItemPtr &item,
                                 const fluor::Item &item_msg) {
    item->m_sampTypePtrVect.clear();
    item->m_sampTypePtrVect.reserve(item_msg.samptypes_size());
    for (int value : item_msg.samptypes()) {
      auto samp = QSharedPointer<SampTypePo>::create();
      samp->m_id = -1;
      samp->m_sampType = static_cast<SampType>(value);
      samp->m_itemPtr = item;
      item->m_sampTypePtrVect.append(samp);
    }
  }
  static void hydrateItem(const fluor::Item &item_msg, const ItemPtr &item) {
    item->m_id = -1;
    item->m_deviceType = static_cast<DeviceType>(item_msg.devicetype());
    item->m_name = toQString(item_msg.name());
    item->m_code = toQString(item_msg.code());
    item->m_batchNumber = toQString(item_msg.batchnumber());
    item->m_serialNumber = static_cast<quint32>(item_msg.serialnumber());
    item->m_expiration = fromDateNumber(item_msg.expiration());
    item->m_isRemoveBase = item_msg.isremovebase();
    item->m_incubationTime = item_msg.incubationtime();
    item->m_peakAlgor = static_cast<PeakAlgor>(item_msg.peakalgor());
    item->m_isToTop = item_msg.istotop();
    item->m_topThreshold = item_msg.topthreshold();
    item->m_topPeakType = static_cast<PeakType>(item_msg.toppeaktype());
    item->m_isToBottom = item_msg.istobottom();
    item->m_bottomThreshold = item_msg.bottomthreshold();
    item->m_bottomPeakType = static_cast<PeakType>(item_msg.bottompeaktype());
    item->m_collectingPoints = item_msg.collectingpoints();
    hydrateSampleTypes(item, item_msg);
    hydratePeaks(item, item_msg);
    hydrateSubItems(item, item_msg);
  }

  static bool buildPackage(const ItemPtr &item,
                           const QVector<FittingPtr> &fittings,
                           fluor::ItemPackage &package) {
    package.Clear();
    fillItemMessage(item, package.mutable_item());
    QVector<FittingPtr> usedFittings;
    QVector<RangeProfilePtr> usedRanges;
    for (const auto &binding : item->m_bindingPtrVect) {
      if (!binding) return false;
      const int sourceFit = profileIndex(fittings, binding->m_fittingPtr);
      if (sourceFit < 0) return false;
      const auto &fit = fittings.at(sourceFit);
      int fitIndex = profileIndex(usedFittings, fit);
      if (fitIndex < 0) {
        fitIndex = usedFittings.size();
        usedFittings.append(fit);
        auto model = fit->toCalibModel();
        if (!model || !model->toProto(*package.add_fittings())) return false;
      }

      const auto profile = binding->m_rangeProfilePtr;
      int rangeIndex = -1;
      for (int i = 0; i < usedRanges.size(); ++i) {
        if (usedRanges.at(i) == profile ||
            (usedRanges.at(i) && profile && usedRanges.at(i)->m_id > 0 &&
             usedRanges.at(i)->m_id == profile->m_id)) {
          rangeIndex = i;
          break;
        }
      }
      if (rangeIndex < 0) {
        rangeIndex = usedRanges.size();
        usedRanges.append(profile);
        fillRanges(profile->m_rangePtrVect, package.add_rangeprofiles());
      }

      auto *payload = package.add_bindings();
      payload->set_subitemindex(static_cast<uint32_t>(
          subItemIndex(item, binding->m_subItemPtr)));
      payload->set_samptypeindex(static_cast<uint32_t>(
          sampTypeIndex(item, binding->m_sampTypePtr)));
      payload->set_fittingindex(static_cast<uint32_t>(fitIndex));
      payload->set_rangeprofileindex(static_cast<uint32_t>(rangeIndex));
    }
    return true;
  }

  struct DecodedPackage {
    ItemPtr item;
    QVector<FittingPtr> fittings;
  };
  static DecodedPackage makeItemFromPackage(const fluor::ItemPackage &package) {
    if (!package.has_item()) {
#ifdef QT_CORE_LIB
      qWarning() << "ItemPackage missing item payload";
#endif
      return {}; // 返回空，调用方会覆盖
    }
    DecodedPackage decoded;
    decoded.item = QSharedPointer<ItemPo>::create();
    hydrateItem(package.item(), decoded.item);
    decoded.fittings = hydrateFittings(package, decoded.item);
    decoded.item->m_fittingPtrVect = decoded.fittings;
    if (decoded.fittings.size() != package.fittings_size() ||
        !hydrateRangeProfiles(package, decoded.item) ||
        !hydrateBindings(package, decoded.item, decoded.fittings))
      return {};
    return decoded;
  }
#endif // QT_CORE_LIB
};

#ifdef QT_CORE_LIB
inline QString QxOrmAdapter::validationError(const ItemPtr &item,
                                              const QVector<FittingPtr> &profiles) {
  const auto msg = [](const char *source) {
    return QCoreApplication::translate("QxOrmAdapter", source);
  };
  if (!item || item->m_subItemPtrVect.isEmpty() || item->m_sampTypePtrVect.isEmpty())
    return msg("缺少检测项目或样本类型。");
  const auto integrity = ItemValidator::check(item);
  if (!integrity.isEmpty()) return integrity;
  if (item->m_subItemPtrVect.size() > 5 || item->m_sampTypePtrVect.size() > 6)
    return msg("项目或样本类型超过协议上限。");
  if (item->m_bindingPtrVect.size() > 30 || profiles.size() > 30 ||
      item->m_rangeProfilePtrVect.size() > 30)
    return msg("拟合配置超过协议容量。");

  QSet<QString> names;
  for (const auto &profile : item->m_rangeProfilePtrVect) {
    if (!profile || profile->m_name.trimmed().isEmpty())
      return msg("参考范围配置名称不能为空。");
    if (names.contains(profile->m_name.trimmed()))
      return msg("参考范围配置名称不能重复。");
    names.insert(profile->m_name.trimmed());
    if (profile->m_rangePtrVect.size() > 6 ||
        !normal_range::isValid(profile->m_rangePtrVect))
      return msg("每个参考范围配置必须且只能有一个正常范围，最多六个区间。");
    for (const auto &range : profile->m_rangePtrVect)
      if (!range || !std::isfinite(range->m_minValue) ||
          !std::isfinite(range->m_maxValue) ||
          range->m_minValue >= range->m_maxValue)
        return msg("参考范围的最小值必须小于最大值。");
      else if (range->m_label.toUtf8().size() > 10)
        return msg("参考范围标签超过协议长度限制。");
  }

  QSet<int> seen;
  for (const auto &binding : item->m_bindingPtrVect) {
    if (!binding) return msg("存在无效绑定记录。");
    const int sub = subItemIndex(item, binding->m_subItemPtr);
    const int sample = sampTypeIndex(item, binding->m_sampTypePtr);
    const int fit = profileIndex(profiles, binding->m_fittingPtr);
    if (sub < 0 || sample < 0) return msg("绑定的项目或样本类型已被删除。");
    if (fit < 0) return msg("绑定的拟合曲线不存在。");
    bool ownsRange = false;
    for (const auto &profile : item->m_rangeProfilePtrVect)
      if (profile && binding->m_rangeProfilePtr &&
          (profile == binding->m_rangeProfilePtr ||
           (profile->m_id > 0 && profile->m_id == binding->m_rangeProfilePtr->m_id)))
        ownsRange = true;
    if (!ownsRange) return msg("绑定的参考范围配置不存在。");
    const int key = sub * item->m_sampTypePtrVect.size() + sample;
    if (seen.contains(key)) return msg("同一项目和样本类型存在重复绑定。");
    seen.insert(key);
    if (!profiles.at(fit)->toCalibModel())
      return msg("有组合引用尚未成功拟合的曲线。");
  }
  for (int sub = 0; sub < item->m_subItemPtrVect.size(); ++sub)
    for (int sample = 0; sample < item->m_sampTypePtrVect.size(); ++sample)
      if (!seen.contains(sub * item->m_sampTypePtrVect.size() + sample))
        return msg("检测项目 %1 / 样本类型 %2 尚未配置拟合与参考范围绑定。")
            .arg(item->m_subItemPtrVect.at(sub)->m_name)
            .arg(static_cast<int>(item->m_sampTypePtrVect.at(sample)->m_sampType));
  return {};
}
#endif

// ---- QxOrmAdapter implementation (Qt only) ----
#ifdef QT_CORE_LIB
inline bool
QxOrmAdapter::itemWithFittingsToProto(const ItemPtr &item,
                                      const QVector<FittingPtr> &fittings,
                                      ProtoMessage &proto) {
#if !defined(PB_PROTO_HEADER_VERSION)
  if (item.isNull()) return false;
  if (!validationError(item, fittings).isEmpty()) return false;
  return buildPackage(item, fittings, proto);
#else
  // MCU 不需要 QxOrmAdapter，一般不会编译到 MCU；保底 false。
  (void)item;
  (void)fittings;
  (void)proto;
  return false;
#endif
}

inline bool QxOrmAdapter::fromProto(const ProtoMessage &proto, ItemPtr &item,
                                    QVector<FittingPtr> &fittings) {
#if !defined(PB_PROTO_HEADER_VERSION)
  const auto decoded = makeItemFromPackage(proto);
  if (decoded.item.isNull() ||
      !validationError(decoded.item, decoded.fittings).isEmpty())
    return false;
  item = decoded.item;
  fittings = decoded.fittings;
  return true;
#else
  (void)proto;
  (void)item;
  (void)fittings;
  return false;
#endif
}
#endif // QT_CORE_LIB

} // namespace item_io

#pragma once

#ifdef QT_CORE_LIB
#include <QDate>
#include <QDebug>
#include <QSharedPointer>
#include <QString>
#include <QVector>
#include <algorithm>
#include <array>
#include <string>

#include "../po/FittPointPo.h"
#include "../po/FittingPo.h"
#include "../po/ItemPo.h"
#include "../po/NormalRange.h"
#include "../po/PeakPo.h"
#include "../po/RangePo.h"
#include "../po/SampTypePo.h"
// Model meta
#include "../calibfit/iface/FittingEnumDef.hpp"
#include "../calibfit/iface/ICalibModel.hpp"
#include "../calibfit/iface/ModelAdapters.hpp"
#endif

namespace item_io {

class QxOrmAdapter {
public:
#ifdef QT_CORE_LIB
  using ItemPtr = ::ItemPtr;       // from your Po headers
  using FittingPtr = ::FittingPtr; // from your Po headers
  using PeakPtrVect = decltype(ItemPtr()->m_peakPtrVect);
  using RangePtrVect =
      decltype(ItemPtr()->m_subItemPtrVect.at(0)->m_rangePtrVect);
  using FittPointPtrVect = decltype(FittingPtr()->m_fittingPointVect);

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
  static void fillRanges(const RangePtrVect &ranges, fluor::SubItem *sub_msg) {
    for (const auto &rangePtr : ranges) {
      if (rangePtr.isNull())
        continue;
      auto *range_msg = sub_msg->add_ranges();
      range_msg->set_minvalue(static_cast<float>(rangePtr->m_minValue));
      range_msg->set_maxvalue(static_cast<float>(rangePtr->m_maxValue));
      range_msg->set_label(toStdString(rangePtr->m_label));
      range_msg->set_isnormal(rangePtr->m_isNormal);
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

      sub_msg->set_p1(static_cast<int32_t>(subPtr->m_p1));
      sub_msg->set_p2(static_cast<int32_t>(subPtr->m_p2));
      sub_msg->set_p3(static_cast<int32_t>(subPtr->m_p3));
      sub_msg->set_formulatype(static_cast<int32_t>(subPtr->m_formulaType));

      fillRanges(subPtr->m_rangePtrVect, sub_msg);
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

  // ----- points -----
  static void fillPoints(const FittPointPtrVect &points,
                         fluor::Fitting *payload) {
    for (const auto &pt : points) {
      if (pt.isNull())
        continue;
      auto *point = payload->add_points();
      point->set_solubility(static_cast<float>(pt->m_solubility));
      point->set_reactivity(static_cast<float>(pt->m_reactivity));
    }
  }

  static QVector<FittingPtr> hydrateFittings(const fluor::ItemPackage &package,
                                             const ItemPtr &item) {
    QVector<FittingPtr> list;
    list.reserve(package.fittings_size());
    for (const auto &payload : package.fittings()) {
      auto fit = QSharedPointer<FittingPo>::create();
      fit->m_id = -1;
      fit->m_calibMethod = static_cast<calibfit::FittingAlgo>(payload.method());

      bool hydrated = false;
      calibfit::PcModelAdapter adapter;
      if (adapter.createFromProto(payload)) {
        hydrated = fit->fromCalibModel(adapter);
      }
      if (!hydrated) {
#ifdef QT_CORE_LIB
        qWarning() << "hydrateFittings: unable to rebuild model for algo"
                   << int(fit->m_calibMethod);
#endif
        fit->m_lineMin = payload.linemin();
        fit->m_lineMax = payload.linemax();
        fit->m_calibPara.clear();
      }

      const int subIdx = payload.sub_item_index();
      if (subIdx >= 0 && subIdx < item->m_subItemPtrVect.size())
        fit->m_subItemPtr = item->m_subItemPtrVect.at(subIdx);

      const int sampIdx = payload.samp_type_index();
      const auto &sampTypes = item->m_sampTypePtrVect;
      if (sampIdx >= 0 && sampIdx < sampTypes.size())
        fit->m_sampTypePtr = sampTypes.at(sampIdx);
      fit->m_fittingPointVect.clear();
      fit->m_fittingPointVect.reserve(payload.points_size());
      for (const auto &point_msg : payload.points()) {
        auto point = QSharedPointer<FittPointPo>::create();
        point->m_id = -1;
        point->m_solubility = point_msg.solubility();
        point->m_reactivity = point_msg.reactivity();
        point->m_fittingPtr = fit;
        fit->m_fittingPointVect.append(point);
      }
      list.append(fit);
    }
    return list;
  }

  static void hydrateRanges(const fluor::SubItem &sub_msg,
                            const SubItemPtr &sub) {
    sub->m_rangePtrVect.clear();
    sub->m_rangePtrVect.reserve(sub_msg.ranges_size());
    for (const auto &range_msg : sub_msg.ranges()) {
      auto range = QSharedPointer<RangePo>::create();
      range->m_id = -1;
      range->m_minValue = range_msg.minvalue();
      range->m_maxValue = range_msg.maxvalue();
      range->m_label = toQString(range_msg.label());
      range->m_isNormal = range_msg.isnormal();
      range->m_subItemPtr = sub;
      sub->m_rangePtrVect.append(range);
    }
  }
  static SubItemPtr makeSubItem(const ItemPtr &owner,
                                const fluor::SubItem &sub_msg) {
    auto sub = QSharedPointer<SubItemPo>::create();
    sub->m_id = -1;
    sub->m_name = toQString(sub_msg.name());
    sub->m_unit = toQString(sub_msg.unit());
    sub->m_decimal = static_cast<quint32>(sub_msg.decimal());
    sub->m_flags = static_cast<quint32>(sub_msg.flags());
    sub->m_p1 = static_cast<PeakType>(sub_msg.p1());
    sub->m_p2 = static_cast<PeakType>(sub_msg.p2());
    sub->m_p3 = static_cast<PeakType>(sub_msg.p3());
    sub->m_formulaType = static_cast<FormulaType>(sub_msg.formulatype());
    sub->m_itemPtr = owner;
    hydrateRanges(sub_msg, sub);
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

  static void appendFittings(const ItemPtr &item,
                             const QVector<FittingPtr> &fittings,
                             fluor::ItemPackage *package) {
    for (const auto &fitPtr : fittings) {
      if (fitPtr.isNull())
        continue;
      auto *payload = package->add_fittings();
      const bool expectModel = !fitPtr->m_calibPara.isEmpty();
      bool protoOk = false;
      if (expectModel) {
        if (auto model = fitPtr->toCalibModel()) {
          protoOk = model->toProto(*payload);
        }
      }
      if (!protoOk) {
        payload->Clear();
        payload->set_method(static_cast<int32_t>(fitPtr->m_calibMethod));
        payload->set_linemin(fitPtr->m_lineMin);
        payload->set_linemax(fitPtr->m_lineMax);
      }
      payload->set_method(static_cast<int32_t>(fitPtr->m_calibMethod));
      payload->set_linemin(fitPtr->m_lineMin);
      payload->set_linemax(fitPtr->m_lineMax);
      const int subIndex = subItemIndex(item, fitPtr->m_subItemPtr);
      payload->set_sub_item_index(subIndex);
      const int sampIndex = sampTypeIndex(item, fitPtr->m_sampTypePtr);
      payload->set_samp_type_index(sampIndex);
      fillPoints(fitPtr->m_fittingPointVect, payload);
      if (!protoOk && expectModel) {
#ifdef QT_CORE_LIB
        qWarning() << "appendFittings: model->toProto failed for algo"
                   << int(fitPtr->m_calibMethod);
#endif
      }
    }
  }

  static fluor::ItemPackage buildPackage(const ItemPtr &item,
                                         const QVector<FittingPtr> &fittings) {
    fluor::ItemPackage package;
    fillItemMessage(item, package.mutable_item());
    appendFittings(item, fittings, &package);
    return package;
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
    return decoded;
  }
#endif // QT_CORE_LIB
};

// ---- QxOrmAdapter implementation (Qt only) ----
#ifdef QT_CORE_LIB
inline bool
QxOrmAdapter::itemWithFittingsToProto(const ItemPtr &item,
                                      const QVector<FittingPtr> &fittings,
                                      ProtoMessage &proto) {
#if !defined(PB_PROTO_HEADER_VERSION)
  if (item.isNull() || item->m_subItemPtrVect.isEmpty()) return false;
  for (const auto &sub : item->m_subItemPtrVect)
    if (sub.isNull() || !normal_range::isValid(sub->m_rangePtrVect))
      return false;
  proto = buildPackage(item, fittings); // PC: fluor::ItemPackage
  return true;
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
  if (decoded.item.isNull())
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

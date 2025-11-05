#include "DefaultBackend.hpp"

#include <algorithm>
#include <array>
#include <limits>

namespace item_io {

#ifdef QT_CORE_LIB

namespace {

struct DecodedPackage {
  ItemPtr item;
  QVector<FittingPtr> fittings;
};

template <typename Msg>
bool serializeParamsFrom(const Msg &msg, calibfit::FittingAlgo algo,
                         calibfit::ModelHolder &holder) {
  if (!holder.set_algo_type(algo))
    return false;
  const auto need = static_cast<size_t>(msg.ByteSizeLong());
  if (need > calibfit::Limits::max_proto_bytes)
    return false;
  std::array<uint8_t, calibfit::Limits::max_proto_bytes> buffer{};
  if (!msg.SerializeToArray(buffer.data(), static_cast<int>(need)))
    return false;
  return holder.deserialize(buffer.data(), need);
}

struct ParamDispatch {
  calibfit::FittingAlgo algo;
  fluor::Fitting::ParamsCase paramsCase;
  bool (*store)(fluor::Fitting &, const uint8_t *, int);
  bool (*load)(const fluor::Fitting &, calibfit::ModelHolder &);
};

#define FITTING_PARAM_TABLE(X)                                                 \
  X(Linear, kLiner, mutable_liner, liner)                                      \
  X(Log, kLog, mutable_log, log)                                               \
  X(Exp, kExp, mutable_exp, exp)                                               \
  X(Power, kPower, mutable_power, power)                                       \
  X(Hill, kHill, mutable_hill, hill)                                           \
  X(Logist3P, kLogist3P, mutable_logist3p, logist3p)                           \
  X(Logist4P, kLogist4P, mutable_logist4p, logist4p)                           \
  X(Logist5P, kLogist5P, mutable_logist5p, logist5p)                           \
  X(Exp5P, kExp5P, mutable_exp5p, exp5p)                                       \
  X(MMF, kMmf, mutable_mmf, mmf)                                               \
  X(Poly, kPoly, mutable_poly, poly)                                           \
  X(MultiLine, kMultiline, mutable_multiline, multiline)                       \
  X(SplineCubic, kSpline, mutable_spline, spline)

constexpr ParamDispatch kParamDispatch[] = {
#define MAKE_DISPATCH(ALGO, CASE, MUT, GET)                                    \
  {                                                                            \
      calibfit::FittingAlgo::ALGO,                                             \
      fluor::Fitting::ParamsCase::CASE,                                        \
      +[](fluor::Fitting &payload, const uint8_t *data, int len) -> bool {     \
        auto *msg = payload.MUT();                                             \
        return msg && msg->ParseFromArray(data, len);                          \
      },                                                                       \
      +[](const fluor::Fitting &payload,                                       \
           calibfit::ModelHolder &holder) -> bool {                            \
        return serializeParamsFrom(payload.GET(),                              \
                                    calibfit::FittingAlgo::ALGO, holder);      \
      }}                                                                       \
  ,
    FITTING_PARAM_TABLE(MAKE_DISPATCH)
#undef MAKE_DISPATCH
};
#undef FITTING_PARAM_TABLE

const ParamDispatch *findByAlgo(calibfit::FittingAlgo algo) {
  auto it =
      std::find_if(std::begin(kParamDispatch), std::end(kParamDispatch),
                   [algo](const ParamDispatch &entry) { return entry.algo == algo; });
  return it == std::end(kParamDispatch) ? nullptr : &(*it);
}

const ParamDispatch *findByCase(fluor::Fitting::ParamsCase paramsCase) {
  auto it =
      std::find_if(std::begin(kParamDispatch), std::end(kParamDispatch),
                   [paramsCase](const ParamDispatch &entry) {
                     return entry.paramsCase == paramsCase;
                   });
  return it == std::end(kParamDispatch) ? nullptr : &(*it);
}

bool storeModelToProto(const calibfit::ModelHolder &holder,
                       fluor::Fitting &payload) {
  const auto *dispatch = findByAlgo(holder.algo());
  if (!dispatch)
    return false;

  std::array<uint8_t, calibfit::Limits::max_proto_bytes> buffer{};
  const size_t written = holder.serialize(buffer.data(), buffer.size());
  if (written == 0 || written > buffer.size())
    return false;
  if (written > static_cast<size_t>(std::numeric_limits<int>::max()))
    return false;

  payload.clear_params();
  return dispatch->store(payload, buffer.data(), static_cast<int>(written));
}

bool loadModelFromProto(const fluor::Fitting &payload,
                        calibfit::ModelHolder &holder) {
  const auto *dispatch = findByCase(payload.params_case());
  if (!dispatch)
    return false;
  return dispatch->load(payload, holder);
}

int toDateNumber(const QDate &date) {
  if (!date.isValid())
    return 0;
  return date.year() * 10000 + date.month() * 100 + date.day();
}

QDate fromDateNumber(int value) {
  if (value <= 0)
    return {};
  const int year = value / 10000;
  const int month = (value / 100) % 100;
  const int day = value % 100;
  QDate date(year, month, day);
  return date.isValid() ? date : QDate();
}

std::string toStdString(const QString &text) {
  QByteArray utf8 = text.toUtf8();
  return std::string(utf8.constData(), static_cast<size_t>(utf8.size()));
}

QString toQString(const std::string &text) {
  return QString::fromUtf8(text.data(), static_cast<int>(text.size()));
}

void fillRanges(const RangePtrVect &ranges, fluor::SubItem *sub_msg) {
  for (const auto &rangePtr : ranges) {
    if (rangePtr.isNull())
      continue;
    auto *range_msg = sub_msg->add_ranges();
    range_msg->set_minvalue(static_cast<float>(rangePtr->m_minValue));
    range_msg->set_maxvalue(static_cast<float>(rangePtr->m_maxValue));
    range_msg->set_label(toStdString(rangePtr->m_label));
  }
}

void fillSubItems(const ItemPtr &item, fluor::Item *item_msg) {
  for (const auto &subPtr : item->m_subItemPtrVect) {
    if (subPtr.isNull())
      continue;
    auto *sub_msg = item_msg->add_subitems();
    sub_msg->set_name(toStdString(subPtr->m_name));
    sub_msg->set_unit(toStdString(subPtr->m_unit));
    sub_msg->set_decimal(static_cast<int32_t>(subPtr->m_decimal));
    sub_msg->set_calctype(static_cast<int32_t>(subPtr->m_calcType));
    sub_msg->set_linemin(static_cast<float>(subPtr->m_lineMin));
    sub_msg->set_linemax(static_cast<float>(subPtr->m_lineMax));
    fillRanges(subPtr->m_rangePtrVect, sub_msg);
  }
}

void fillPeaks(const PeakPtrVect &peaks, fluor::Item *item_msg) {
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

void fillSampleTypes(const ItemPtr &item, fluor::Item *item_msg) {
  const auto &sampVect = item->sampTypePtrs();
  for (const auto &sampPtr : sampVect) {
    if (sampPtr.isNull())
      continue;
    item_msg->add_samptypes(static_cast<int32_t>(sampPtr->m_sampType));
  }
}

void fillItemMessage(const ItemPtr &item, fluor::Item *item_msg) {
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

void fillPoints(const FittPointPtrVect &points, fluor::Fitting *payload) {
  for (const auto &pt : points) {
    if (pt.isNull())
      continue;
    auto *point = payload->add_points();
    point->set_solubility(static_cast<float>(pt->m_solubility));
    point->set_reactivity(static_cast<float>(pt->m_reactivity));
  }
}

int subItemIndex(const ItemPtr &item, const SubItemPtr &subItem) {
  if (subItem.isNull())
    return -1;
  ItemPtr owner = item;
  if (owner.isNull())
    owner = subItem->m_itemPtr;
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

int sampTypeIndex(const ItemPtr &item, const SampTypePtr &sampType) {
  if (sampType.isNull())
    return -1;
  ItemPtr owner = item;
  if (owner.isNull())
    owner = sampType->m_itemPtr;
  if (owner.isNull())
    return -1;

  const auto &types = owner->sampTypePtrs();
  for (int idx = 0; idx < types.size(); ++idx) {
    const auto &ptr = types.at(idx);
    if (ptr == sampType)
      return idx;
    if (!ptr.isNull() && ptr->m_id != 0 && ptr->m_id == sampType->m_id)
      return idx;
  }
  return -1;
}

void appendFittings(const ItemPtr &item, const QVector<FittingPtr> &fittings,
                    fluor::ItemPackage *package) {
  for (const auto &fitPtr : fittings) {
    if (fitPtr.isNull())
      continue;
    auto *payload = package->add_fittings();
    payload->set_methon(static_cast<int32_t>(fitPtr->m_calibMethon));

    const int subIndex = subItemIndex(item, fitPtr->m_subItemPtr);
    payload->set_sub_item_index(subIndex);

    const int sampIndex = sampTypeIndex(item, fitPtr->m_sampTypePtr);
    payload->set_samp_type_index(sampIndex);

    fillPoints(fitPtr->m_fittingPointVect, payload);

    calibfit::ModelHolder holder;
    if (!fitPtr->loadModelHolder(holder)) {
      LOG_WARN << "appendFittings: unable to load holder for algo"
               << static_cast<int>(fitPtr->m_calibMethon);
      payload->set_methon(static_cast<int32_t>(fitPtr->m_calibMethon));
      continue;
    }
    if (!storeModelToProto(holder, *payload)) {
      LOG_WARN << "appendFittings: storeModelToProto failed for algo"
               << static_cast<int>(holder.algo());
      payload->clear_params();
    }
    payload->set_methon(static_cast<int32_t>(holder.algo()));
  }
}

void hydrateRanges(const fluor::SubItem &sub_msg, const SubItemPtr &sub) {
  sub->m_rangePtrVect.clear();
  sub->m_rangePtrVect.reserve(sub_msg.ranges_size());
  for (const auto &range_msg : sub_msg.ranges()) {
    auto range = QSharedPointer<RangePo>::create();
    range->m_id = -1;
    range->m_minValue = range_msg.minvalue();
    range->m_maxValue = range_msg.maxvalue();
    range->m_label = toQString(range_msg.label());
    range->m_subItemPtr = sub;
    sub->m_rangePtrVect.append(range);
  }
}

SubItemPtr makeSubItem(const ItemPtr &owner, const fluor::SubItem &sub_msg) {
  auto sub = QSharedPointer<SubItemPo>::create();
  sub->m_id = -1;
  sub->m_name = toQString(sub_msg.name());
  sub->m_unit = toQString(sub_msg.unit());
  sub->m_decimal = static_cast<quint32>(sub_msg.decimal());
  sub->m_calcType = static_cast<CalculateType>(sub_msg.calctype());
  sub->m_lineMin = sub_msg.linemin();
  sub->m_lineMax = sub_msg.linemax();
  sub->m_itemPtr = owner;
  hydrateRanges(sub_msg, sub);
  return sub;
}

void hydrateSubItems(const ItemPtr &item, const fluor::Item &item_msg) {
  item->m_subItemPtrVect.clear();
  item->m_subItemPtrVect.reserve(item_msg.subitems_size());
  for (const auto &sub_msg : item_msg.subitems()) {
    item->m_subItemPtrVect.append(makeSubItem(item, sub_msg));
  }
}

PeakPtr makePeak(const ItemPtr &owner, const fluor::Peak &peak_msg) {
  auto peak = QSharedPointer<PeakPo>::create();
  peak->m_id = -1;
  peak->m_peakType = static_cast<PeakType>(peak_msg.peaktype());
  peak->m_startPos = peak_msg.startpos();
  peak->m_endPos = peak_msg.endpos();
  peak->m_number = peak_msg.number();
  peak->m_itemPtr = owner;
  return peak;
}

void hydratePeaks(const ItemPtr &item, const fluor::Item &item_msg) {
  item->m_peakPtrVect.clear();
  item->m_peakPtrVect.reserve(item_msg.peaks_size());
  for (const auto &peak_msg : item_msg.peaks()) {
    item->m_peakPtrVect.append(makePeak(item, peak_msg));
  }
}

void hydrateSampleTypes(const ItemPtr &item, const fluor::Item &item_msg) {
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

void hydrateItem(const fluor::Item &item_msg, const ItemPtr &item) {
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

QVector<FittingPtr> hydrateFittings(const fluor::ItemPackage &package,
                                    const ItemPtr &item) {
  QVector<FittingPtr> list;
  list.reserve(package.fittings_size());

  for (const auto &payload : package.fittings()) {
    auto fit = QSharedPointer<FittingPo>::create();
    fit->m_id = -1;
    fit->m_calibMethon = static_cast<calibfit::FittingAlgo>(payload.methon());

    calibfit::ModelHolder holder;
    if (loadModelFromProto(payload, holder)) {
      if (!fit->saveModelHolder(holder)) {
        LOG_WARN << "hydrateFittings: saveModelHolder failed for algo"
                 << static_cast<int>(holder.algo());
      } else {
        fit->m_calibMethon = holder.algo();
      }
    } else {
      LOG_WARN << "hydrateFittings: loadModelFromProto failed for algo"
               << static_cast<int>(fit->m_calibMethon);
    }

    const int subIdx = payload.sub_item_index();
    if (subIdx >= 0 && subIdx < item->m_subItemPtrVect.size())
      fit->m_subItemPtr = item->m_subItemPtrVect.at(subIdx);

    const int sampIdx = payload.samp_type_index();
    const auto &sampTypes = item->sampTypePtrs();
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

fluor::ItemPackage buildPackage(const ItemPtr &item,
                                const QVector<FittingPtr> &fittings) {
  fluor::ItemPackage package;
  fillItemMessage(item, package.mutable_item());
  appendFittings(item, fittings, &package);
  return package;
}

DecodedPackage makeItemFromPackage(const fluor::ItemPackage &package) {
  if (!package.has_item()) {
    ITEM_CODEC_THROW("ItemPackage missing item payload");
  }
  DecodedPackage decoded;
  decoded.item = QSharedPointer<ItemPo>::create();
  hydrateItem(package.item(), decoded.item);
  decoded.fittings = hydrateFittings(package, decoded.item);
  return decoded;
}

} // namespace

bool DefaultBackend::itemToProto(const ItemPtr &item, ProtoMessage &proto) {
  proto = buildPackage(item, {});
  return true;
}

bool DefaultBackend::attachFittings(const ItemPtr &item, ProtoMessage &proto,
                                    const QVector<FittingPtr> &fittings) {
  proto.clear_fittings();
  appendFittings(item, fittings, &proto);
  return true;
}

bool DefaultBackend::protoToItem(const ProtoMessage &proto, ItemPtr &item,
                                 QVector<FittingPtr> &fittings) {
  const DecodedPackage decoded = makeItemFromPackage(proto);
  item = decoded.item;
  fittings = decoded.fittings;
  return true;
}
}
#endif // QT_CORE_LIB

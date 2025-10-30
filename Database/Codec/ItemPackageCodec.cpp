#include "ItemPackageCodec.h"

#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

#include <zlib.h>

extern "C" {
#include "base45.h"
}

#ifdef QT_CORE_LIB
#include <QByteArray>
#include <QDate>
#include <QSharedPointer>
#include <QString>
#include <QVector>

#include "../Po/FittPointPo.h"
#include "../Po/FittingPo.h"
#include "../Po/ItemPo.h"
#include "../Po/PeakPo.h"
#include "../Po/RangePo.h"
#include "../Po/SampTypePo.h"
#include "../Po/SubItemPo.h"
#include "Middle/Service/DataSrv.h"
#endif // QT_CORE_LIB

namespace item_io {
namespace {

using ProtoMessage = ItemPackageCodec::ProtoMessage;
using Buffer = ItemPackageCodec::Buffer;
using ConstBuffer = ItemPackageCodec::ConstBuffer;

#ifdef QT_CORE_LIB
struct DecodedPackage {
  ItemPtr item;
  QVector<FittingPtr> fittings;
};
#endif

bool copyToBuffer(ItemPackageCodec::ConstBuffer src,
                  ItemPackageCodec::Buffer &dest) {
  dest.size = src.size;
  if (src.size == 0)
    return true;
  if (!dest.data || dest.capacity < src.size)
    return false;
  if (dest.data != src.data) {
    std::memmove(dest.data, src.data, src.size);
  }
  return true;
}

class DefaultBackend : public ItemPackageCodec::Backend {
public:
  bool serializeProto(const ProtoMessage &proto,
                      ItemPackageCodec::Buffer &out) override {
    std::string tmp;
    if (!proto.SerializeToString(&tmp)) {
      out.size = 0;
      return false;
    }
    out.size = tmp.size();
    if (tmp.empty())
      return true;
    if (!out.data || out.capacity < out.size)
      return false;
    std::memcpy(out.data, tmp.data(), out.size);
    return true;
  }

  bool deserializeProto(ItemPackageCodec::ConstBuffer in,
                        ProtoMessage &proto) override {
    if (!in.data && in.size != 0)
      return false;
    return proto.ParseFromArray(in.data, static_cast<int>(in.size));
  }

  bool compress(ItemPackageCodec::ConstBuffer in,
                ItemPackageCodec::Buffer &out) override {
    uLong sourceLen = static_cast<uLong>(in.size);
    uLongf bound = compressBound(sourceLen);
    std::string compressed(bound, '\0');
    uLongf destLen = bound;
    int zres = compress2(reinterpret_cast<Bytef *>(&compressed[0]), &destLen,
                         reinterpret_cast<const Bytef *>(in.data), sourceLen,
                         Z_BEST_COMPRESSION);
    if (zres != Z_OK) {
      out.size = 0;
      return false;
    }
    compressed.resize(static_cast<size_t>(destLen));
    out.size = compressed.size();
    if (compressed.empty())
      return true;
    if (!out.data || out.capacity < out.size)
      return false;
    std::memcpy(out.data, compressed.data(), out.size);
    return true;
  }

  bool decompress(ItemPackageCodec::ConstBuffer in,
                  ItemPackageCodec::Buffer &out) override {
    if (!in.data && in.size != 0) {
      out.size = 0;
      return false;
    }
    uLongf destLen =
        std::max<uLongf>(static_cast<uLongf>(in.size) * 3u, uLongf(64u));
    std::string decompressed(destLen, '\0');
    const Bytef *src = reinterpret_cast<const Bytef *>(in.data);
    while (true) {
      uLongf len = destLen;
      int res = uncompress(reinterpret_cast<Bytef *>(&decompressed[0]), &len,
                           src, static_cast<uLong>(in.size));
      if (res == Z_OK) {
        decompressed.resize(static_cast<size_t>(len));
        out.size = decompressed.size();
        if (decompressed.empty())
          return true;
        if (!out.data || out.capacity < out.size)
          return false;
        std::memcpy(out.data, decompressed.data(), out.size);
        return true;
      }
      if (res != Z_BUF_ERROR) {
        out.size = 0;
        return false;
      }
      destLen *= 2;
      decompressed.resize(static_cast<size_t>(destLen));
    }
  }

  bool encode(ItemPackageCodec::ConstBuffer in,
              ItemPackageCodec::Buffer &out) override {
    size_t maxLen = in.size * 3 + 1;
    if (maxLen < 4)
      maxLen = 4;
    std::string encoded(maxLen, '\0');
    size_t outLen = maxLen;
    int res = base45_encode(encoded.data(), &outLen,
                            reinterpret_cast<const unsigned char *>(in.data),
                            in.size);
    if (res != 0) {
      out.size = 0;
      return false;
    }
    encoded.resize(outLen);
    out.size = encoded.size();
    if (encoded.empty())
      return true;
    if (!out.data || out.capacity < out.size)
      return false;
    std::memcpy(out.data, encoded.data(), out.size);
    return true;
  }

  bool decode(ItemPackageCodec::ConstBuffer in,
              ItemPackageCodec::Buffer &out) override {
    size_t maxLen = in.size;
    std::string decoded(maxLen, '\0');
    size_t outLen = maxLen;
    int res =
        base45_decode(reinterpret_cast<unsigned char *>(&decoded[0]), &outLen,
                      reinterpret_cast<const char *>(in.data), in.size);
    if (res != 0) {
      out.size = 0;
      return false;
    }
    decoded.resize(outLen);
    out.size = decoded.size();
    if (decoded.empty())
      return true;
    if (!out.data || out.capacity < out.size)
      return false;
    std::memcpy(out.data, decoded.data(), out.size);
    return true;
  }

#ifdef QT_CORE_LIB
  bool itemToProto(const ItemPtr &item, ProtoMessage &proto) override;
  bool attachFittings(ProtoMessage &proto,
                      const QVector<FittingPtr> &fittings) override;
  bool protoToItem(const ProtoMessage &proto, ItemPtr &item) override;
#endif // QT_CORE_LIB
};

DefaultBackend g_defaultBackend;
ItemPackageCodec::Backend *g_backend = &g_defaultBackend;

#ifdef QT_CORE_LIB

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
    range_msg->set_id(static_cast<int32_t>(rangePtr->m_id));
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
    sub_msg->set_id(static_cast<int32_t>(subPtr->m_id));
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
    peak_msg->set_id(static_cast<int32_t>(peakPtr->m_id));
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
  item_msg->set_id(static_cast<int32_t>(item->m_id));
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

void fillPoints(const FittPointPtrVect &points,
                fluor::FittingPayload *payload) {
  for (const auto &pt : points) {
    if (pt.isNull())
      continue;
    auto *point = payload->add_points();
    point->set_solubility(static_cast<float>(pt->m_solubility));
    point->set_reactivity(static_cast<float>(pt->m_reactivity));
  }
}

void appendFittings(const QVector<FittingPtr> &fittings,
                    fluor::ItemPackage *package) {
  for (const auto &fitPtr : fittings) {
    if (fitPtr.isNull())
      continue;
    auto *payload = package->add_fittings();
    payload->set_id(static_cast<uint64_t>(fitPtr->m_id));
    payload->set_methon(static_cast<int32_t>(fitPtr->m_calibMethon));

    if (!fitPtr->m_subItemPtr.isNull() && fitPtr->m_subItemPtr->m_id > 0) {
      payload->set_sub_item_id(
          static_cast<uint64_t>(fitPtr->m_subItemPtr->m_id));
    }

    if (!fitPtr->m_calibPara.isEmpty()) {
      payload->set_calib_para(fitPtr->m_calibPara.constData(),
                              fitPtr->m_calibPara.size());
    }

    if (!fitPtr->m_sampTypePtr.isNull()) {
      payload->set_sample_type(
          static_cast<uint32_t>(fitPtr->m_sampTypePtr->m_sampType));
    }

    fillPoints(fitPtr->m_fittingPointVect, payload);
  }
}

SubItemPtr findSubItemById(const ItemPtr &item, qint64 id) {
  for (const auto &sub : item->m_subItemPtrVect) {
    if (sub && sub->m_id == id) {
      return sub;
    }
  }
  return {};
}

SampTypePtr findSampTypeByType(const ItemPtr &item, SampType type) {
  for (const auto &samp : item->sampTypePtrs()) {
    if (samp && samp->m_sampType == type) {
      return samp;
    }
  }
  return {};
}

void hydrateRanges(const fluor::SubItem &sub_msg, const SubItemPtr &sub) {
  sub->m_rangePtrVect.clear();
  sub->m_rangePtrVect.reserve(sub_msg.ranges_size());
  for (const auto &range_msg : sub_msg.ranges()) {
    auto range = QSharedPointer<RangePo>::create();
    range->m_id = range_msg.id();
    range->m_minValue = range_msg.minvalue();
    range->m_maxValue = range_msg.maxvalue();
    range->m_label = toQString(range_msg.label());
    range->m_subItemPtr = sub;
    sub->m_rangePtrVect.append(range);
  }
}

SubItemPtr makeSubItem(const ItemPtr &owner, const fluor::SubItem &sub_msg) {
  auto sub = QSharedPointer<SubItemPo>::create();
  sub->m_id = sub_msg.id();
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
  peak->m_id = peak_msg.id();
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
  item->m_id = item_msg.id();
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
    fit->m_id = static_cast<qint64>(payload.id());
    fit->m_calibMethon = static_cast<calibfit::FittingAlgo>(payload.methon());
    fit->m_calibPara =
        QByteArray(payload.calib_para().data(),
                   static_cast<int>(payload.calib_para().size()));

    if (payload.sub_item_id() != 0) {
      fit->m_subItemPtr =
          findSubItemById(item, static_cast<qint64>(payload.sub_item_id()));
    }

    fit->m_sampTypePtr =
        findSampTypeByType(item, static_cast<SampType>(payload.sample_type()));

    fit->m_fittingPointVect.clear();
    fit->m_fittingPointVect.reserve(payload.points_size());
    for (const auto &point_msg : payload.points()) {
      auto point = QSharedPointer<FittPointPo>::create();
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
  appendFittings(fittings, &package);
  return package;
}

DecodedPackage makeItemFromPackage(const fluor::ItemPackage &package) {
  if (!package.has_item()) {
    throw std::runtime_error("ItemPackage missing item payload");
  }
  DecodedPackage decoded;
  decoded.item = QSharedPointer<ItemPo>::create();
  hydrateItem(package.item(), decoded.item);
  decoded.fittings = hydrateFittings(package, decoded.item);
  return decoded;
}

bool DefaultBackend::itemToProto(const ItemPtr &item, ProtoMessage &proto) {
  proto = buildPackage(item, {});
  return true;
}

bool DefaultBackend::attachFittings(ProtoMessage &proto,
                                    const QVector<FittingPtr> &fittings) {
  proto.clear_fittings();
  appendFittings(fittings, &proto);
  return true;
}

bool DefaultBackend::protoToItem(const ProtoMessage &proto, ItemPtr &item) {
  const DecodedPackage decoded = makeItemFromPackage(proto);
  item = decoded.item;
  return true;
}

#endif // QT_CORE_LIB

} // namespace

void ItemPackageCodec::setBackend(Backend *backend) {
  g_backend = backend ? backend : &g_defaultBackend;
}

ItemPackageCodec::Backend &ItemPackageCodec::backend() { return *g_backend; }

bool ItemPackageCodec::protoToCard(const ProtoMessage &proto, Buffer &cardOut,
                                   uint32_t &rawSize, Buffer &protoBuf,
                                   Buffer &compressedBuf) {
  Backend &b = backend();
  if (!b.serializeProto(proto, protoBuf))
    return false;
  rawSize = static_cast<uint32_t>(protoBuf.size);
  ConstBuffer protoBytes{protoBuf.data, protoBuf.size};
  if (!b.compress(protoBytes, compressedBuf))
    return false;
  return copyToBuffer({compressedBuf.data, compressedBuf.size}, cardOut);
}

bool ItemPackageCodec::cardToProto(uint32_t rawSize, ConstBuffer cardData,
                                   ProtoMessage &proto, Buffer &protoBuf) {
  Backend &b = backend();
  if (rawSize == 0) {
    protoBuf.size = 0;
  } else {
    protoBuf.size = rawSize;
    if (!protoBuf.data || protoBuf.capacity < rawSize) {
      return false;
    }
  }
  if (!b.decompress(cardData, protoBuf))
    return false;
  return b.deserializeProto({protoBuf.data, protoBuf.size}, proto);
}

bool ItemPackageCodec::protoToQr(const ProtoMessage &proto, Buffer &qrOut,
                                 Buffer &protoBuf, Buffer &compressedBuf) {
  Backend &b = backend();
  if (!b.serializeProto(proto, protoBuf))
    return false;
  if (!b.compress({protoBuf.data, protoBuf.size}, compressedBuf))
    return false;

  // === 追加：前置3字节长度头（[magic | len_be16]）===
  if (protoBuf.size > 0xFFFF) {
    // 过大时（理论上很少出现在二维码场景），回退到“无长度头”旧格式：
    return b.encode({compressedBuf.data, compressedBuf.size}, qrOut);
  }
  const size_t need = compressedBuf.size + 3;
  if (!compressedBuf.data || compressedBuf.capacity < need) {
    // 需要调用方为 compressedBuf 预留至少 +3 字节的 headroom
    return false;
  }
  // 右移压缩数据，为头部腾出空间
  std::memmove(compressedBuf.data + 3, compressedBuf.data, compressedBuf.size);
  compressedBuf.data[0] = kQrHdrMagic;
  write_be16(compressedBuf.data + 1, static_cast<uint16_t>(protoBuf.size));
  compressedBuf.size += 3;

  return b.encode({compressedBuf.data, compressedBuf.size}, qrOut);
}

bool ItemPackageCodec::qrToProto(ConstBuffer qrPayload, ProtoMessage &proto,
                                 Buffer &compressedBuf, Buffer &protoBuf) {
  Backend &b = backend();
  if (!b.decode(qrPayload, compressedBuf))
    return false;

  ConstBuffer decoded{compressedBuf.data, compressedBuf.size};
  size_t offset = 0;
  uint32_t rawLen = 0;

  if (decoded.size >= 3 && decoded.data[0] == kQrHdrMagic) {
    rawLen = read_be16(decoded.data + 1);
    offset = 3;
    // MCU 无堆版本通常会提供预分配的 protoBuf
    if (protoBuf.data) {
      if (protoBuf.capacity < rawLen)
        return false;
      protoBuf.size = rawLen; // 作为目标长度提示给后端
    }
  }

  if (!b.decompress({decoded.data + offset, decoded.size - offset}, protoBuf))
    return false;
  return b.deserializeProto({protoBuf.data, protoBuf.size}, proto);
}

std::string ItemPackageCodec::protoToQr(const ProtoMessage &proto) {
  Backend &b = backend();

  // 现有：先拿到 protoBuf、compressedBuf（保持原样）
  std::vector<uint8_t> protoStorage;
  Buffer protoBuf{nullptr, 0, 0};
  while (!b.serializeProto(proto, protoBuf)) {
    if (protoBuf.size == 0)
      throw std::runtime_error("serializeProto failed");
    protoStorage.resize(protoBuf.size);
    protoBuf.data = protoStorage.data();
    protoBuf.capacity = protoStorage.size();
  }
  protoStorage.resize(protoBuf.size);
  protoBuf.data = protoStorage.data();

  std::vector<uint8_t> compressedStorage;
  Buffer compressedBuf{nullptr, 0, 0};
  while (!b.compress({protoBuf.data, protoBuf.size}, compressedBuf)) {
    if (compressedBuf.size == 0)
      throw std::runtime_error("compress failed");
    compressedStorage.resize(compressedBuf.size);
    compressedBuf.data = compressedStorage.data();
    compressedBuf.capacity = compressedStorage.size();
  }
  compressedStorage.resize(compressedBuf.size);
  compressedBuf.data = compressedStorage.data();

  // === 新增：拼装带长度头的帧 ===
  ConstBuffer toEncode{compressedBuf.data, compressedBuf.size};
  std::vector<uint8_t> framedStorage;
  if (protoBuf.size <= 0xFFFF) {
    framedStorage.resize(compressedBuf.size + 3);
    framedStorage[0] = kQrHdrMagic;
    write_be16(&framedStorage[1], static_cast<uint16_t>(protoBuf.size));
    std::memcpy(framedStorage.data() + 3, compressedBuf.data,
                compressedBuf.size);
    toEncode.data = framedStorage.data();
    toEncode.size = framedStorage.size();
  }
  // > 否则（>64KB）保持旧格式：不加长度头（toEncode = 原压缩数据）

  // 现有：Base45 encode 逻辑（保持不变）
  std::vector<uint8_t> encodedStorage;
  Buffer encodedBuf{nullptr, 0, 0};
  while (!b.encode(toEncode, encodedBuf)) {
    if (encodedBuf.size == 0)
      throw std::runtime_error("encode failed");
    encodedStorage.resize(encodedBuf.size);
    encodedBuf.data = encodedStorage.data();
    encodedBuf.capacity = encodedStorage.size();
  }

  std::string result;
  result.resize(encodedBuf.size);
  if (encodedBuf.size > 0) {
    std::memcpy(&result[0], encodedBuf.data, encodedBuf.size);
  }
  return result;
}

ItemPackageCodec::ProtoMessage
ItemPackageCodec::qrToProto(const std::string &base45Payload) {
  Backend &b = backend();

  // 现有：先 base45 解码到 compressedBuf（保持原样）
  std::vector<uint8_t> compressedStorage;
  Buffer compressedBuf{nullptr, 0, 0};
  ConstBuffer encoded{reinterpret_cast<const uint8_t *>(base45Payload.data()),
                      base45Payload.size()};
  while (!b.decode(encoded, compressedBuf)) {
    if (compressedBuf.size == 0)
      throw std::runtime_error("decode failed");
    compressedStorage.resize(compressedBuf.size);
    compressedBuf.data = compressedStorage.data();
    compressedBuf.capacity = compressedStorage.size();
  }
  compressedStorage.resize(compressedBuf.size);
  compressedBuf.data = compressedStorage.data();

  // === 新增：识别头，若有则一次性按长度分配 ===
  ConstBuffer decoded{compressedBuf.data, compressedBuf.size};
  size_t offset = 0;
  uint32_t rawLen = 0;
  if (decoded.size >= 3 && decoded.data[0] == kQrHdrMagic) {
    rawLen = read_be16(decoded.data + 1);
    offset = 3;
  }

  std::vector<uint8_t> protoStorage;
  Buffer protoBuf{nullptr, 0, 0};

  if (offset == 3 && rawLen > 0) {
    // 走“有长度头”的快速路径：直接一次解压
    protoStorage.resize(rawLen);
    protoBuf.data = protoStorage.data();
    protoBuf.capacity = protoStorage.size();
    protoBuf.size = rawLen;
    if (!b.decompress({decoded.data + offset, decoded.size - offset},
                      protoBuf)) {
      throw std::runtime_error("decompress failed");
    }
  } else {
    // 旧格式兼容：保留原先的“翻倍重试”
    while (!b.decompress({decoded.data, decoded.size}, protoBuf)) {
      if (protoBuf.size == 0)
        throw std::runtime_error("decompress failed");
      protoStorage.resize(protoBuf.size);
      protoBuf.data = protoStorage.data();
      protoBuf.capacity = protoStorage.size();
    }
    protoStorage.resize(protoBuf.size);
    protoBuf.data = protoStorage.data();
  }

  ProtoMessage proto;
  if (!b.deserializeProto({protoBuf.data, protoBuf.size}, proto)) {
    throw std::runtime_error("parse protobuf failed");
  }
  return proto;
}

ItemPackageCodec::CardPayload
ItemPackageCodec::protoToCard(const ProtoMessage &proto) {
  Backend &b = backend();

  std::vector<uint8_t> protoStorage;
  Buffer protoBuf{nullptr, 0, 0};
  while (!b.serializeProto(proto, protoBuf)) {
    if (protoBuf.size == 0) {
      throw std::runtime_error("serializeProto failed");
    }
    protoStorage.resize(protoBuf.size);
    protoBuf.data = protoStorage.data();
    protoBuf.capacity = protoStorage.size();
  }
  protoStorage.resize(protoBuf.size);
  protoBuf.data = protoStorage.data();

  std::vector<uint8_t> compressedStorage;
  Buffer compressedBuf{nullptr, 0, 0};
  while (!b.compress({protoBuf.data, protoBuf.size}, compressedBuf)) {
    if (compressedBuf.size == 0) {
      throw std::runtime_error("compress failed");
    }
    compressedStorage.resize(compressedBuf.size);
    compressedBuf.data = compressedStorage.data();
    compressedBuf.capacity = compressedStorage.size();
  }
  compressedStorage.resize(compressedBuf.size);

  CardPayload payload;
  payload.rawSize = static_cast<uint32_t>(protoBuf.size);
  payload.compressed.assign(
      reinterpret_cast<const char *>(compressedStorage.data()),
      compressedBuf.size);
  return payload;
}

ItemPackageCodec::ProtoMessage
ItemPackageCodec::cardToProto(uint32_t rawSize, const std::string &compressed) {
  Backend &b = backend();
  std::vector<uint8_t> protoStorage(rawSize);
  Buffer protoBuf{protoStorage.data(), 0, protoStorage.size()};
  ConstBuffer cardData{reinterpret_cast<const uint8_t *>(compressed.data()),
                       compressed.size()};
  while (!b.decompress(cardData, protoBuf)) {
    if (protoBuf.size == 0) {
      throw std::runtime_error("decompress failed");
    }
    protoStorage.resize(protoBuf.size);
    protoBuf.data = protoStorage.data();
    protoBuf.capacity = protoStorage.size();
  }
  protoStorage.resize(protoBuf.size);
  protoBuf.data = protoStorage.data();

  ProtoMessage proto;
  if (!b.deserializeProto({protoBuf.data, protoBuf.size}, proto)) {
    throw std::runtime_error("parse protobuf failed");
  }
  return proto;
}

#ifdef QT_CORE_LIB

ItemPackageCodec::ProtoMessage
ItemPackageCodec::itemToProto(const ItemPtr &item) {
  ProtoMessage proto;
  if (!backend().itemToProto(item, proto)) {
    throw std::runtime_error("itemToProto backend failed");
  }
  return proto;
}

ItemPtr ItemPackageCodec::protoToItem(const ProtoMessage &proto) {
  ItemPtr item;
  QVector<FittingPtr> fittings;
  if (!protoToItem(proto, item, fittings)) {
    throw std::runtime_error("protoToItem backend failed");
  }
  return item;
}

bool ItemPackageCodec::protoToItem(const ProtoMessage &proto, ItemPtr &item,
                                   QVector<FittingPtr> &fittings) {
  const DecodedPackage decoded = makeItemFromPackage(proto);
  item = decoded.item;
  fittings = decoded.fittings;
  return true;
}

bool ItemPackageCodec::itemToCard(const ItemPtr &item, Buffer &cardOut,
                                  uint32_t &rawSize, Buffer &protoBuf,
                                  Buffer &compressedBuf) {
  ProtoMessage proto;
  auto &b = backend();
  if (!b.itemToProto(item, proto))
    return false;
  const auto fits = DataSrv::fetchCalibrations(item);
  if (!b.attachFittings(proto, fits))
    return false;
  return protoToCard(proto, cardOut, rawSize, protoBuf, compressedBuf);
}

bool ItemPackageCodec::cardToItem(uint32_t rawSize, ConstBuffer cardData,
                                  ItemPtr &item, Buffer &protoBuf) {
  ProtoMessage proto;
  if (!cardToProto(rawSize, cardData, proto, protoBuf))
    return false;
  QVector<FittingPtr> dummy;
  return protoToItem(proto, item, dummy);
}

std::string
ItemPackageCodec::itemToQrPayload(const ItemPtr &item,
                                  const QVector<FittingPtr> &fittings) {
  auto &b = backend();
  ProtoMessage proto;
  if (!b.itemToProto(item, proto)) {
    throw std::runtime_error("itemToProto backend failed");
  }
  if (!b.attachFittings(proto, fittings)) {
    throw std::runtime_error("attachFittings backend failed");
  }
  return protoToQr(proto);
}

ItemPtr ItemPackageCodec::qrPayloadToItem(const std::string &base45Payload) {
  ItemPtr item;
  QVector<FittingPtr> fittings;
  if (!qrPayloadToItem(base45Payload, item, fittings))
    throw std::runtime_error("qrPayloadToItem failed");
  return item;
}

bool ItemPackageCodec::qrPayloadToItem(const std::string &base45Payload,
                                       ItemPtr &item,
                                       QVector<FittingPtr> &fittings) {
  ProtoMessage proto = qrToProto(base45Payload);
  return protoToItem(proto, item, fittings);
}

#endif // QT_CORE_LIB

} // namespace item_io

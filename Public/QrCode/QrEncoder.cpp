#include "QrEncoder.h"

#include <QByteArray>
#include <QDate>

#include <algorithm>
#include <stdexcept>
#include <string>
#include <vector>

#include "Database/Po/FittPointPo.h"
#include "Database/Po/FittingPo.h"
#include "Database/Po/PeakPo.h"
#include "Database/Po/RangePo.h"
#include "Database/Po/SampTypePo.h"
#include "Database/Po/SubItemPo.h"
#include "item.pb.h"
#include "fitting.pb.h"
#include "package.pb.h"

#include <zlib.h>

#ifdef __cplusplus
extern "C" {
#endif
#include "base45.h"
#ifdef __cplusplus
}
#endif

namespace {

int toDateNumber(const QDate& date) {
  if (!date.isValid()) return 0;
  return date.year() * 10000 + date.month() * 100 + date.day();
}

std::string toUtf8(const QString& text) {
  QByteArray utf8 = text.toUtf8();
  return std::string(utf8.constData(), static_cast<size_t>(utf8.size()));
}

void fillPeaks(const PeakPtrVect& peaks, fluor::Item* item_msg) {
  for (const auto& peakPtr : peaks) {
    if (peakPtr.isNull()) continue;
    auto* peak_msg = item_msg->add_peaks();
    peak_msg->set_id(static_cast<int32_t>(peakPtr->m_id));
    peak_msg->set_peaktype(static_cast<int32_t>(peakPtr->m_peakType));
    peak_msg->set_startpos(peakPtr->m_startPos);
    peak_msg->set_endpos(peakPtr->m_endPos);
    peak_msg->set_number(peakPtr->m_number);
  }
}

void fillRanges(const RangePtrVect& ranges,
                fluor::SubItem* sub_item_msg) {
  for (const auto& rangePtr : ranges) {
    if (!rangePtr) continue;
    auto* range_msg = sub_item_msg->add_ranges();
    range_msg->set_id(static_cast<int32_t>(rangePtr->m_id));
    range_msg->set_minvalue(rangePtr->m_minValue);
    range_msg->set_maxvalue(rangePtr->m_maxValue);
    range_msg->set_label(toUtf8(rangePtr->m_label));
  }
}

void fillSubItems(const ItemPtr& item, fluor::Item* item_msg) {
  for (const auto& subPtr : item->m_subItemPtrVect) {
    if (subPtr.isNull()) continue;
    auto* sub_msg = item_msg->add_subitems();
    sub_msg->set_id(static_cast<int32_t>(subPtr->m_id));
    sub_msg->set_name(toUtf8(subPtr->m_name));
    sub_msg->set_unit(toUtf8(subPtr->m_unit));
    sub_msg->set_decimal(static_cast<int32_t>(subPtr->m_decimal));
    sub_msg->set_calctype(static_cast<int32_t>(subPtr->m_calcType));
    sub_msg->set_linemin(subPtr->m_lineMin);
    sub_msg->set_linemax(subPtr->m_lineMax);
    fillRanges(subPtr->m_rangePtrVect, sub_msg);
  }
}

void fillSampleTypes(const ItemPtr& item, fluor::Item* item_msg) {
  const auto& sampVect = item->sampTypePtrs();
  for (const auto& sampPtr : sampVect) {
    if (sampPtr.isNull()) continue;
    item_msg->add_samptypes(static_cast<int32_t>(sampPtr->m_sampType));
  }
}

void fillItemMessage(const ItemPtr& item, fluor::Item* item_msg) {
  item_msg->set_id(static_cast<int32_t>(item->m_id));
  item_msg->set_devicetype(static_cast<int32_t>(item->m_deviceType));
  item_msg->set_name(toUtf8(item->m_name));
  item_msg->set_code(toUtf8(item->m_code));
  item_msg->set_batchnumber(toUtf8(item->m_batchNumber));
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

void fillPoints(const FittPointPtrVect& points,
                fluor::FittingPayload* payload) {
  for (const auto& pt : points) {
    if (pt.isNull()) continue;
    auto* point = payload->add_points();
    point->set_solubility(static_cast<float>(pt->m_solubility));
    point->set_reactivity(static_cast<float>(pt->m_reactivity));
  }
}

void appendFittings(const ItemPtr& item, fluor::ItemPackage* pkg) {
  for (const auto& fitPtr : item->m_calibrationPtrVect) {
    if (fitPtr.isNull()) continue;
    auto* payload = pkg->add_fittings();
    payload->set_id(static_cast<uint64_t>(fitPtr->m_id));
    payload->set_methon(static_cast<int32_t>(fitPtr->m_calibMethon));

    if (!fitPtr->m_subItemPtr.isNull()) {
      payload->set_sub_item_id(static_cast<uint64_t>(fitPtr->m_subItemPtr->m_id));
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

std::string compressData(const std::string& input) {
  uLongf bound = compressBound(static_cast<uLong>(input.size()));
  uLongf maxLen = std::max<uLongf>(bound, 16u);
  std::string output(maxLen, '\0');

  uLongf outLen = maxLen;
  const auto* src =
      reinterpret_cast<const Bytef*>(input.data());
  auto* dst = reinterpret_cast<Bytef*>(&output[0]);

  int zres =
      compress2(dst, &outLen, src, static_cast<uLong>(input.size()),
                Z_BEST_COMPRESSION);
  if (zres != Z_OK) {
    throw std::runtime_error("zlib compress2 failed with code " +
                             std::to_string(zres));
  }

  output.resize(outLen);
  return output;
}

std::string base45Encode(const std::string& input) {
  size_t maxLen = input.size() * 3 + 1;
  if (maxLen < 4) maxLen = 4;
  std::string output(maxLen, '\0');

  size_t outLen = maxLen;
  int res = base45_encode(
      output.data(), &outLen,
      reinterpret_cast<const unsigned char*>(input.data()), input.size());
  if (res != 0) {
    throw std::runtime_error("base45_encode failed with code " +
                             std::to_string(res));
  }

  output.resize(outLen);
  return output;
}

}  // namespace

namespace qr {

std::string encodeItemToBase45(const ItemPtr& item) {
  if (item.isNull()) {
    throw std::invalid_argument("encodeItemToBase45: item is null");
  }

  fluor::ItemPackage package;
  fillItemMessage(item, package.mutable_item());
  appendFittings(item, &package);

  std::string serialized;
  if (!package.SerializeToString(&serialized)) {
    throw std::runtime_error("failed to serialize ItemPackage protobuf");
  }

  std::string compressed = compressData(serialized);
  return base45Encode(compressed);
}

}  // namespace qr

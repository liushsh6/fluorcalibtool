// The same complete fixture is built independently with protobuf and nanopb.
// Each process emits its wire messages and decodes the other backend's frames.
#include "database/codec/Package.hpp"
#include "package.pb.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace {
using item_io::ProtoMessage;
using Bytes = std::vector<uint8_t>;
// Allow the entire bounded message plus worst-case frame/Base45 overhead.
constexpr size_t capacity =
    2 * calibfit::ItemLimits::max_package_proto_bytes + 64;
#if defined(PB_PROTO_HEADER_VERSION)
#define devicetype deviceType
#define batchnumber batchNumber
#define serialnumber serialNumber
#define isremovebase isRemoveBase
#define incubationtime incubationTime
#define peakalgor peakAlgor
#define istotop isToTop
#define topthreshold topThreshold
#define toppeaktype topPeakType
#define istobottom isToBottom
#define bottomthreshold bottomThreshold
#define bottompeaktype bottomPeakType
#define collectingpoints collectingPoints
#define samptypes sampTypes
#define peaktype peakType
#define startpos startPos
#define endpos endPos
#define subitems subItems
#define formulatype formulaType
#define hideconcentration hideConcentration
#define linemin lineMin
#define linemax lineMax
#define rangeprofiles rangeProfiles
#define minvalue minValue
#define maxvalue maxValue
#define isnormal isNormal
#define subitemindex subItemIndex
#define samptypeindex sampTypeIndex
#define fittingindex fittingIndex
#define rangeprofileindex rangeProfileIndex
#define calibrationfactor calibrationFactor
#define COUNT_I(field) field##_count
#define COUNT(field) COUNT_I(field)
#define SET(obj, field, value) ((obj).field = (value))
#define TEXT(obj, field, value) std::strcpy((obj).field, (value))
#define ADD(obj, field) ((obj).field[(obj).COUNT(field)++])
#else
#define SET(obj, field, value) ((obj).set_##field(value))
#define TEXT(obj, field, value) SET(obj, field, value)
#define ADD(obj, field) (*(obj).add_##field())
#endif
ProtoMessage fixture(bool maximum) {
  ProtoMessage p{};
  std::string maximumName;
  for (size_t i = 0; i < calibfit::ItemLimits::max_name_chars; ++i)
    maximumName += "\xf0\xa0\x80\x80";
  const auto maximumUnit =
      maximumName.substr(0, calibfit::ItemLimits::max_unit_bytes);
  std::string maximumLabel;
  for (size_t i = 0; i < calibfit::ItemLimits::max_range_label_chars; ++i)
    maximumLabel += "\xf0\xa0\x80\x80";
#if defined(PB_PROTO_HEADER_VERSION)
  p.has_item = true;
  auto &item = p.item;
#else
  auto &item = *p.mutable_item();
#endif
  SET(item, devicetype, 1);
  TEXT(item, name,
       maximum ? maximumName.c_str() : "\xe4\xb8\xad\xe6\x96\x87test");
  TEXT(item, code, "0123456789");
  TEXT(item, batchnumber, "01234567890123456789");
  SET(item, serialnumber, 2147483647);
  SET(item, expiration, 20291231);
  SET(item, isremovebase, true);
  SET(item, incubationtime, 4294967295u);
  SET(item, peakalgor, 2);
  SET(item, istotop, true);
  SET(item, topthreshold, 65535);
  SET(item, toppeaktype, 5);
  SET(item, istobottom, true);
  SET(item, bottomthreshold, 32);
  SET(item, bottompeaktype, 4);
  SET(item, collectingpoints, 1000);
  for (int i = 0; i < 6; ++i) {
#if defined(PB_PROTO_HEADER_VERSION)
    ADD(item, samptypes) = i == 5 ? 100 : i;
#else
    item.add_samptypes(i == 5 ? 100 : i);
#endif
    auto &peak = ADD(item, peaks);
    SET(peak, peaktype, i);
    SET(peak, startpos, i * 100);
    SET(peak, endpos, i * 100 + 90);
    SET(peak, number, 21);
  }
  for (int i = 0; i < 5; ++i) {
    auto &sub = ADD(item, subitems);
    TEXT(sub, name, maximum ? maximumName.c_str() : "0123456789");
    TEXT(sub, unit, maximum ? maximumUnit.c_str() : "mg/L");
    SET(sub, decimal, i);
    SET(sub, p1, i);
    SET(sub, p2, 5);
    SET(sub, p3, 4);
    SET(sub, formulatype, i);
    SET(sub, hideconcentration, i % 2 != 0);
  }
  const int count = maximum ? 30 : 1;
  for (int i = 0; i < count; ++i) {
    auto &fit = ADD(p, fittings);
    SET(fit, method, maximum ? 13 : 1);
    SET(fit, linemin, -2.5f);
    SET(fit, linemax, 100.25f);
#if defined(PB_PROTO_HEADER_VERSION)
    fit.has_coefficients = true;
    auto &coeff = fit.coefficients;
#else
    auto &coeff = *fit.mutable_coefficients();
#endif
    if (maximum) {
      SET(coeff, degree, 5);
      for (int j = 0; j < 12; ++j) {
        auto &segment = ADD(coeff, segments);
        SET(segment, x0, float(j) * 1.25f);
        for (int k = 0; k < 6; ++k) {
#if defined(PB_PROTO_HEADER_VERSION)
          ADD(segment, coeffs) = float(i + j + k) * 0.125f;
#else
          segment.add_coeffs(float(i + j + k) * 0.125f);
#endif
        }
      }
    } else {
#if defined(PB_PROTO_HEADER_VERSION)
      ADD(coeff, scalars) = 1.25f;
      ADD(coeff, scalars) = 0;
#else
      coeff.add_scalars(1.25f);
      coeff.add_scalars(0);
#endif
    }
    auto &profile = ADD(p, rangeprofiles);
    for (int j = 0; j < 6; ++j) {
      auto &range = ADD(profile, ranges);
      SET(range, minvalue, float(j) * 10);
      SET(range, maxvalue, float(j) * 10 + 5);
      TEXT(range, label, maximum ? maximumLabel.c_str() : "0123456789");
      TEXT(range, tag, maximum ? maximumName.c_str() : "adult");
      SET(range, isnormal, j == 2);
    }
  }
  for (int i = 0; i < 30; ++i) {
    auto &binding = ADD(p, bindings);
    SET(binding, subitemindex, i / 6);
    SET(binding, samptypeindex, i % 6);
    SET(binding, fittingindex, maximum ? i : 0);
    SET(binding, rangeprofileindex, maximum ? i : 0);
    SET(binding, calibrationfactor, maximum ? 1.2345678901234567 + i : 1.0);
  }
  return p;
}
Bytes serialize(const ProtoMessage &p) {
  Bytes bytes(capacity);
  item_io::Buffer out(bytes.data(), 0, bytes.size());
#if defined(PB_PROTO_HEADER_VERSION)
  item_io::McuBackend backend;
#else
  item_io::PcBackend backend;
#endif
  if (!backend.serializeProto(p, out))
    return {};
  bytes.resize(out.size);
  return bytes;
}
bool write(const std::string &path, const Bytes &bytes) {
  std::ofstream out(path, std::ios::binary);
  out.write(reinterpret_cast<const char *>(bytes.data()), bytes.size());
  return out.good();
}
Bytes read(const std::string &path) {
  std::ifstream in(path, std::ios::binary);
  return Bytes(std::istreambuf_iterator<char>(in), {});
}
bool encode(const ProtoMessage &p, bool qr, Bytes &bytes) {
#if defined(PB_PROTO_HEADER_VERSION)
  item_io::McuPackage codec;
  static uint8_t raw[capacity], cmp[capacity];
  codec.setScratch(raw, sizeof(raw), cmp, sizeof(cmp));
  bytes.resize(capacity);
  item_io::Buffer out(bytes.data(), 0, bytes.size());
  if (!(qr ? codec.protoToQr(p, out) : codec.protoToCard(p, out)))
    return false;
  bytes.resize(out.size);
  return true;
#else
  item_io::PcPackage codec;
  return qr ? codec.protoToQrBytes(p, bytes) : codec.protoToCardBytes(p, bytes);
#endif
}
bool decode(const Bytes &bytes, bool qr, ProtoMessage &out) {
#if defined(PB_PROTO_HEADER_VERSION)
  item_io::McuPackage codec;
  static uint8_t raw[capacity], cmp[capacity];
  codec.setScratch(raw, sizeof(raw), cmp, sizeof(cmp));
  return qr ? codec.qrToProto({bytes.data(), bytes.size()}, out)
            : codec.cardToProto({bytes.data(), bytes.size()}, out);
#else
  item_io::PcPackage codec;
  return qr ? codec.qrBytesToProto(bytes, out)
            : codec.cardBytesToProto(bytes, out);
#endif
}
} // namespace
int main(int argc, char **argv) {
  if (argc != 3)
    return 2;
  std::printf("ItemPackage object: %zu B (scratch/output buffers supplied "
              "separately)\n",
              sizeof(ProtoMessage));
  const bool checking = std::string(argv[1]) == "check";
  for (int variant = 0; variant < 2; ++variant) {
    const auto expected = fixture(variant != 0);
    const auto raw = serialize(expected);
    if (raw.empty() || (variant != 0 && raw.size() <= 65535))
      return 3;
    const std::string prefix = std::string(argv[2]) + std::to_string(variant);
    if (!checking && !write(prefix + ".raw", raw))
      return 4;
    for (int qr = 0; qr < 2; ++qr) {
      const std::string path = prefix + (qr ? ".qr" : ".card");
      Bytes bytes;
      if (checking)
        bytes = read(path);
      else if (!encode(expected, qr != 0, bytes) || !write(path, bytes))
        return 5;
      ProtoMessage decoded{};
      if (!decode(bytes, qr != 0, decoded) || serialize(decoded) != raw)
        return 6;
      if (!checking)
        std::printf("variant %d %s: raw=%zu, frame=%zu\n", variant,
                    qr ? "QR" : "card", raw.size(), bytes.size());
    }
  }
  return 0;
}

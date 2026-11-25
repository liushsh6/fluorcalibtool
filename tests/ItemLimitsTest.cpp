#include "../mcu/po/PoTypes.hpp"
#include "database/codec/PkgCodec.hpp"
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>

namespace {
int failures = 0;
void check(bool ok, const char *name) {
  if (!ok) {
    std::printf("FAILED: %s\n", name);
    ++failures;
  }
}
class ObservedBackend : public item_io::IBackend {
public:
  item_io::PcBackend pc;
  int decompressions = 0;
  std::size_t lastCapacity = 0;
  bool serializeProto(const item_io::ProtoMessage &p,
                      item_io::Buffer &b) override {
    return pc.serializeProto(p, b);
  }
  bool deserializeProto(item_io::ConstBuffer b,
                        item_io::ProtoMessage &p) override {
    return pc.deserializeProto(b, p);
  }
  bool compress(item_io::ConstBuffer b, item_io::Buffer &o) override {
    return pc.compress(b, o);
  }
  bool decompress(item_io::ConstBuffer b, item_io::Buffer &o) override {
    ++decompressions;
    lastCapacity = o.capacity;
    return pc.decompress(b, o);
  }
  bool encode(item_io::ConstBuffer b, item_io::Buffer &o) override {
    return pc.encode(b, o);
  }
  bool decode(item_io::ConstBuffer b, item_io::Buffer &o) override {
    return pc.decode(b, o);
  }
};
void generatedLimitsAreCurrent() {
  using calibfit::ItemLimits;
  static_assert(ItemLimits::max_name_chars == 30 &&
                    ItemLimits::max_sub_item_name_chars == 30,
                "project names accept thirty Unicode scalars");
  static_assert(ItemLimits::max_name_bytes == 4 * ItemLimits::max_name_chars &&
                    ItemLimits::max_sub_item_name_bytes ==
                        4 * ItemLimits::max_sub_item_name_chars,
                "UTF-8 backing holds four bytes per Unicode scalar");
  static_assert(ItemLimits::max_unit_chars == 10 &&
                    ItemLimits::max_unit_bytes == 4 * ItemLimits::max_unit_chars,
                "units hold ten Unicode scalars");
  static_assert(ItemLimits::max_range_label_chars == 120 &&
                    ItemLimits::max_range_label_bytes ==
                        4 * ItemLimits::max_range_label_chars,
                "range labels hold 120 Unicode scalars");
  static_assert(sizeof(fluor_mcu::ItemPo().name) ==
                    ItemLimits::max_name_bytes + 1,
                "MCU name UTF-8 capacity");
  static_assert(sizeof(fluor_mcu::ItemPo().code) ==
                    ItemLimits::max_code_bytes + 1,
                "MCU code UTF-8 capacity");
  static_assert(sizeof(fluor_mcu::ItemPo().batch_number) ==
                    ItemLimits::max_batch_number_bytes + 1,
                "MCU batch UTF-8 capacity");
  static_assert(sizeof(fluor_mcu::SubItemPo().name) ==
                    ItemLimits::max_sub_item_name_bytes + 1,
                "MCU sub-item name capacity");
  static_assert(sizeof(fluor_mcu::SubItemPo().unit) ==
                    ItemLimits::max_unit_bytes + 1,
                "MCU unit capacity");
  static_assert(sizeof(fluor_mcu::RangePo().label) ==
                    ItemLimits::max_range_label_bytes + 1,
                "MCU label capacity");
  check(ItemLimits::max_package_proto_bytes >
            ItemLimits::max_coefficient_bytes * ItemLimits::max_fittings,
        "full package protobuf bound includes curves");
}
void maximumUtf8NamesRoundTrip() {
  ObservedBackend backend;
  item_io::pkg::PkgCodec codec(backend);
  // U+20000 is a four-byte CJK character, covering the maximum UTF-8 backing.
  std::string name;
  for (std::size_t i = 0; i < calibfit::ItemLimits::max_name_chars; ++i)
    name += "\xf0\xa0\x80\x80";
  check(name.size() == calibfit::ItemLimits::max_name_bytes,
        "thirty four-byte characters fill name backing");
  fluor::ItemPackage source;
  source.mutable_item()->set_name(name);
  source.mutable_item()->add_subitems()->set_name(name);
  const auto shortText = name.substr(0, calibfit::ItemLimits::max_unit_bytes);
  source.mutable_item()->mutable_subitems(0)->set_unit(shortText);
  std::string label;
  for (std::size_t i = 0; i < calibfit::ItemLimits::max_range_label_chars; ++i)
    label += "\xf0\xa0\x80\x80";
  check(label.size() == calibfit::ItemLimits::max_range_label_bytes,
        "120 four-byte characters fill range label backing");
  source.add_rangeprofiles()->add_ranges()->set_label(label);
  const auto card = codec.protoToCard(source);
  fluor::ItemPackage cardOut;
  check(!card.empty() && codec.cardToProto({card.data(), card.size()}, cardOut),
        "maximum UTF-8 names card round trip");
  check(cardOut.SerializeAsString() == source.SerializeAsString(),
        "maximum UTF-8 names card preserves all characters");
  const auto qr = codec.protoToQr(source);
  fluor::ItemPackage qrOut;
  check(!qr.empty() && codec.qrToProto(qr, qrOut),
        "maximum UTF-8 names QR round trip");
  check(qrOut.SerializeAsString() == source.SerializeAsString(),
        "maximum UTF-8 names QR preserves all characters");
}
void packageVersionIsTwo() {
  ObservedBackend backend;
  item_io::pkg::PkgCodec codec(backend);
  fluor::ItemPackage source;
  source.mutable_item()->set_name("V2");
  const auto card = codec.protoToCard(source);
  check(!card.empty() && (card[0] >> 5) == 2, "packageVersionIsTwo/card");
  const auto qr = codec.protoToQr(source);
  std::uint8_t decoded[1024];
  item_io::Buffer b(decoded, 0, sizeof(decoded));
  check(
      backend.decode(
          {reinterpret_cast<const std::uint8_t *>(qr.data()), qr.size()}, b) &&
          (decoded[0] >> 5) == 2,
      "packageVersionIsTwo/qr");
}
void rejectsUnboundedAndOverflowLengthsBeforeDecompress() {
  ObservedBackend backend;
  item_io::pkg::PkgCodec codec(backend);
  const std::uint8_t bad[][7] = {
      {0x50, 0xff, 0xff, 0x3f, 0, 0, 0},
      {0x50, 0x81, 0x80, 0x80, 0x80, 0x10, 0},
      {0x50, 0x80, 0x80, 0x80, 0x80, 0x80, 0},
  };
  for (const auto &input : bad) {
    std::uint8_t frame[7];
    std::memcpy(frame, input, sizeof(frame));
    frame[0] = static_cast<std::uint8_t>((codec.version() << 5) | 0x10);
    fluor::ItemPackage out;
    out.mutable_item()->set_name("unchanged");
    const auto before = out.SerializeAsString();
    check(!codec.cardToProto({frame, sizeof(frame)}, out),
          "reject malicious rawSize");
    check(out.SerializeAsString() == before,
          "malicious rawSize preserves output");
    std::uint8_t bytes[128];
    item_io::Buffer raw(bytes, 0, sizeof(bytes));
    check(!codec.cardToProtoFixed({frame, sizeof(frame)}, out, raw),
          "fixed rejects malicious rawSize");
    check(out.SerializeAsString() == before,
          "fixed malicious rawSize preserves output");
  }
  check(backend.decompressions == 0,
        "malicious rawSize rejected before decompress");
}
void failedDeserializePreservesOutput() {
  ObservedBackend backend;
  item_io::pkg::PkgCodec codec(backend);
  std::uint8_t corrupt[] = {0x0a, 0x05, 'x'};
  std::uint8_t compressed[128];
  item_io::Buffer cmp(compressed, 0, sizeof(compressed));
  check(backend.compress({corrupt, sizeof(corrupt)}, cmp),
        "compress malformed protobuf");
  std::vector<std::uint8_t> frame = {
      static_cast<std::uint8_t>((codec.version() << 5) | 0x10),
      sizeof(corrupt)};
  frame.insert(frame.end(), compressed, compressed + cmp.size);
  fluor::ItemPackage out;
  out.mutable_item()->set_name("unchanged");
  const auto before = out.SerializeAsString();
  check(!codec.cardToProto({frame.data(), frame.size()}, out),
        "malformed protobuf rejected");
  check(out.SerializeAsString() == before,
        "failed deserialize preserves output");
  std::uint8_t rawBytes[128];
  item_io::Buffer raw(rawBytes, 0, sizeof(rawBytes));
  out.Clear();
  out.mutable_item()->set_name("unchanged");
  check(!codec.cardToProtoFixed({frame.data(), frame.size()}, out, raw),
        "fixed malformed protobuf rejected");
  check(out.SerializeAsString() == before,
        "fixed failed deserialize preserves output");
  check(backend.lastCapacity == sizeof(corrupt),
        "fixed decompression bounded by declared rawSize");
}
} // namespace
int main() {
  generatedLimitsAreCurrent();
  maximumUtf8NamesRoundTrip();
  packageVersionIsTwo();
  rejectsUnboundedAndOverflowLengthsBeforeDecompress();
  failedDeserializePreservesOutput();
  return failures ? 1 : 0;
}

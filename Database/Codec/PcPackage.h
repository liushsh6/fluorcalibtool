#pragma once
#include "Backends.hpp"
#include "PkgCodec.hpp"
#include <string>
#include <string_view>
#include <vector>

namespace item_io {

class PcPackage {
public:
  explicit PcPackage(IBackend *custom = nullptr)
      : m_backend(custom ? *custom : m_default), m_codec(m_backend) {}

  // --- QR (base45 bytes) ---
  bool protoToQrBytes(const ProtoMessage &proto, std::vector<uint8_t> &out) {
    const std::string s = m_codec.protoToQr(proto);
    if (m_codec.lastError() != pkg::PkgCodec::Err::Ok)
      return false;
    out.assign(s.begin(), s.end());
    return true;
  }
  bool qrBytesToProto(const std::vector<uint8_t> &inBase45,
                      ProtoMessage &outProto) {
    ProtoMessage proto;
    if (!m_codec.qrToProto(
            std::string_view(reinterpret_cast<const char *>(inBase45.data()),
                             inBase45.size()),
            proto))
      return false;
    outProto = std::move(proto);
    return true;
  }

  // --- Card (binary frame) ---
  bool protoToCardBytes(const ProtoMessage &proto, std::vector<uint8_t> &out) {
    const std::vector<uint8_t> frame = m_codec.protoToCard(proto);
    if (m_codec.lastError() != pkg::PkgCodec::Err::Ok)
      return false;
    out = frame;
    return true;
  }
  bool cardBytesToProto(const std::vector<uint8_t> &in,
                        ProtoMessage &outProto) {
    ProtoMessage proto;
    if (!m_codec.cardToProto(ConstBuffer{in.data(), in.size()}, proto))
      return false;
    outProto = std::move(proto);
    return true;
  }

private:
  PcBackend m_default;
  IBackend &m_backend;
  pkg::PkgCodec m_codec;
};

} // namespace item_io

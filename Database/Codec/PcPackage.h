// PcPackage.h
#pragma once
#include "Backend.h"
#include "PackageCommon.hpp"
#if !defined(PB_PROTO_HEADER_VERSION)
#include "DefaultBackend.hpp" // PC 默认 GPB 后端
#endif

#include <cstring>
#include <vector>

namespace item_io {

class PcPackage {
public:
  explicit PcPackage(Backend *custom = nullptr)
#if !defined(PB_PROTO_HEADER_VERSION)
      : m_backend(custom ? *custom : m_default)
#else
      : m_backend(requireBackend(custom))
#endif
  {
  }

  // ---------- 1) Proto -> vector<uint8_t> (QR: base45) ----------
  bool protoToQrBytes(const ProtoMessage &proto, std::vector<uint8_t> &out) {
    // serialize
    Buffer sProbe{nullptr, 0, 0};
    m_backend.serializeProto(proto, sProbe);
    std::vector<uint8_t> raw(sProbe.size);
    Buffer rawBuf{raw.data(), 0, raw.size()};
    if (!m_backend.serializeProto(proto, rawBuf))
      return false;

    // compress
    Buffer cProbe{nullptr, 0, 0};
    m_backend.compress({raw.data(), rawBuf.size}, cProbe);
    std::vector<uint8_t> comp(cProbe.size);
    Buffer compBuf{comp.data(), 0, comp.size()};
    if (!m_backend.compress({raw.data(), rawBuf.size}, compBuf))
      return false;

    // base45 encode
    Buffer eProbe{nullptr, 0, 0};
    m_backend.encode({comp.data(), compBuf.size}, eProbe);
    out.assign(eProbe.size, 0);
    Buffer encBuf{out.data(), 0, out.size()};
    return m_backend.encode({comp.data(), compBuf.size}, encBuf);
  }

  // ---------- 1) vector<uint8_t> (QR) -> Proto ----------
  bool qrBytesToProto(const std::vector<uint8_t> &inBase45,
                      ProtoMessage &outProto) {
    // decode
    Buffer dProbe{nullptr, 0, 0};
    m_backend.decode({inBase45.data(), inBase45.size()}, dProbe);
    std::vector<uint8_t> comp(dProbe.size);
    Buffer compBuf{comp.data(), 0, comp.size()};
    if (!m_backend.decode({inBase45.data(), inBase45.size()}, compBuf))
      return false;

    // decompress
    Buffer dcProbe{nullptr, 0, 0};
    m_backend.decompress({comp.data(), compBuf.size}, dcProbe);
    std::vector<uint8_t> raw(dcProbe.size);
    Buffer rawBuf{raw.data(), 0, raw.size()};
    if (!m_backend.decompress({comp.data(), compBuf.size}, rawBuf))
      return false;

    return m_backend.deserializeProto({raw.data(), rawBuf.size}, outProto);
  }

  // ---------- 2) Proto -> vector<uint8_t>（卡，不带 base45） ----------
  // 格式：[uint32_le rawSize][compressed...]
  bool protoToCardBytes(const ProtoMessage &proto, std::vector<uint8_t> &out) {
    Buffer sProbe{nullptr, 0, 0};
    m_backend.serializeProto(proto, sProbe);
    std::vector<uint8_t> raw(sProbe.size);
    Buffer rawBuf{raw.data(), 0, raw.size()};
    if (!m_backend.serializeProto(proto, rawBuf))
      return false;

    Buffer cProbe{nullptr, 0, 0};
    m_backend.compress({raw.data(), rawBuf.size}, cProbe);
    out.assign(4 + cProbe.size, 0);
    pkg::write_le32(out.data(), static_cast<uint32_t>(rawBuf.size));
    Buffer compOut{out.data() + 4, 0, out.size() - 4};
    return m_backend.compress({raw.data(), rawBuf.size}, compOut);
  }

  // ---------- 2) vector<uint8_t>（卡） -> Proto ----------
  bool cardBytesToProto(const std::vector<uint8_t> &in,
                        ProtoMessage &outProto) {
    if (in.size() < 4)
      return false;
    const uint32_t rawSize = pkg::read_le32(in.data());
    ConstBuffer comp{in.data() + 4, in.size() - 4};
    std::vector<uint8_t> raw(rawSize);
    Buffer rawBuf{raw.data(), 0, raw.size()};
    if (!m_backend.decompress(comp, rawBuf))
      return false;
    return m_backend.deserializeProto({raw.data(), rawBuf.size}, outProto);
  }

private:
#if defined(PB_PROTO_HEADER_VERSION)
  static Backend &requireBackend(Backend *custom) {
    if (!custom)
      ITEM_CODEC_THROW(
          "PcPackage requires an explicit Backend when nanopb is enabled");
    return *custom;
  }
#endif

#if !defined(PB_PROTO_HEADER_VERSION)
  DefaultBackend m_default; // PC 默认后端
#endif
  Backend &m_backend;
};

} // namespace item_io

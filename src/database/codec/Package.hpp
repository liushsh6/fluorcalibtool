#pragma once
#include "Backends.hpp"
#include "PkgCodec.hpp"

#if defined(PB_PROTO_HEADER_VERSION)
#include <cstddef>
#include <cstdint>
#else
#include <string>
#include <vector>
#endif

namespace item_io {

class McuPackage {
public:
  explicit McuPackage(IBackend *custom = nullptr)
      : m_backend(custom ? *custom : m_default), m_codec(m_backend),
        m_raw_ext(nullptr), m_raw_ext_cap(0), m_cmp_ext(nullptr),
        m_cmp_ext_cap(0) {}

  // 调用者提供 RAW/CMP 工作区；不设置时编解码返回缓冲不足。
  void setScratch(uint8_t *raw, size_t raw_cap, uint8_t *cmp, size_t cmp_cap) {
    m_raw_ext = raw;
    m_raw_ext_cap = raw_cap;
    m_cmp_ext = cmp;
    m_cmp_ext_cap = cmp_cap;
  }

  // 仅设置 RAW 工作区
  void setRawScratch(uint8_t *raw, size_t raw_cap) {
    m_raw_ext = raw;
    m_raw_ext_cap = raw_cap;
  }

  // 仅设置 CMP 工作区
  void setCmpScratch(uint8_t *cmp, size_t cmp_cap) {
    m_cmp_ext = cmp;
    m_cmp_ext_cap = cmp_cap;
  }

  // 清除调用者工作区。
  void clearScratch() {
    m_raw_ext = nullptr;
    m_raw_ext_cap = 0;
    m_cmp_ext = nullptr;
    m_cmp_ext_cap = 0;
  }

  struct ScratchView {
    uint8_t *raw;
    size_t raw_cap;
    uint8_t *cmp;
    size_t cmp_cap;
  };
  ScratchView scratch() const {
    return ScratchView{m_raw_ext, m_raw_ext_cap, m_cmp_ext, m_cmp_ext_cap};
  }

  // QR 使用 Base45 和有界帧；压缩后端的资源消耗独立审计。
  bool protoToQr(const ProtoMessage &proto, Buffer &out) {
    Buffer raw = makeRawBuffer_();
    Buffer cmp = makeCmpBuffer_();
    return m_codec.protoToQrFixed(proto, out, raw, cmp);
  }

  bool qrToProto(ConstBuffer inBase45, ProtoMessage &outProto) {
    Buffer cmp = makeCmpBuffer_();
    Buffer raw = makeRawBuffer_();
    return m_codec.qrToProtoFixed(inBase45, outProto, cmp, raw);
  }

  // Card (binary) fixed buffers
  bool protoToCard(const ProtoMessage &proto, Buffer &out) {
    Buffer raw = makeRawBuffer_();
    Buffer cmp = makeCmpBuffer_();
    return m_codec.protoToCardFixed(proto, out, raw, cmp);
  }

  bool cardToProto(ConstBuffer inCard, ProtoMessage &outProto) {
    Buffer raw = makeRawBuffer_();
    return m_codec.cardToProtoFixed(inCard, outProto, raw);
  }

  pkg::PkgCodec::Err lastError() const { return m_codec.lastError(); }

private:
  Buffer makeRawBuffer_() { return Buffer{m_raw_ext, 0u, m_raw_ext_cap}; }

  Buffer makeCmpBuffer_() { return Buffer{m_cmp_ext, 0u, m_cmp_ext_cap}; }

private:
  McuBackend m_default;
  IBackend &m_backend;
  pkg::PkgCodec m_codec;

  // 外部提供的工作区（可映射到 RAM_D1 等特定区域）
  uint8_t *m_raw_ext;
  size_t m_raw_ext_cap;
  uint8_t *m_cmp_ext;
  size_t m_cmp_ext_cap;
};

#if !defined(PB_PROTO_HEADER_VERSION)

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
    const std::string payload(reinterpret_cast<const char *>(inBase45.data()),
                              inBase45.size());
    if (!m_codec.qrToProto(payload, proto))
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

#endif

} // namespace item_io

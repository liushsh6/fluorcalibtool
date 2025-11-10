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

#ifdef QT_CORE_LIB
#include "QxOrmAdapter.hpp"
#include <QByteArray>
#include <QVector>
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

  // ============ 新增：设置/查询/恢复外部静态空间 ============

  // 一次性设置 RAW/CMP 两个工作区（放在 RAM_D1 等任意位置）
  // raw/cmp 可以传 nullptr 表示对应方向继续用默认的内部 static 缓冲。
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

  // 恢复为默认（使用函数内 static 缓冲 + ITEM_IO_SCRATCH_* 宏）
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

  // ===================== 编解码接口（保持不变） =====================

  // QR (base45) with 3-byte header, fixed buffers only (no heap)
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
  // 选择外部或内部默认 RAW 缓冲
  Buffer makeRawBuffer_() { return Buffer{m_raw_ext, 0u, m_raw_ext_cap}; }

  // 选择外部或内部默认 CMP 缓冲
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

#ifdef QT_CORE_LIB

class QtPackage {
public:
  explicit QtPackage(IBackend *custom = nullptr)
      : m_backend(custom ? *custom : m_default), m_codec(m_backend) {}

  // Item/Fits <-> Proto
  bool toProto(const ItemPtr &item, const QVector<FittingPtr> &fits,
               ProtoMessage &proto) {
    QxOrmAdapter a;
    return a.itemWithFittingsToProto(item, fits, proto);
  }
  bool fromProto(const ProtoMessage &proto, ItemPtr &item,
                 QVector<FittingPtr> &fits) {
    QxOrmAdapter a;
    return a.fromProto(proto, item, fits);
  }

  // QR bytes (base45)
  bool toQrBytes(const ItemPtr &item, const QVector<FittingPtr> &fits,
                 QByteArray &out) {
    ProtoMessage proto;
    if (!toProto(item, fits, proto))
      return false;
    const std::string payload = m_codec.protoToQr(proto);
    if (m_codec.lastError() != pkg::PkgCodec::Err::Ok)
      return false;
    out = QByteArray(payload.data(), static_cast<int>(payload.size()));
    return true;
  }
  bool fromQrBytes(const QByteArray &inBase45, ItemPtr &item,
                   QVector<FittingPtr> &fits) {
    ProtoMessage proto;
    const std::string payload(inBase45.constData(),
                              static_cast<size_t>(inBase45.size()));
    if (!m_codec.qrToProto(payload, proto))
      return false;
    return fromProto(proto, item, fits);
  }

  // Card bytes (binary frame)
  bool toCardBytes(const ItemPtr &item, const QVector<FittingPtr> &fits,
                   QByteArray &out) {
    ProtoMessage proto;
    if (!toProto(item, fits, proto))
      return false;
    const std::vector<uint8_t> frame = m_codec.protoToCard(proto);
    if (m_codec.lastError() != pkg::PkgCodec::Err::Ok)
      return false;
    out = QByteArray(reinterpret_cast<const char *>(frame.data()),
                     static_cast<int>(frame.size()));
    return true;
  }
  bool fromCardBytes(const QByteArray &in, ItemPtr &item,
                     QVector<FittingPtr> &fits) {
    ProtoMessage proto;
    ConstBuffer buffer{reinterpret_cast<const uint8_t *>(in.constData()),
                       static_cast<size_t>(in.size())};
    if (!m_codec.cardToProto(buffer, proto))
      return false;
    return fromProto(proto, item, fits);
  }

private:
  PcBackend m_default;
  IBackend &m_backend;
  pkg::PkgCodec m_codec;
};

#endif

} // namespace item_io

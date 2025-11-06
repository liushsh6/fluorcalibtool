// QtPackage.h
#pragma once
#include "Backend.h"
#include "PackageCommon.hpp"

#ifdef QT_CORE_LIB
#include "../Po/FittingPo.h"
#include "../Po/ItemPo.h"
#include "DefaultBackend.hpp" // PC/Qt 默认后端（google::protobuf）
#include <QByteArray>
#include <QVector>
#include <cstring>
#include <vector>

namespace item_io {

namespace detail {
inline ConstBuffer as_cbuf(const QByteArray &ba) {
  return {reinterpret_cast<const uint8_t *>(ba.constData()), size_t(ba.size())};
}
inline Buffer as_buf(QByteArray &ba) {
  return {reinterpret_cast<uint8_t *>(ba.data()), size_t(ba.size()),
          size_t(ba.size())};
}
} // namespace detail

class QtPackage {
public:
  explicit QtPackage(Backend *custom = nullptr)
      : m_backend(custom ? *custom : m_default) {}

  // ---------- 3) Item/Fits <-> Proto ----------
  bool toProto(const ItemPtr &item, const QVector<FittingPtr> &fits,
               ProtoMessage &proto) {
    return m_backend.itemWithFittingsToProto(item, fits, proto);
  }
  bool fromProto(const ProtoMessage &proto, ItemPtr &item,
                 QVector<FittingPtr> &fits) {
    return m_backend.protoToItemWithFittings(proto, item, fits);
  }

  // ---------- 1) Item/Fits -> QByteArray (QR: base45) ----------
  // out 为 base45 文本字节（可直接喂给二维码）
  bool toQrBytes(const ItemPtr &item, const QVector<FittingPtr> &fits,
                 QByteArray &out) {
    ProtoMessage proto;
    if (!toProto(item, fits, proto))
      return false;

    // serialize -> compress -> encode(base45)
    // 1) 序列化
    Buffer tmp{nullptr, 0, 0};
    if (!m_backend.serializeProto(proto, tmp) && tmp.size == 0)
      return false;
    std::vector<uint8_t> raw(tmp.size);
    Buffer rawBuf{raw.data(), 0, raw.size()};
    if (!m_backend.serializeProto(proto, rawBuf))
      return false;

    // 2) 压缩（先探测长度，再实际写出）
    Buffer compProbe{nullptr, 0, 0};
    m_backend.compress({raw.data(), rawBuf.size}, compProbe);
    QByteArray comp(int(compProbe.size), Qt::Uninitialized);
    Buffer compBuf = detail::as_buf(comp);
    if (!m_backend.compress({raw.data(), rawBuf.size}, compBuf))
      return false;

    // 3) base45 编码
    Buffer encProbe{nullptr, 0, 0};
    m_backend.encode(detail::as_cbuf(comp), encProbe);
    out.resize(int(encProbe.size));
    Buffer encBuf = detail::as_buf(out);
    return m_backend.encode(detail::as_cbuf(comp), encBuf);
  }

  // ---------- 1) QByteArray (QR: base45) -> Item/Fits ----------
  bool fromQrBytes(const QByteArray &inBase45, ItemPtr &item,
                   QVector<FittingPtr> &fits) {
    // decode -> decompress -> deserialize
    Buffer decProbe{nullptr, 0, 0};
    m_backend.decode(detail::as_cbuf(inBase45), decProbe);
    QByteArray comp(int(decProbe.size), Qt::Uninitialized);
    Buffer compBuf = detail::as_buf(comp);
    if (!m_backend.decode(detail::as_cbuf(inBase45), compBuf))
      return false;

    Buffer decompProbe{nullptr, 0, 0};
    m_backend.decompress(detail::as_cbuf(comp), decompProbe);
    QByteArray raw(int(decompProbe.size), Qt::Uninitialized);
    Buffer rawBuf = detail::as_buf(raw);
    if (!m_backend.decompress(detail::as_cbuf(comp), rawBuf))
      return false;

    ProtoMessage proto;
    if (!m_backend.deserializeProto(detail::as_cbuf(raw), proto))
      return false;
    return fromProto(proto, item, fits);
  }

  // ---------- 2) Item/Fits -> QByteArray（卡：不带 base45） ----------
  // 格式：[uint32_le rawSize][compressed...]
  bool toCardBytes(const ItemPtr &item, const QVector<FittingPtr> &fits,
                   QByteArray &out) {
    ProtoMessage proto;
    if (!toProto(item, fits, proto))
      return false;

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

    out.resize(int(4 + cProbe.size));
    uint8_t *p = reinterpret_cast<uint8_t *>(out.data());
    pkg::write_le32(p, static_cast<uint32_t>(rawBuf.size));
    Buffer compOut{p + 4, 0, size_t(out.size() - 4)};
    return m_backend.compress({raw.data(), rawBuf.size}, compOut);
  }

  // ---------- 2) QByteArray（卡：不带 base45） -> Item/Fits ----------
  bool fromCardBytes(const QByteArray &in, ItemPtr &item,
                     QVector<FittingPtr> &fits) {
    if (in.size() < 4)
      return false;
    const uint8_t *p = reinterpret_cast<const uint8_t *>(in.constData());
    const uint32_t rawSize = pkg::read_le32(p);
    ConstBuffer comp{p + 4, size_t(in.size() - 4)};

    QByteArray raw(int(rawSize), Qt::Uninitialized);
    Buffer rawBuf = detail::as_buf(raw);
    if (!m_backend.decompress(comp, rawBuf))
      return false;

    ProtoMessage proto;
    if (!m_backend.deserializeProto(detail::as_cbuf(raw), proto))
      return false;
    return fromProto(proto, item, fits);
  }

private:
  DefaultBackend m_default; // Qt 侧默认 GPB 后端
  Backend &m_backend;
};

} // namespace item_io
#endif // QT_CORE_LIB

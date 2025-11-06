#pragma once
#include "Backends.hpp"
#include "PkgCodec.hpp"
#include "QxOrmAdapter.hpp"

#ifdef QT_CORE_LIB
#include <QByteArray>
#include <QVector>
#include <string>
#include <string_view>
#include <vector>

namespace item_io {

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
    if (!m_codec.qrToProto(
            std::string_view(inBase45.constData(),
                             static_cast<size_t>(inBase45.size())),
            proto))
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

} // namespace item_io
#endif // QT_CORE_LIB

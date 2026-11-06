#include "ItemPackageCodec.h"
#include "ItemProtoMapper.h"
#include "Package.hpp"
#include "database/calibfit/core/ItemLimits.hpp"
namespace {
bool fail(QString *e, const QString &s) {
  if (e)
    *e = s;
  return false;
}
bool sizeError(QString *e, qsizetype actual, qsizetype capacity) {
  return fail(e, QStringLiteral("Payload size %1 exceeds available capacity %2")
                     .arg(actual)
                     .arg(capacity));
}
} // namespace
bool ItemPackageCodec::encodeQr(const ItemPo &d, QByteArray &out, QString *e) {
  fluor::ItemPackage p;
  if (!ItemProtoMapper::toProto(d, p, e))
    return false;
  item_io::PcPackage codec;
  std::vector<uint8_t> b;
  if (!codec.protoToQrBytes(p, b))
    return fail(e, "QR encoding failed");
  if (b.size() > calibfit::ItemLimits::max_qr_chars)
    return sizeError(e, qsizetype(b.size()),
                     calibfit::ItemLimits::max_qr_chars);
  out = QByteArray(reinterpret_cast<const char *>(b.data()), int(b.size()));
  if (e)
    e->clear();
  return true;
}
bool ItemPackageCodec::decodeQr(const QByteArray &in, ItemPo &out, QString *e) {
  if (size_t(in.size()) > calibfit::ItemLimits::max_qr_chars)
    return sizeError(e, in.size(), calibfit::ItemLimits::max_qr_chars);
  item_io::PcPackage codec;
  fluor::ItemPackage p;
  const auto *b = reinterpret_cast<const uint8_t *>(in.constData());
  if (!codec.qrBytesToProto({b, b + in.size()}, p))
    return fail(e, "Invalid V2 QR package");
  return ItemProtoMapper::fromProto(p, out, e);
}
bool ItemPackageCodec::encodeCard(const ItemPo &d, qsizetype capacity,
                                  QByteArray &out, QString *e) {
  fluor::ItemPackage p;
  if (!ItemProtoMapper::toProto(d, p, e))
    return false;
  item_io::PcPackage codec;
  std::vector<uint8_t> b;
  if (!codec.protoToCardBytes(p, b))
    return fail(e, "Card encoding failed");
  if (capacity < 6 || qsizetype(b.size()) > capacity - 6)
    return sizeError(e, qsizetype(b.size()) + 6, capacity);
  out = QByteArray(reinterpret_cast<const char *>(b.data()), int(b.size()));
  if (e)
    e->clear();
  return true;
}
bool ItemPackageCodec::decodeCard(const QByteArray &in, ItemPo &out,
                                  QString *e) {
  item_io::PcPackage codec;
  fluor::ItemPackage p;
  const auto *b = reinterpret_cast<const uint8_t *>(in.constData());
  if (!codec.cardBytesToProto({b, b + in.size()}, p))
    return fail(e, "Invalid V2 card package");
  return ItemProtoMapper::fromProto(p, out, e);
}

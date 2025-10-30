#ifndef DATABASE_CODEC_ITEMPACKAGECODEC_H
#define DATABASE_CODEC_ITEMPACKAGECODEC_H

#include <cstddef>
#include <cstdint>
#include <string>

#include "package.pb.h"

#ifdef QT_CORE_LIB
#include "../Po/FittingPo.h"
#include "../Po/ItemPo.h"
#include <QVector>
#endif // QT_CORE_LIB

namespace item_io {

// === QR 3-byte length header ===
constexpr uint8_t kQrHdrMagic = 0x71; // 'q'，任取一个不与 zlib 头0x78冲突的值

inline void write_be16(uint8_t *p, uint16_t v) {
  p[0] = static_cast<uint8_t>((v >> 8) & 0xFF);
  p[1] = static_cast<uint8_t>(v & 0xFF);
}

inline uint16_t read_be16(const uint8_t *p) {
  return static_cast<uint16_t>((uint16_t(p[0]) << 8) | uint16_t(p[1]));
}

class ItemPackageCodec {
public:
  using ProtoMessage = fluor::ItemPackage;

  struct ConstBuffer {
    const uint8_t *data = nullptr;
    size_t size = 0;
  };

  struct Buffer {
    uint8_t *data = nullptr;
    size_t size = 0;
    size_t capacity = 0;
  };

  struct CardPayload {
    uint32_t rawSize = 0;
    std::string compressed;
  };

  class Backend {
  public:
    virtual ~Backend() = default;
    virtual bool serializeProto(const ProtoMessage &proto, Buffer &out) = 0;
    virtual bool deserializeProto(ConstBuffer in, ProtoMessage &proto) = 0;
    virtual bool compress(ConstBuffer in, Buffer &out) = 0;
    virtual bool decompress(ConstBuffer in, Buffer &out) = 0;
    virtual bool encode(ConstBuffer in, Buffer &out) = 0;
    virtual bool decode(ConstBuffer in, Buffer &out) = 0;
#ifdef QT_CORE_LIB
    virtual bool itemToProto(const ItemPtr &item, ProtoMessage &proto) = 0;
    virtual bool attachFittings(ProtoMessage &proto,
                                const QVector<FittingPtr> &fittings) = 0;
    virtual bool protoToItem(const ProtoMessage &proto, ItemPtr &item) = 0;
#endif // QT_CORE_LIB
  };

  static void setBackend(Backend *backend);
  static Backend &backend();

  static bool protoToCard(const ProtoMessage &proto, Buffer &cardOut,
                          uint32_t &rawSize, Buffer &protoBuf,
                          Buffer &compressedBuf);
  static bool cardToProto(uint32_t rawSize, ConstBuffer cardData,
                          ProtoMessage &proto, Buffer &protoBuf);

  static bool protoToQr(const ProtoMessage &proto, Buffer &qrOut,
                        Buffer &protoBuf, Buffer &compressedBuf);
  static bool qrToProto(ConstBuffer qrPayload, ProtoMessage &proto,
                        Buffer &compressedBuf, Buffer &protoBuf);

  static std::string protoToQr(const ProtoMessage &proto);
  static ProtoMessage qrToProto(const std::string &base45Payload);

  static CardPayload protoToCard(const ProtoMessage &proto);
  static ProtoMessage cardToProto(uint32_t rawSize,
                                  const std::string &compressed);

#ifdef QT_CORE_LIB
  static ProtoMessage itemToProto(const ItemPtr &item);
  static ItemPtr protoToItem(const ProtoMessage &proto);
  static bool protoToItem(const ProtoMessage &proto, ItemPtr &item,
                          QVector<FittingPtr> &fittings);
  static bool itemToCard(const ItemPtr &item, Buffer &cardOut,
                         uint32_t &rawSize, Buffer &protoBuf,
                         Buffer &compressedBuf);
  static bool cardToItem(uint32_t rawSize, ConstBuffer cardData, ItemPtr &item,
                         Buffer &protoBuf);
  static std::string itemToQrPayload(const ItemPtr &item,
                                     const QVector<FittingPtr> &fittings);
  static ItemPtr qrPayloadToItem(const std::string &base45Payload);
  static bool qrPayloadToItem(const std::string &base45Payload, ItemPtr &item,
                              QVector<FittingPtr> &fittings);
#endif // QT_CORE_LIB
};

} // namespace item_io

#endif // DATABASE_CODEC_ITEMPACKAGECODEC_H

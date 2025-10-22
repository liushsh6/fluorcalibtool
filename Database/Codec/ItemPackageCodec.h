#ifndef DATABASE_CODEC_ITEMPACKAGECODEC_H
#define DATABASE_CODEC_ITEMPACKAGECODEC_H

#include <cstddef>
#include <cstdint>
#include <string>

#include "package.pb.h"

#ifdef QT_CORE_LIB
#include "../Po/ItemPo.h"
#endif  // QT_CORE_LIB

namespace item_io {

class ItemPackageCodec {
 public:
  using ProtoMessage = fluor::ItemPackage;

  struct ConstBuffer {
    const uint8_t* data = nullptr;
    size_t size = 0;
  };

  struct Buffer {
    uint8_t* data = nullptr;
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
    virtual bool serializeProto(const ProtoMessage& proto, Buffer& out) = 0;
    virtual bool deserializeProto(ConstBuffer in, ProtoMessage& proto) = 0;
    virtual bool compress(ConstBuffer in, Buffer& out) = 0;
    virtual bool decompress(ConstBuffer in, Buffer& out) = 0;
    virtual bool encode(ConstBuffer in, Buffer& out) = 0;
    virtual bool decode(ConstBuffer in, Buffer& out) = 0;
#ifdef QT_CORE_LIB
    virtual bool itemToProto(const ItemPtr& item, ProtoMessage& proto) = 0;
    virtual bool protoToItem(const ProtoMessage& proto, ItemPtr& item) = 0;
#endif  // QT_CORE_LIB
  };

  static void setBackend(Backend* backend);
  static Backend& backend();

  // Example usage on PC (default backend already set):
  //   auto proto = ItemPackageCodec::itemToProto(itemPtr);
  //   std::string qr = ItemPackageCodec::protoToQr(proto);
  //
  // Example usage on MCU with custom backend (nanopb + miniz):
  //   static NanopbBackend s_backend;
  //   ItemPackageCodec::setBackend(&s_backend);
  //   Buffer protoBuf{protoStorage, 0, sizeof(protoStorage)};
  //   Buffer tmpBuf{tmpStorage, 0, sizeof(tmpStorage)};
  //   Buffer qrBuf{qrStorage, 0, sizeof(qrStorage)};
  //   ProtoMessage proto;
  //   s_backend.itemToProto(itemPtr, proto);
  //   ItemPackageCodec::protoToQr(proto, qrBuf, protoBuf, tmpBuf);

  static bool protoToCard(const ProtoMessage& proto, Buffer& cardOut,
                          uint32_t& rawSize, Buffer& protoBuf,
                          Buffer& compressedBuf);
  static bool cardToProto(uint32_t rawSize, ConstBuffer cardData,
                          ProtoMessage& proto, Buffer& protoBuf);

  static bool protoToQr(const ProtoMessage& proto, Buffer& qrOut,
                        Buffer& protoBuf, Buffer& compressedBuf);
  static bool qrToProto(ConstBuffer qrPayload, ProtoMessage& proto,
                        Buffer& compressedBuf, Buffer& protoBuf);

  static std::string protoToQr(const ProtoMessage& proto);
  static ProtoMessage qrToProto(const std::string& base45Payload);

  static CardPayload protoToCard(const ProtoMessage& proto);
  static ProtoMessage cardToProto(uint32_t rawSize,
                                  const std::string& compressed);

#ifdef QT_CORE_LIB
  static ProtoMessage itemToProto(const ItemPtr& item);
  static ItemPtr protoToItem(const ProtoMessage& proto);
  static bool itemToCard(const ItemPtr& item, Buffer& cardOut,
                         uint32_t& rawSize, Buffer& protoBuf,
                         Buffer& compressedBuf);
  static bool cardToItem(uint32_t rawSize, ConstBuffer cardData, ItemPtr& item,
                         Buffer& protoBuf);
  static std::string itemToQrPayload(const ItemPtr& item);
  static ItemPtr qrPayloadToItem(const std::string& base45Payload);
#endif  // QT_CORE_LIB
};

}  // namespace item_io

#endif  // DATABASE_CODEC_ITEMPACKAGECODEC_H

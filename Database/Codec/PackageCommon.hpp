// PackageCommon.hpp
#pragma once
#include "Backend.h"
#include <cstring>
#include <vector>

namespace item_io {
namespace pkg {

// 与旧实现保持一致的 QR 3-byte 帧头（magic + BE16 原始proto长度）
constexpr uint8_t kQrHdrMagic = 0x71; // 不与 zlib 0x78 冲突的值。源自旧实现。

inline void write_be16(uint8_t *p, uint16_t v) {
  p[0] = static_cast<uint8_t>((v >> 8) & 0xFF);
  p[1] = static_cast<uint8_t>(v & 0xFF);
}
inline uint16_t read_be16(const uint8_t *p) {
  return static_cast<uint16_t>((uint16_t(p[0]) << 8) | uint16_t(p[1]));
}

inline bool copyToBuffer(ConstBuffer src, Buffer &dest) {
  dest.size = src.size;
  if (src.size == 0)
    return true;
  if (!dest.data || dest.capacity < src.size)
    return false;
  if (dest.data != src.data)
    std::memmove(dest.data, src.data, src.size);
  return true;
}

// ===== 核心管线：均以 Backend& 为唯一依赖 =====

inline bool protoToCardImpl(Backend &b, const ProtoMessage &proto,
                            Buffer &cardOut, uint32_t &rawSize,
                            Buffer &protoBuf, Buffer &compressedBuf) {
  if (!b.serializeProto(proto, protoBuf))
    return false;
  rawSize = static_cast<uint32_t>(protoBuf.size);
  if (!b.compress({protoBuf.data, protoBuf.size}, compressedBuf))
    return false;
  return copyToBuffer({compressedBuf.data, compressedBuf.size}, cardOut);
}

inline bool cardToProtoImpl(Backend &b, uint32_t rawSize, ConstBuffer cardData,
                            ProtoMessage &proto, Buffer &protoBuf) {
  if (rawSize == 0) {
    protoBuf.size = 0;
  } else {
    protoBuf.size = rawSize;
    if (!protoBuf.data || protoBuf.capacity < rawSize)
      return false;
  }
  if (!b.decompress(cardData, protoBuf))
    return false;
  return b.deserializeProto({protoBuf.data, protoBuf.size}, proto);
}

inline bool protoToQrImpl(Backend &b, const ProtoMessage &proto, Buffer &qrOut,
                          Buffer &protoBuf, Buffer &compressedBuf) {
  if (!b.serializeProto(proto, protoBuf))
    return false;
  if (!b.compress({protoBuf.data, protoBuf.size}, compressedBuf))
    return false;

  ConstBuffer toEncode{compressedBuf.data, compressedBuf.size};
  std::vector<uint8_t> framed;
  if (protoBuf.size <= 0xFFFF) {
    framed.resize(compressedBuf.size + 3);
    framed[0] = kQrHdrMagic;
    write_be16(&framed[1], static_cast<uint16_t>(protoBuf.size));
    std::memcpy(framed.data() + 3, compressedBuf.data, compressedBuf.size);
    toEncode = {framed.data(), framed.size()};
  }
  return b.encode(toEncode, qrOut);
}

inline bool qrToProtoImpl(Backend &b, ConstBuffer qrPayload,
                          ProtoMessage &proto, Buffer &compressedBuf,
                          Buffer &protoBuf) {
  if (!b.decode(qrPayload, compressedBuf))
    return false;

  ConstBuffer decoded{compressedBuf.data, compressedBuf.size};
  size_t offset = 0;
  uint32_t rawLen = 0;
  if (decoded.size >= 3 && decoded.data[0] == kQrHdrMagic) {
    rawLen = read_be16(decoded.data + 1);
    offset = 3;
    if (protoBuf.data) {
      if (protoBuf.capacity < rawLen)
        return false;
      protoBuf.size = rawLen;
    }
  }
  if (!b.decompress({decoded.data + offset, decoded.size - offset}, protoBuf))
    return false;
  return b.deserializeProto({protoBuf.data, protoBuf.size}, proto);
}

inline std::string protoToQrImpl(Backend &b, const ProtoMessage &proto) {
  // serialize
  std::vector<uint8_t> protoStorage;
  Buffer protoBuf{nullptr, 0, 0};
  while (!b.serializeProto(proto, protoBuf)) {
    if (protoBuf.size == 0)
      ITEM_CODEC_THROW("serializeProto failed");
    protoStorage.resize(protoBuf.size);
    protoBuf.data = protoStorage.data();
    protoBuf.capacity = protoStorage.size();
  }
  protoStorage.resize(protoBuf.size);
  protoBuf.data = protoStorage.data();

  // compress
  std::vector<uint8_t> cmpStorage;
  Buffer cmp{nullptr, 0, 0};
  while (!b.compress({protoBuf.data, protoBuf.size}, cmp)) {
    if (cmp.size == 0)
      ITEM_CODEC_THROW("compress failed");
    cmpStorage.resize(cmp.size);
    cmp.data = cmpStorage.data();
    cmp.capacity = cmpStorage.size();
  }
  cmpStorage.resize(cmp.size);

  // frame (opt)
  ConstBuffer toEncode{cmpStorage.data(), cmp.size};
  std::vector<uint8_t> framedStorage;
  if (protoBuf.size <= 0xFFFF) {
    framedStorage.resize(cmp.size + 3);
    framedStorage[0] = kQrHdrMagic;
    write_be16(&framedStorage[1], static_cast<uint16_t>(protoBuf.size));
    std::memcpy(framedStorage.data() + 3, cmpStorage.data(), cmp.size);
    toEncode = {framedStorage.data(), framedStorage.size()};
  }

  // base45 encode
  std::vector<uint8_t> encStorage;
  Buffer enc{nullptr, 0, 0};
  while (!b.encode(toEncode, enc)) {
    if (enc.size == 0)
      ITEM_CODEC_THROW("encode failed");
    encStorage.resize(enc.size);
    enc.data = encStorage.data();
    enc.capacity = encStorage.size();
  }
  std::string out(enc.size, '\0');
  if (enc.size)
    std::memcpy(out.data(), enc.data, enc.size);
  return out;
}

inline ProtoMessage qrToProtoImpl(Backend &b,
                                  const std::string &base45Payload) {
  // decode base45 -> compressed
  std::vector<uint8_t> cmpStorage;
  Buffer cmp{nullptr, 0, 0};
  ConstBuffer encoded{reinterpret_cast<const uint8_t *>(base45Payload.data()),
                      base45Payload.size()};
  while (!b.decode(encoded, cmp)) {
    if (cmp.size == 0)
      ITEM_CODEC_THROW("decode failed");
    cmpStorage.resize(cmp.size);
    cmp.data = cmpStorage.data();
    cmp.capacity = cmpStorage.size();
  }
  cmpStorage.resize(cmp.size);

  // check frame header
  ConstBuffer decoded{cmpStorage.data(), cmpStorage.size()};
  size_t offset = 0;
  uint32_t rawLen = 0;
  if (decoded.size >= 3 && decoded.data[0] == kQrHdrMagic) {
    rawLen = read_be16(decoded.data + 1);
    offset = 3;
  }

  // decompress -> proto
  std::vector<uint8_t> protoStorage;
  Buffer protoBuf{nullptr, 0, 0};
  if (offset == 3 && rawLen > 0) {
    protoStorage.resize(rawLen);
    protoBuf.data = protoStorage.data();
    protoBuf.capacity = protoStorage.size();
    protoBuf.size = rawLen;
    if (!b.decompress({decoded.data + offset, decoded.size - offset}, protoBuf))
      ITEM_CODEC_THROW("decompress failed");
  } else {
    while (!b.decompress(decoded, protoBuf)) {
      if (protoBuf.size == 0)
        ITEM_CODEC_THROW("decompress failed");
      protoStorage.resize(protoBuf.size);
      protoBuf.data = protoStorage.data();
      protoBuf.capacity = protoStorage.size();
    }
    protoStorage.resize(protoBuf.size);
    protoBuf.data = protoStorage.data();
  }

  ProtoMessage proto{};
  if (!b.deserializeProto({protoBuf.data, protoBuf.size}, proto))
    ITEM_CODEC_THROW("parse protobuf failed");
  return proto;
}

inline CardPayload protoToCardImpl(Backend &b, const ProtoMessage &proto) {
  // serialize
  std::vector<uint8_t> protoStorage;
  Buffer protoBuf{nullptr, 0, 0};
  while (!b.serializeProto(proto, protoBuf)) {
    if (protoBuf.size == 0)
      ITEM_CODEC_THROW("serializeProto failed");
    protoStorage.resize(protoBuf.size);
    protoBuf.data = protoStorage.data();
    protoBuf.capacity = protoStorage.size();
  }
  protoStorage.resize(protoBuf.size);

  // compress
  std::vector<uint8_t> cmpStorage;
  Buffer cmp{nullptr, 0, 0};
  while (!b.compress({protoBuf.data, protoBuf.size}, cmp)) {
    if (cmp.size == 0)
      ITEM_CODEC_THROW("compress failed");
    cmpStorage.resize(cmp.size);
    cmp.data = cmpStorage.data();
    cmp.capacity = cmpStorage.size();
  }
  cmpStorage.resize(cmp.size);

  CardPayload payload;
  payload.rawSize = static_cast<uint32_t>(protoBuf.size);
  payload.compressed.assign(reinterpret_cast<const char *>(cmpStorage.data()),
                            cmp.size);
  return payload;
}

inline ProtoMessage cardToProtoImpl(Backend &b, uint32_t rawSize,
                                    const std::string &compressed) {
  std::vector<uint8_t> protoStorage(rawSize);
  Buffer protoBuf{protoStorage.data(), 0, protoStorage.size()};
  ConstBuffer card{reinterpret_cast<const uint8_t *>(compressed.data()),
                   compressed.size()};
  while (!b.decompress(card, protoBuf)) {
    if (protoBuf.size == 0)
      ITEM_CODEC_THROW("decompress failed");
    protoStorage.resize(protoBuf.size);
    protoBuf.data = protoStorage.data();
    protoBuf.capacity = protoStorage.size();
  }
  protoStorage.resize(protoBuf.size);
  ProtoMessage proto{};
  if (!b.deserializeProto({protoBuf.data, protoBuf.size}, proto))
    ITEM_CODEC_THROW("parse protobuf failed");
  return proto;
}

#ifdef QT_CORE_LIB
// Qt 侧 item <-> proto 的拼装/拆解  —— 依赖 DefaultBackend 的实现
inline ProtoMessage itemToProtoImpl(Backend &b, const ItemPtr &item) {
  ProtoMessage proto;
  if (!b.itemToProto(item, proto))
    ITEM_CODEC_THROW("itemToProto backend failed");
  return proto;
}
inline bool protoToItemImpl(Backend &b, const ProtoMessage &proto,
                            ItemPtr &item, QVector<FittingPtr> &fittings) {
  return b.protoToItem(proto, item, fittings);
}
inline std::string itemToQrPayloadImpl(Backend &b, const ItemPtr &item,
                                       const QVector<FittingPtr> &fits) {
  ProtoMessage proto;
  if (!b.itemToProto(item, proto))
    ITEM_CODEC_THROW("itemToProto backend failed");
  if (!b.attachFittings(item, proto, fits))
    ITEM_CODEC_THROW("attachFittings backend failed");
  return protoToQrImpl(b, proto);
}
#endif // QT_CORE_LIB

} // namespace pkg
} // namespace item_io

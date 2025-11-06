// PackageCommon.hpp
#pragma once
#include "Backend.h"
#include <cstdint>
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

inline void write_le32(uint8_t *p, uint32_t v) {
  p[0] = static_cast<uint8_t>(v & 0xFF);
  p[1] = static_cast<uint8_t>((v >> 8) & 0xFF);
  p[2] = static_cast<uint8_t>((v >> 16) & 0xFF);
  p[3] = static_cast<uint8_t>((v >> 24) & 0xFF);
}

inline uint32_t read_le32(const uint8_t *p) {
  return (uint32_t(p[0])) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) |
         (uint32_t(p[3]) << 24);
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

template <typename AttemptFn>
inline void runWithDynamicBuffer(Buffer &buf, std::vector<uint8_t> &scratch,
                                 AttemptFn &&attempt, const char *errMsg) {
  while (!attempt()) {
    if (buf.size == 0)
      ITEM_CODEC_THROW(errMsg);
    scratch.resize(buf.size);
    buf.data = scratch.data();
    buf.capacity = scratch.size();
  }
  scratch.resize(buf.size);
  buf.data = scratch.data();
  buf.capacity = scratch.size();
}

inline ConstBuffer asConst(const Buffer &buf) {
  return {buf.data, buf.size};
}

inline std::string toString(const Buffer &buf) {
  std::string out(buf.size, '\0');
  if (buf.size)
    std::memcpy(out.data(), buf.data, buf.size);
  return out;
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
  runWithDynamicBuffer(
      protoBuf, protoStorage,
      [&]() { return b.serializeProto(proto, protoBuf); },
      "serializeProto failed");

  // compress
  std::vector<uint8_t> cmpStorage;
  Buffer cmp{nullptr, 0, 0};
  runWithDynamicBuffer(cmp, cmpStorage,
                       [&]() { return b.compress(asConst(protoBuf), cmp); },
                       "compress failed");

  // frame (opt)
  ConstBuffer toEncode = asConst(cmp);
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
  runWithDynamicBuffer(enc, encStorage,
                       [&]() { return b.encode(toEncode, enc); },
                       "encode failed");
  return toString(enc);
}

inline ProtoMessage qrToProtoImpl(Backend &b,
                                  const std::string &base45Payload) {
  // decode base45 -> compressed
  std::vector<uint8_t> cmpStorage;
  Buffer cmp{nullptr, 0, 0};
  ConstBuffer encoded{reinterpret_cast<const uint8_t *>(base45Payload.data()),
                      base45Payload.size()};
  runWithDynamicBuffer(
      cmp, cmpStorage, [&]() { return b.decode(encoded, cmp); },
      "decode failed");

  // check frame header
  ConstBuffer decoded = asConst(cmp);
  size_t offset = 0;
  uint32_t rawLen = 0;
  if (decoded.size >= 3 && decoded.data[0] == kQrHdrMagic) {
    rawLen = read_be16(decoded.data + 1);
    offset = 3;
  }

  // decompress -> proto
  std::vector<uint8_t> protoStorage;
  Buffer protoBuf{nullptr, 0, 0};
  if (rawLen > 0) {
    protoStorage.resize(rawLen);
    protoBuf.data = protoStorage.data();
    protoBuf.capacity = protoStorage.size();
  }
  ConstBuffer compressedBody{decoded.data + offset, decoded.size - offset};
  runWithDynamicBuffer(protoBuf, protoStorage,
                       [&]() { return b.decompress(compressedBody, protoBuf); },
                       "decompress failed");
  if (rawLen > 0 && protoBuf.size != rawLen)
    ITEM_CODEC_THROW("decompress length mismatch");

  ProtoMessage proto{};
  if (!b.deserializeProto(asConst(protoBuf), proto))
    ITEM_CODEC_THROW("parse protobuf failed");
  return proto;
}

inline CardPayload protoToCardImpl(Backend &b, const ProtoMessage &proto) {
  // serialize
  std::vector<uint8_t> protoStorage;
  Buffer protoBuf{nullptr, 0, 0};
  runWithDynamicBuffer(
      protoBuf, protoStorage,
      [&]() { return b.serializeProto(proto, protoBuf); },
      "serializeProto failed");

  // compress
  std::vector<uint8_t> cmpStorage;
  Buffer cmp{nullptr, 0, 0};
  runWithDynamicBuffer(cmp, cmpStorage,
                       [&]() { return b.compress(asConst(protoBuf), cmp); },
                       "compress failed");

  CardPayload payload;
  payload.rawSize = static_cast<uint32_t>(protoBuf.size);
  payload.compressed = toString(cmp);
  return payload;
}

inline ProtoMessage cardToProtoImpl(Backend &b, uint32_t rawSize,
                                    const std::string &compressed) {
  std::vector<uint8_t> protoStorage(rawSize);
  Buffer protoBuf{protoStorage.data(), 0, protoStorage.size()};
  ConstBuffer card{reinterpret_cast<const uint8_t *>(compressed.data()),
                   compressed.size()};
  runWithDynamicBuffer(
      protoBuf, protoStorage, [&]() { return b.decompress(card, protoBuf); },
      "decompress failed");
  ProtoMessage proto{};
  if (!b.deserializeProto(asConst(protoBuf), proto))
    ITEM_CODEC_THROW("parse protobuf failed");
  return proto;
}

#ifdef QT_CORE_LIB
// Qt 侧 item+fittings <-> proto 的拼装/拆解
inline ProtoMessage itemWithFittingsToProtoImpl(Backend &b,
                                                const ItemPtr &item,
                                                const QVector<FittingPtr> &fits) {
  ProtoMessage proto;
  if (!b.itemWithFittingsToProto(item, fits, proto))
    ITEM_CODEC_THROW("itemWithFittingsToProto backend failed");
  return proto;
}
inline bool protoToItemWithFittingsImpl(Backend &b, const ProtoMessage &proto,
                                        ItemPtr &item,
                                        QVector<FittingPtr> &fittings) {
  return b.protoToItemWithFittings(proto, item, fittings);
}
inline std::string itemWithFittingsToQrPayloadImpl(Backend &b,
                                                   const ItemPtr &item,
                                                   const QVector<FittingPtr> &fits) {
  ProtoMessage proto;
  if (!b.itemWithFittingsToProto(item, fits, proto))
    ITEM_CODEC_THROW("itemWithFittingsToProto backend failed");
  return protoToQrImpl(b, proto);
}
#endif // QT_CORE_LIB

} // namespace pkg
} // namespace item_io

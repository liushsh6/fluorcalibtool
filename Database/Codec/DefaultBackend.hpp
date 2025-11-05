#pragma once

#include "Backend.h"

#ifdef QT_CORE_LIB
#include <QByteArray>
#include <QDate>
#include <QSharedPointer>
#include <QString>
#include <QVector>

#include "../Po/FittPointPo.h"
#include "../Po/FittingPo.h"
#include "../Po/ItemPo.h"
#include "../Po/PeakPo.h"
#include "../Po/RangePo.h"
#include "../Po/SampTypePo.h"
#include "../Po/SubItemPo.h"
#include "Middle/Service/DataSrv.h"

#endif // QT_CORE_LIB

#if !defined(PB_PROTO_HEADER_VERSION)

namespace item_io {

class DefaultBackend : public Backend {
public:
  bool serializeProto(const ProtoMessage &proto, Buffer &out) override {
    std::string tmp;
    if (!proto.SerializeToString(&tmp)) {
      out.size = 0;
      return false;
    }
    out.size = tmp.size();
    if (tmp.empty())
      return true;
    if (!out.data || out.capacity < out.size)
      return false;
    std::memcpy(out.data, tmp.data(), out.size);
    return true;
  }

  bool deserializeProto(ConstBuffer in, ProtoMessage &proto) override {
    if (!in.data && in.size != 0)
      return false;
    return proto.ParseFromArray(in.data, static_cast<int>(in.size));
  }

  bool compress(ConstBuffer in, Buffer &out) override {
    uLong sourceLen = static_cast<uLong>(in.size);
    uLongf bound = compressBound(sourceLen);
    std::string compressed(bound, '\0');
    uLongf destLen = bound;
    int zres = compress2(reinterpret_cast<Bytef *>(&compressed[0]), &destLen,
                         reinterpret_cast<const Bytef *>(in.data), sourceLen,
                         Z_BEST_COMPRESSION);
    if (zres != Z_OK) {
      out.size = 0;
      return false;
    }
    compressed.resize(static_cast<size_t>(destLen));
    out.size = compressed.size();
    if (compressed.empty())
      return true;
    if (!out.data || out.capacity < out.size)
      return false;
    std::memcpy(out.data, compressed.data(), out.size);
    return true;
  }

  bool decompress(ConstBuffer in, Buffer &out) override {
    if (!in.data && in.size != 0) {
      out.size = 0;
      return false;
    }
    uLongf destLen =
        std::max<uLongf>(static_cast<uLongf>(in.size) * 3u, uLongf(64u));
    std::string decompressed(destLen, '\0');
    const Bytef *src = reinterpret_cast<const Bytef *>(in.data);
    while (true) {
      uLongf len = destLen;
      int res = uncompress(reinterpret_cast<Bytef *>(&decompressed[0]), &len,
                           src, static_cast<uLong>(in.size));
      if (res == Z_OK) {
        decompressed.resize(static_cast<size_t>(len));
        out.size = decompressed.size();
        if (decompressed.empty())
          return true;
        if (!out.data || out.capacity < out.size)
          return false;
        std::memcpy(out.data, decompressed.data(), out.size);
        return true;
      }
      if (res != Z_BUF_ERROR) {
        out.size = 0;
        return false;
      }
      destLen *= 2;
      decompressed.resize(static_cast<size_t>(destLen));
    }
  }

  bool encode(ConstBuffer in, Buffer &out) override {
    size_t maxLen = in.size * 3 + 1;
    if (maxLen < 4)
      maxLen = 4;
    std::string encoded(maxLen, '\0');
    size_t outLen = maxLen;
    int res = base45_encode(encoded.data(), &outLen,
                            reinterpret_cast<const unsigned char *>(in.data),
                            in.size);
    if (res != 0) {
      out.size = 0;
      return false;
    }
    encoded.resize(outLen);
    out.size = encoded.size();
    if (encoded.empty())
      return true;
    if (!out.data || out.capacity < out.size)
      return false;
    std::memcpy(out.data, encoded.data(), out.size);
    return true;
  }

  bool decode(ConstBuffer in, Buffer &out) override {
    size_t maxLen = in.size;
    std::string decoded(maxLen, '\0');
    size_t outLen = maxLen;
    int res =
        base45_decode(reinterpret_cast<unsigned char *>(&decoded[0]), &outLen,
                      reinterpret_cast<const char *>(in.data), in.size);
    if (res != 0) {
      out.size = 0;
      return false;
    }
    decoded.resize(outLen);
    out.size = decoded.size();
    if (decoded.empty())
      return true;
    if (!out.data || out.capacity < out.size)
      return false;
    std::memcpy(out.data, decoded.data(), out.size);
    return true;
  }

#ifdef QT_CORE_LIB
  bool itemToProto(const ItemPtr &item, ProtoMessage &proto) override;
  bool attachFittings(const ItemPtr &item, ProtoMessage &proto,
                      const QVector<FittingPtr> &fittings) override;
  bool protoToItem(const ProtoMessage &proto, ItemPtr &item, QVector<FittingPtr> &fittings) override;
#endif // QT_CORE_LIB
};

} // namespace item_io

#endif // !PB_PROTO_HEADER_VERSION
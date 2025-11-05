// NanopbBackend.hpp
#pragma once

#include "Backend.h"

extern "C" {
#include "base45.h"
#include "miniz.h" // 或者包含 miniz.c，对应 mz_compress / mz_uncompress
#include "pb.h"
#include "pb_decode.h"
#include "pb_encode.h"
}
#include <cstring>

namespace item_io {

class NanopbBackend : public Backend {
public:
  using PrepareDecodeFn = void (*)(ProtoMessage &, void *);

  // === Proto (nanopb) ===
  bool serializeProto(const ProtoMessage &proto, Buffer &out) override {
    if (!out.data || out.capacity == 0) {
      out.size = 0;
      return false;
    }
    pb_ostream_t stream = pb_ostream_from_buffer(out.data, out.capacity);
    if (!pb_encode(&stream, fluor_ItemPackage_fields, &proto)) {
      out.size = 0;
      return false;
    }
    out.size = stream.bytes_written;
    return true;
  }

  bool deserializeProto(ConstBuffer in, ProtoMessage &proto) override {
    std::memset(&proto, 0, sizeof(proto)); // nanopb 推荐初始化
    if (prepareDecode_) {
      prepareDecode_(proto, prepareCtx_);
    }
    pb_istream_t stream = pb_istream_from_buffer(in.data, in.size);
    if (!pb_decode(&stream, fluor_ItemPackage_fields, &proto)) {
      return false;
    }
    return true;
  }

  void setDecodePrepare(PrepareDecodeFn fn, void *ctx) {
    prepareDecode_ = fn;
    prepareCtx_ = ctx;
  }

  // === Compress (miniz) ===
  bool compress(ConstBuffer in, Buffer &out) override {
    if (!out.data || out.capacity == 0) {
      out.size = 0;
      return false;
    }
    mz_ulong dst_len = (mz_ulong)out.capacity;
    int r = mz_compress2(out.data, &dst_len, in.data, (mz_ulong)in.size,
                         MZ_UBER_COMPRESSION);
    if (r != MZ_OK) {
      out.size = 0;
      return false;
    }
    out.size = (size_t)dst_len;
    return true;
  }

  bool decompress(ConstBuffer in, Buffer &out) override {

    // 必须事先给足 out.capacity（可用 card.rawSize 或者你的估算）
    if (!out.data || out.capacity == 0) {
      out.size = 0;
      return false;
    }
    mz_ulong dst_len = (mz_ulong)out.capacity;
    int r = mz_uncompress(out.data, &dst_len, in.data, (mz_ulong)in.size);
    if (r != MZ_OK) {
      out.size = 0;
      return false;
    }
    out.size = (size_t)dst_len;
    return true;
  }

  // === Base45 ===
  bool encode(ConstBuffer in, Buffer &out) override {
    size_t outLen = out.capacity;
    if (!out.data || out.capacity == 0) {
      outLen = 0;
    }
    int res = base45_encode(reinterpret_cast<char *>(out.data), &outLen,
                            reinterpret_cast<const unsigned char *>(in.data),
                            in.size);
    if (res != 0) {
      out.size = 0;
      return false;
    }
    out.size = outLen;
    return true;
  }

  bool decode(ConstBuffer in, Buffer &out) override {
    size_t outLen = out.capacity;
    int res =
        base45_decode(reinterpret_cast<unsigned char *>(out.data), &outLen,
                      reinterpret_cast<const char *>(in.data), in.size);
    if (res != 0) {
      out.size = 0;
      return false;
    }
    out.size = outLen;
    return true;
  }

#ifdef QT_CORE_LIB
  // MCU 下通常不走 QT 对象互转；如需支持，按需实现
  bool itemToProto(const ItemPtr &item, ProtoMessage &proto) override {
    return false;
  }
  bool attachFittings(const ItemPtr &, ProtoMessage &,
                      const QVector<FittingPtr> &) override {
    return false;
  }
  bool protoToItem(const ProtoMessage &proto, ItemPtr &item,
                   QVector<FittingPtr> &) override {
    return false;
  }
#endif

private:
  PrepareDecodeFn prepareDecode_ = nullptr;
  void *prepareCtx_ = nullptr;
};

} // namespace item_io

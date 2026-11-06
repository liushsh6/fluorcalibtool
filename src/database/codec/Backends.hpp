#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>

// --- Proto model ---
// Same header name for both worlds in your project
#include "package.pb.h"

// --- Base45 ---
extern "C" {
#include "base45.h"
}

// --- zlib for PC ---
#if !defined(PB_PROTO_HEADER_VERSION)
#include <google/protobuf/message.h>
#include <zlib.h>
#else
// --- nanopb + miniz for MCU ---
extern "C" {
#include <miniz.h>
#include <pb.h>
#include <pb_decode.h>
#include <pb_encode.h>
}
#endif

namespace item_io {

// ---------------- Buffers ----------------
struct ConstBuffer {
  const uint8_t *data = nullptr;
  size_t size = 0;

  constexpr ConstBuffer() : data(nullptr), size(0) {}
  constexpr ConstBuffer(const uint8_t *d, std::size_t n) : data(d), size(n) {}
};
struct Buffer {
  uint8_t *data = nullptr;
  size_t size = 0;
  size_t capacity = 0;

  constexpr Buffer() : data(nullptr), size(0), capacity(0) {}
  constexpr Buffer(uint8_t *d, std::size_t n, std::size_t c)
      : data(d), size(n), capacity(c) {}
};

// ---------------- Proto alias ----------------
#if !defined(PB_PROTO_HEADER_VERSION)
using ProtoMessage = fluor::ItemPackage; // Google Protobuf class
#else
using ProtoMessage = fluor_ItemPackage; // nanopb struct
#endif

// =============================================================
// IBackend — single contract PkgCodec should depend on
// =============================================================
class IBackend {
public:
  virtual ~IBackend() = default;
  virtual bool serializeProto(const ProtoMessage &proto, Buffer &out) = 0;
  virtual bool deserializeProto(ConstBuffer in, ProtoMessage &proto) = 0;
  virtual bool compress(ConstBuffer in, Buffer &out) = 0;
  virtual bool decompress(ConstBuffer in, Buffer &out) = 0;
  virtual bool encode(ConstBuffer in, Buffer &out) = 0; // Base45
  virtual bool decode(ConstBuffer in, Buffer &out) = 0; // Base45
};

// =============================================================
// PcBackend — Google Protobuf + zlib + Base45
// =============================================================
class PcBackend final : public IBackend {
public:
  bool serializeProto(const ProtoMessage &proto, Buffer &out) override {
#if defined(PB_PROTO_HEADER_VERSION)
    (void)proto;
    (void)out;
    return false; // 防误用
#else
    if (!out.data || out.capacity == 0) {
      out.size = 0;
      return false;
    }
    const size_t need = static_cast<size_t>(proto.ByteSizeLong());
    if (need > out.capacity) {
      out.size = 0;
      return false;
    }
    if (!proto.SerializeToArray(out.data, static_cast<int>(need))) {
      out.size = 0;
      return false;
    }
    out.size = need;
    return true;
#endif
  }
  bool deserializeProto(ConstBuffer in, ProtoMessage &proto) override {
#if defined(PB_PROTO_HEADER_VERSION)
    (void)in;
    (void)proto;
    return false;
#else
    if (!in.data)
      return false;
    return proto.ParseFromArray(in.data, static_cast<int>(in.size));
#endif
  }
  bool compress(ConstBuffer in, Buffer &out) override {
#if defined(PB_PROTO_HEADER_VERSION)
    (void)in;
    (void)out;
    return false;
#else
    if (!in.data || !out.data)
      return false;
    uLongf destLen = static_cast<uLongf>(out.capacity);
    const int ret =
        ::compress2(out.data, &destLen, in.data, static_cast<uLong>(in.size),
                    Z_BEST_COMPRESSION);
    if (ret != Z_OK) {
      out.size = 0;
      return false;
    }
    out.size = static_cast<size_t>(destLen);
    return true;
#endif
  }
  bool decompress(ConstBuffer in, Buffer &out) override {
#if defined(PB_PROTO_HEADER_VERSION)
    (void)in;
    (void)out;
    return false;
#else
    if (!in.data || !out.data)
      return false;
    uLongf destLen = static_cast<uLongf>(out.capacity);
    const int ret =
        ::uncompress(out.data, &destLen, in.data, static_cast<uLong>(in.size));
    if (ret != Z_OK) {
      out.size = 0;
      return false;
    }
    out.size = static_cast<size_t>(destLen);
    return true;
#endif
  }
  bool encode(ConstBuffer in, Buffer &out) override {
    if (!in.data || !out.data)
      return false;
    size_t written = out.capacity;
    const int rc = base45_encode(reinterpret_cast<char *>(out.data), &written,
                                 in.data, in.size);
    if (rc != 0 || written > out.capacity) {
      out.size = 0;
      return false;
    }
    out.size = written;
    return true;
  }
  bool decode(ConstBuffer in, Buffer &out) override {
    if (!in.data || !out.data)
      return false;
    size_t written = out.capacity;
    const int rc = base45_decode(
        out.data, &written, reinterpret_cast<const char *>(in.data), in.size);
    if (rc != 0 || written > out.capacity) {
      out.size = 0;
      return false;
    }
    out.size = written;
    return true;
  }
};

// =============================================================
// McuBackend — nanopb + miniz + Base45
// =============================================================
class McuBackend final : public IBackend {
public:
  bool serializeProto(const ProtoMessage &proto, Buffer &out) override {
#if !defined(PB_PROTO_HEADER_VERSION)
    (void)proto;
    (void)out;
    return false;
#else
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
#endif
  }
  bool deserializeProto(ConstBuffer in, ProtoMessage &proto) override {
#if !defined(PB_PROTO_HEADER_VERSION)
    (void)in;
    (void)proto;
    return false;
#else
    if (!in.data)
      return false;
    std::memset(&proto, 0, sizeof(proto));
    pb_istream_t stream = pb_istream_from_buffer(in.data, in.size);
    return pb_decode(&stream, fluor_ItemPackage_fields, &proto);
#endif
  }
  bool compress(ConstBuffer in, Buffer &out) override {
#if !defined(PB_PROTO_HEADER_VERSION)
    (void)in;
    (void)out;
    return false;
#else
    if (!in.data || !out.data)
      return false;
    mz_ulong destLen = static_cast<mz_ulong>(out.capacity);
    const int ret =
        ::mz_compress2(out.data, &destLen, in.data,
                       static_cast<mz_ulong>(in.size), MZ_UBER_COMPRESSION);
    if (ret != MZ_OK) {
      out.size = 0;
      return false;
    }
    out.size = static_cast<size_t>(destLen);
    return true;
#endif
  }
  bool decompress(ConstBuffer in, Buffer &out) override {
#if !defined(PB_PROTO_HEADER_VERSION)
    (void)in;
    (void)out;
    return false;
#else
    if (!in.data || !out.data)
      return false;
    mz_ulong destLen = static_cast<mz_ulong>(out.capacity);
    const int ret = ::mz_uncompress(out.data, &destLen, in.data,
                                    static_cast<mz_ulong>(in.size));
    if (ret != MZ_OK) {
      out.size = 0;
      return false;
    }
    out.size = static_cast<size_t>(destLen);
    return true;
#endif
  }
  bool encode(ConstBuffer in, Buffer &out) override {
    if (!in.data || !out.data)
      return false;
    size_t written = out.capacity;
    const int rc = base45_encode(reinterpret_cast<char *>(out.data), &written,
                                 in.data, in.size);
    if (rc != 0 || written > out.capacity) {
      out.size = 0;
      return false;
    }
    out.size = written;
    return true;
  }
  bool decode(ConstBuffer in, Buffer &out) override {
    if (!in.data || !out.data)
      return false;
    size_t written = out.capacity;
    const int rc = base45_decode(
        out.data, &written, reinterpret_cast<const char *>(in.data), in.size);
    if (rc != 0 || written > out.capacity) {
      out.size = 0;
      return false;
    }
    out.size = written;
    return true;
  }
};

} // namespace item_io

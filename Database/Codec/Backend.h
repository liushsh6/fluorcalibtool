#pragma once

#include "package.pb.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

#if !defined(PB_PROTO_HEADER_VERSION)
#include <zlib.h>
#endif

extern "C" {
#include "base45.h"
}

#ifdef QT_CORE_LIB
#include "../Po/FittingPo.h"
#include "../Po/ItemPo.h"
#include <QVector>
#endif // QT_CORE_LIB

#if defined(PB_PROTO_HEADER_VERSION)
[[noreturn]] static void codec_panic() {
#if defined(__GNUC__)
  __builtin_trap();
#else
  while (true) {
  }
#endif
}
#define ITEM_CODEC_THROW(msg) codec_panic()
#else
#define ITEM_CODEC_THROW(msg) throw std::runtime_error(msg)
#endif

namespace item_io {

#if defined(PB_PROTO_HEADER_VERSION)
using ProtoMessage = fluor_ItemPackage;
#else
using ProtoMessage = fluor::ItemPackage;
#endif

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
  virtual bool itemWithFittingsToProto(const ItemPtr &item,
                                       const QVector<FittingPtr> &fittings,
                                       ProtoMessage &proto) = 0;
  virtual bool protoToItemWithFittings(const ProtoMessage &proto,
                                       ItemPtr &item,
                                       QVector<FittingPtr> &fittings) = 0;

#endif // QT_CORE_LIB
};

} // namespace item_io

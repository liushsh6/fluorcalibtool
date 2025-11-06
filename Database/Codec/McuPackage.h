#pragma once
#include "Backends.hpp"
#include "PkgCodec.hpp"
#include <cstddef>
#include <cstdint>

#ifndef ITEM_IO_SCRATCH_RAW_MAX
#define ITEM_IO_SCRATCH_RAW_MAX 8192
#endif
#ifndef ITEM_IO_SCRATCH_COMP_MAX
#define ITEM_IO_SCRATCH_COMP_MAX 8192
#endif

namespace item_io {

class McuPackage {
public:
  explicit McuPackage(IBackend *custom = nullptr)
      : m_backend(custom ? *custom : m_default), m_codec(m_backend) {}

  // QR (base45) with 3-byte header, fixed buffers only (no heap)
  bool protoToQr(const ProtoMessage &proto, Buffer &out) {
    static uint8_t RAW[ITEM_IO_SCRATCH_RAW_MAX];
    static uint8_t CMP[ITEM_IO_SCRATCH_COMP_MAX];
    Buffer raw{RAW, 0u, sizeof(RAW)};
    Buffer cmp{CMP, 0u, sizeof(CMP)};
    return m_codec.protoToQrFixed(proto, out, raw, cmp);
  }
  bool qrToProto(ConstBuffer inBase45, ProtoMessage &outProto) {
    static uint8_t CMP[ITEM_IO_SCRATCH_COMP_MAX];
    static uint8_t RAW[ITEM_IO_SCRATCH_RAW_MAX];
    Buffer cmp{CMP, 0u, sizeof(CMP)};
    Buffer raw{RAW, 0u, sizeof(RAW)};
    return m_codec.qrToProtoFixed(inBase45, outProto, cmp, raw);
  }

  // Card (binary) fixed buffers
  bool protoToCard(const ProtoMessage &proto, Buffer &out) {
    static uint8_t RAW[ITEM_IO_SCRATCH_RAW_MAX];
    static uint8_t CMP[ITEM_IO_SCRATCH_COMP_MAX];
    Buffer raw{RAW, 0u, sizeof(RAW)};
    Buffer cmp{CMP, 0u, sizeof(CMP)};
    return m_codec.protoToCardFixed(proto, out, raw, cmp);
  }
  bool cardToProto(ConstBuffer inCard, ProtoMessage &outProto) {
    static uint8_t RAW[ITEM_IO_SCRATCH_RAW_MAX];
    Buffer raw{RAW, 0u, sizeof(RAW)};
    return m_codec.cardToProtoFixed(inCard, outProto, raw);
  }

private:
  McuBackend m_default;
  IBackend &m_backend;
  pkg::PkgCodec m_codec;
};

} // namespace item_io

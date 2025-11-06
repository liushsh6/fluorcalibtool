// McuPackage.h
#pragma once
#include "Backend.h"
#include "PackageCommon.hpp"
#if defined(PB_PROTO_HEADER_VERSION)
#include "NanopbBackend.hpp" // MCU 默认 nanopb
#endif

#include <cstddef>
#include <cstdint>
#include <cstring>

#ifndef ITEM_IO_SCRATCH_RAW_MAX
#define ITEM_IO_SCRATCH_RAW_MAX 8192 // 原始Proto最大字节（可按需调大/调小）
#endif
#ifndef ITEM_IO_SCRATCH_COMP_MAX
#define ITEM_IO_SCRATCH_COMP_MAX 8192 // 压缩后最大字节（可按需调大/调小）
#endif

namespace item_io {

class McuPackage {
public:
  explicit McuPackage(Backend *custom = nullptr)
#if defined(PB_PROTO_HEADER_VERSION)
      : m_backend(custom ? *custom : m_default)
#else
      : m_backend(requireBackend(custom))
#endif
  {
  }

  // ---------- 1) Proto -> Buffer (QR: base45) ----------
  // out 保存 base45 字节（ASCII）
  bool protoToQr(const ProtoMessage &proto, Buffer &out) {
    // 静态中间缓冲（无动态内存）
    static uint8_t RAW[ITEM_IO_SCRATCH_RAW_MAX];
    static uint8_t COMP[ITEM_IO_SCRATCH_COMP_MAX];

    // serialize -> RAW
    Buffer rawOut{RAW, 0, sizeof(RAW)};
    if (!m_backend.serializeProto(proto, rawOut))
      return false;

    // compress RAW -> COMP
    Buffer compOut{COMP, 0, sizeof(COMP)};
    if (!m_backend.compress({RAW, rawOut.size}, compOut))
      return false;

    // encode COMP -> out
    return m_backend.encode({COMP, compOut.size}, out);
  }

  // ---------- 1) Buffer (QR) -> Proto ----------
  bool qrToProto(ConstBuffer inBase45, ProtoMessage &outProto) {
    static uint8_t COMP[ITEM_IO_SCRATCH_COMP_MAX];
    static uint8_t RAW[ITEM_IO_SCRATCH_RAW_MAX];

    Buffer compOut{COMP, 0, sizeof(COMP)};
    if (!m_backend.decode(inBase45, compOut))
      return false;

    Buffer rawOut{RAW, 0, sizeof(RAW)};
    if (!m_backend.decompress({COMP, compOut.size}, rawOut))
      return false;

    return m_backend.deserializeProto({RAW, rawOut.size}, outProto);
  }

  // ---------- 2) Proto -> Buffer（卡：不带 base45） ----------
  // 格式：[uint32_le rawSize][compressed...]
  bool protoToCard(const ProtoMessage &proto, Buffer &out) {
    static uint8_t RAW[ITEM_IO_SCRATCH_RAW_MAX];
    Buffer rawOut{RAW, 0, sizeof(RAW)};
    if (!m_backend.serializeProto(proto, rawOut))
      return false;

    // 先写 4 字节头
    if (!out.data || out.capacity < 4) {
      out.size = 4 + 0;
      return false;
    }
    pkg::write_le32(out.data, static_cast<uint32_t>(rawOut.size));

    // 剩余空间用于写压缩体
    Buffer compOut{out.data + 4, 0, out.capacity - 4};
    if (!m_backend.compress({RAW, rawOut.size}, compOut))
      return false;

    out.size = 4 + compOut.size;
    return true;
  }

  // ---------- 2) Buffer（卡） -> Proto ----------
  bool cardToProto(ConstBuffer inCard, ProtoMessage &outProto) {
    if (!inCard.data || inCard.size < 4)
      return false;
    const uint32_t rawSize = pkg::read_le32(inCard.data);
    const uint8_t *comp = inCard.data + 4;
    const size_t compLen = inCard.size - 4;

    static uint8_t RAW[ITEM_IO_SCRATCH_RAW_MAX];
    if (rawSize > sizeof(RAW))
      return false; // 防止越界
    Buffer rawOut{RAW, 0, rawSize};
    if (!m_backend.decompress({comp, compLen}, rawOut))
      return false;

    return m_backend.deserializeProto({RAW, rawOut.size}, outProto);
  }

private:
#if !defined(PB_PROTO_HEADER_VERSION)
  static Backend &requireBackend(Backend *custom) {
    if (!custom)
      ITEM_CODEC_THROW(
          "McuPackage requires an explicit Backend when nanopb is disabled");
    return *custom;
  }
#endif

#if defined(PB_PROTO_HEADER_VERSION)
  NanopbBackend m_default; // MCU 默认 nanopb 后端
#endif
  Backend &m_backend;
};

} // namespace item_io

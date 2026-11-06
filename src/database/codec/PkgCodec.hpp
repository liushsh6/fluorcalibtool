#pragma once
#include "../calibfit/core/ItemLimits.hpp"
#include "Backends.hpp" // 需要：IBackend, ProtoMessage, Buffer{data,size,capacity}, ConstBuffer
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace item_io {
namespace pkg {

static constexpr uint8_t kItemPackageVersion = 2;

// -------------------------------
// 统一帧格式
// [ 1B HEAD | varint(rawSize) | compressed_payload ]
// HEAD: VER(3b)|L(1b)|CMP(2b)|ENC(2b)
//   VER: 版本，固定 2 （0~7）
//   L  : 是否带 rawSize，这里固定 1
//   CMP: 压缩算法（0 = deflate/zlib/miniz）
//   ENC: 外层编码（0 = 无；1 = base45）
// rawSize = 解压后的 protobuf 字节数（varint/LEB128，通常 1~3B）
// -------------------------------

class PkgCodec {
public:
  // 错误码（尽量覆盖所有中间环节，便于现场定位）
  enum class Err : uint8_t {
    Ok = 0,
    SerializeProtoFail,
    CompressFail,
    EncodeFail, // 外层编码失败（如 base45）
    DecodeFail, // 外层解码失败
    InvalidHeader,
    UnsupportedVersion,
    MissingRawSize,
    VarintOverflow,
    NotEnoughInput, // 数据长度不足
    BufferTooSmall, // 输出缓冲不足（MCU）
    DecompressFail,
    RawSizeMismatch, // 解压长度与 rawSize 不一致（可选严格校验）
    DeserializeProtoFail,
    EncMismatch,   // QR/卡片入口与帧内 ENC 不一致
    CmpUnsupported // 不支持的压缩算法
  };

  struct Header {
    uint8_t ver = kItemPackageVersion; // 0..7
    bool withLen = true;               // 固定 true
    uint8_t cmp = 0;                   // 0..3，当前仅 0 = deflate/zlib/miniz
    uint8_t enc = 0;                   // 0=无；1=base45
  };

  explicit PkgCodec(IBackend &backend) : m_backend(backend) {}

  uint8_t version() const { return kItemPackageVersion; }

  // 最近一次错误
  Err lastError() const { return m_last; }

  // --------------------------
  // PC/Qt 动态接口（std::string）
  // --------------------------
  // 生成 “QR（base45）” 字节流（即文本字节，不含 \0）
  std::string protoToQr(const ProtoMessage &proto) {
    m_last = Err::Ok;
    std::vector<uint8_t> frame = buildFrameDynamic(proto, /*enc=*/1);
    if (m_last != Err::Ok)
      return {};
    return std::string(reinterpret_cast<const char *>(frame.data()),
                       frame.size());
  }

  // QR（base45）字节流 -> Proto
  bool qrToProto(const std::string &inBase45, ProtoMessage &outProto) {
    m_last = Err::Ok;
    std::vector<uint8_t> decoded;
    if (!decodeDynamic(reinterpret_cast<const uint8_t *>(inBase45.data()),
                       inBase45.size(), /*expectEnc=*/1, decoded)) {
      return false;
    }
    return frameToProtoDynamic(decoded.data(), decoded.size(), outProto,
                               /*expectEnc=*/1);
  }

  // 生成 “卡片（无外层编码）” 二进制
  std::vector<uint8_t> protoToCard(const ProtoMessage &proto) {
    m_last = Err::Ok;
    std::vector<uint8_t> frame = buildFrameDynamic(proto, /*enc=*/0);
    if (m_last != Err::Ok)
      return {};
    return frame;
  }

  // 卡片二进制 -> Proto
  bool cardToProto(ConstBuffer inCard, ProtoMessage &outProto) {
    m_last = Err::Ok;
    // 无外层编码，直接解析
    return frameToProtoDynamic(inCard.data, inCard.size, outProto,
                               /*expectEnc=*/0);
  }

  // --------------------------
  // MCU 固定缓冲（无动态内存）
  // out/raw/cmp 必须由调用者提供；所有步骤都会先校验容量
  // --------------------------
  // MCU：Proto -> QR（base45），out 写入最终 base45 字节；raw/cmp 用作中间缓冲
  bool protoToQrFixed(const ProtoMessage &proto, Buffer &out, Buffer &raw,
                      Buffer &cmp) {
    m_last = Err::Ok;
    return buildFrameFixed(proto, /*enc=*/1, out, raw, cmp);
  }

  // MCU：QR（base45） -> Proto；cmp/raw 为中间缓冲
  bool qrToProtoFixed(ConstBuffer inBase45, ProtoMessage &outProto, Buffer &cmp,
                      Buffer &raw) {
    m_last = Err::Ok;
    // 先把 base45 解码到 cmp（作为临时 frame 缓冲）
    cmp.size = 0;
    if (!m_backend.decode(inBase45, cmp)) {
      m_last = Err::DecodeFail;
      return false;
    }
    // 解析 frame 到 proto；解压写入 raw
    return frameToProtoFixed({cmp.data, cmp.size}, outProto, raw,
                             /*expectEnc=*/1);
  }

  // MCU：Proto -> 卡片（无外层编码），frame 直接写进 out；raw/cmp 为中间缓冲
  bool protoToCardFixed(const ProtoMessage &proto, Buffer &out, Buffer &raw,
                        Buffer &cmp) {
    m_last = Err::Ok;
    return buildFrameFixed(proto, /*enc=*/0, out, raw, cmp);
  }

  // MCU：卡片 -> Proto；解压写 raw
  bool cardToProtoFixed(ConstBuffer inCard, ProtoMessage &outProto,
                        Buffer &raw) {
    m_last = Err::Ok;
    return frameToProtoFixed(inCard, outProto, raw, /*expectEnc=*/0);
  }

  // --------------------------
  // 错误码文字（可选）
  // --------------------------
  static const char *errString(Err e) {
    switch (e) {
    case Err::Ok:
      return "Ok";
    case Err::SerializeProtoFail:
      return "Serialize proto failed";
    case Err::CompressFail:
      return "Compression failed";
    case Err::EncodeFail:
      return "Outer encoding failed";
    case Err::DecodeFail:
      return "Outer decoding failed";
    case Err::InvalidHeader:
      return "Invalid frame header";
    case Err::UnsupportedVersion:
      return "Unsupported version";
    case Err::MissingRawSize:
      return "Missing varint rawSize";
    case Err::VarintOverflow:
      return "Varint overflow";
    case Err::NotEnoughInput:
      return "Not enough input";
    case Err::BufferTooSmall:
      return "Output buffer too small";
    case Err::DecompressFail:
      return "Decompression failed";
    case Err::RawSizeMismatch:
      return "Raw size mismatch after decompress";
    case Err::DeserializeProtoFail:
      return "Deserialize proto failed";
    case Err::EncMismatch:
      return "ENC mismatched with entry";
    case Err::CmpUnsupported:
      return "Unsupported compression";
    }
    return "Unknown";
  }

  // --------------------------
  // （可选）读取帧头信息（调试工具）
  // --------------------------
  static bool peekHeader(ConstBuffer in, Header &h) {
    if (!in.data || in.size < 1)
      return false;
    unpackHeader(in.data[0], h);
    return true;
  }

private:
  IBackend &m_backend;
  Err m_last = Err::Ok;

  // ---- 辅助：LEB128 varint32 ----
  static bool writeVarint32(uint32_t v, Buffer &out) {
    // 预估最多 5B
    while (true) {
      if (out.size >= out.capacity)
        return false;
      uint8_t byte = static_cast<uint8_t>(v & 0x7Fu);
      v >>= 7;
      if (v) {
        out.data[out.size++] = static_cast<uint8_t>(byte | 0x80u);
      } else {
        out.data[out.size++] = byte;
        break;
      }
    }
    return true;
  }

  static bool readVarint32(const uint8_t *data, size_t size, size_t &off,
                           uint32_t &val) {
    val = 0;
    uint32_t shift = 0;
    for (int i = 0; i < 5; ++i) {
      if (off >= size)
        return false;
      uint8_t b = data[off++];
      if (i == 4 && (b & 0xF0u))
        return false;
      val |= (uint32_t)(b & 0x7Fu) << shift;
      if ((b & 0x80u) == 0)
        return true;
      shift += 7;
    }
    return false; // overflow
  }

  // ---- 帧头 pack/unpack ----
  uint8_t makeHeader(uint8_t enc) const {
    // VER(7..5) | L(4) | CMP(3..2) | ENC(1..0)
    uint8_t head = uint8_t((kItemPackageVersion & 0x7u) << 5);
    head |= 0x10u;                     // L = 1
    head |= uint8_t((0u & 0x3u) << 2); // CMP=0（当前固定 deflate）
    head |= uint8_t(enc & 0x3u);
    return head;
  }
  static void unpackHeader(uint8_t head, Header &h) {
    h.ver = uint8_t((head >> 5) & 0x7u);
    h.withLen = ((head >> 4) & 0x1u) != 0;
    h.cmp = uint8_t((head >> 2) & 0x3u);
    h.enc = uint8_t(head & 0x3u);
  }

  // ---- PC/Qt 动态构帧 ----
  std::vector<uint8_t> buildFrameDynamic(const ProtoMessage &proto,
                                         uint8_t enc) {
    // 1) serialize
    std::vector<uint8_t> raw;
    if (!serializeGrow(proto, raw)) {
      m_last = Err::SerializeProtoFail;
      return {};
    }
    const uint32_t rawSize = static_cast<uint32_t>(raw.size());

    // 2) compress
    std::vector<uint8_t> cmp;
    if (!compressGrow(raw, cmp)) {
      m_last = Err::CompressFail;
      return {};
    }

    // 3) 组帧：HEAD + varint(rawSize) + cmp
    std::vector<uint8_t> frame;
    frame.reserve(1 + 5 + cmp.size());
    frame.push_back(makeHeader(enc));
    {
      uint8_t tmp[5];
      size_t n = 0;
      uint32_t v = rawSize;
      while (true) {
        uint8_t byte = uint8_t(v & 0x7Fu);
        v >>= 7;
        if (v)
          tmp[n++] = uint8_t(byte | 0x80u);
        else {
          tmp[n++] = byte;
          break;
        }
      }
      frame.insert(frame.end(), tmp, tmp + n);
    }
    frame.insert(frame.end(), cmp.begin(), cmp.end());

    // 4) 若 enc=1 -> base45 外层编码
    if (enc == 1) {
      std::vector<uint8_t> out;
      if (!encodeGrow(frame, out)) {
        m_last = Err::EncodeFail;
        return {};
      }
      return out;
    }
    return frame;
  }

  bool frameToProtoDynamic(const uint8_t *in, size_t n, ProtoMessage &outProto,
                           int expectEnc = -1) {
    if (!in || n < 1) {
      m_last = Err::NotEnoughInput;
      return false;
    }
    Header h{};
    unpackHeader(in[0], h);
    if (!h.withLen) {
      m_last = Err::InvalidHeader;
      return false;
    }
    if (h.ver != kItemPackageVersion) {
      m_last = Err::UnsupportedVersion;
      return false;
    }
    if (h.cmp != 0) {
      m_last = Err::CmpUnsupported;
      return false;
    }
    if (expectEnc >= 0 && h.enc != uint8_t(expectEnc)) {
      m_last = Err::EncMismatch;
      return false;
    }
    size_t off = 1;
    uint32_t rawSize = 0;
    if (!readVarint32(in, n, off, rawSize)) {
      m_last = Err::VarintOverflow;
      return false;
    }
    if (rawSize > calibfit::ItemLimits::max_package_proto_bytes) {
      m_last = Err::BufferTooSmall;
      return false;
    }
    if (off > n) {
      m_last = Err::NotEnoughInput;
      return false;
    }
    const uint8_t *comp = in + off;
    const size_t compLen = n - off;

    // 解压
    std::vector<uint8_t> raw;
    raw.resize(rawSize);
    Buffer outRaw{raw.data(), 0u, raw.size()};
    if (!m_backend.decompress(ConstBuffer{comp, compLen}, outRaw)) {
      m_last = Err::DecompressFail;
      return false;
    }
    if (outRaw.size != rawSize) {
      m_last = Err::RawSizeMismatch;
      return false;
    }

    // 反序列化
    ProtoMessage candidate{};
    if (!m_backend.deserializeProto(ConstBuffer{outRaw.data, outRaw.size},
                                    candidate)) {
      m_last = Err::DeserializeProtoFail;
      return false;
    }
    outProto = std::move(candidate);
    return true;
  }

  bool decodeDynamic(const uint8_t *in, size_t n, int expectEnc,
                     std::vector<uint8_t> &decoded) {
    // base45 decode：容量不确定 -> 逐步扩容
    decoded.clear();
    size_t cap = n;
    if (cap < 8)
      cap = 8;
    for (int i = 0; i < 6; ++i) {
      decoded.resize(cap);
      Buffer out{decoded.data(), 0u, decoded.size()};
      if (m_backend.decode(ConstBuffer{in, n}, out)) {
        decoded.resize(out.size);
        return true;
      }
      cap *= 2;
    }
    m_last = Err::DecodeFail;
    return false;
  }

  bool serializeGrow(const ProtoMessage &proto, std::vector<uint8_t> &out) {
    size_t cap = 512;
    for (int i = 0; i < 8; ++i) {
      if (cap > calibfit::ItemLimits::max_package_proto_bytes)
        cap = calibfit::ItemLimits::max_package_proto_bytes;
      out.resize(cap);
      Buffer b{out.data(), 0u, out.size()};
      if (m_backend.serializeProto(proto, b)) {
        if (b.size > cap)
          return false;
        out.resize(b.size);
        return true;
      }
      if (cap == calibfit::ItemLimits::max_package_proto_bytes)
        return false;
      cap *= 2;
    }
    return false;
  }
  bool compressGrow(const std::vector<uint8_t> &in, std::vector<uint8_t> &out) {
    // 经验：压缩上界可先按 raw*1.1 + 64 估，失败再倍增
    size_t cap = in.size() + in.size() / 10 + 64;
    if (cap < 64)
      cap = 64;
    for (int i = 0; i < 8; ++i) {
      out.resize(cap);
      Buffer b{out.data(), 0u, out.size()};
      if (m_backend.compress(ConstBuffer{in.data(), in.size()}, b)) {
        out.resize(b.size);
        return true;
      }
      cap *= 2;
    }
    return false;
  }
  bool encodeGrow(const std::vector<uint8_t> &in, std::vector<uint8_t> &out) {
    // base45 体积 ~ *1.5；先给 2x
    size_t cap = in.size() * 2 + 8;
    for (int i = 0; i < 6; ++i) {
      out.resize(cap);
      Buffer b{out.data(), 0u, out.size()};
      if (m_backend.encode(ConstBuffer{in.data(), in.size()}, b)) {
        out.resize(b.size);
        return true;
      }
      cap *= 2;
    }
    return false;
  }

  // ---- MCU 固定缓冲构帧 ----
  bool buildFrameFixed(const ProtoMessage &proto, uint8_t enc, Buffer &out,
                       Buffer &raw, Buffer &cmp) {
    // 1) serialize -> raw
    raw.size = 0;
    if (!raw.data || raw.capacity == 0) {
      m_last = Err::BufferTooSmall;
      return false;
    }
    if (!m_backend.serializeProto(proto, raw)) {
      m_last = Err::SerializeProtoFail;
      return false;
    }
    if (raw.size > calibfit::ItemLimits::max_package_proto_bytes) {
      m_last = Err::BufferTooSmall;
      return false;
    }
    const uint32_t rawSize = static_cast<uint32_t>(raw.size);

    // 2) compress(raw -> cmp)
    cmp.size = 0;
    if (!cmp.data || cmp.capacity == 0) {
      m_last = Err::BufferTooSmall;
      return false;
    }
    if (!m_backend.compress(ConstBuffer{raw.data, raw.size}, cmp)) {
      m_last = Err::CompressFail;
      return false;
    }

    // 3) 组帧到 “临时帧缓冲”：
    //    若 enc=1（需要 base45），我们先把“帧”写入 raw（重用 raw 作
    //    staging），再 encode 到 out 若 enc=0（卡片），直接写入 out。
    Buffer frame = (enc == 1) ? Buffer{raw.data, 0u, raw.capacity} : out;
    frame.size = 0;

    // HEAD
    if (frame.size >= frame.capacity) {
      m_last = Err::BufferTooSmall;
      return false;
    }
    frame.data[frame.size++] = makeHeader(enc);

    // varint(rawSize)
    if (!writeVarint32(rawSize, frame)) {
      m_last = Err::BufferTooSmall;
      return false;
    }

    // payload
    if (frame.capacity - frame.size < cmp.size) {
      m_last = Err::BufferTooSmall;
      return false;
    }
    std::memcpy(frame.data + frame.size, cmp.data, cmp.size);
    frame.size += cmp.size;

    if (enc == 0) {
      // 卡片：最终结果已经在 out（frame==out）
      out.size = frame.size;
      return true;
    }

    // 4) enc=1：frame(base) -> out(base45)
    out.size = 0;
    if (!m_backend.encode(ConstBuffer{frame.data, frame.size}, out)) {
      m_last = Err::EncodeFail;
      return false;
    }
    return true;
  }

  bool frameToProtoFixed(ConstBuffer inFrameOrCard, ProtoMessage &outProto,
                         Buffer &raw, int expectEnc) {
    if (!inFrameOrCard.data || inFrameOrCard.size < 1) {
      m_last = Err::NotEnoughInput;
      return false;
    }
    Header h{};
    unpackHeader(inFrameOrCard.data[0], h);
    if (!h.withLen) {
      m_last = Err::InvalidHeader;
      return false;
    }
    if (h.ver != kItemPackageVersion) {
      m_last = Err::UnsupportedVersion;
      return false;
    }
    if (h.cmp != 0) {
      m_last = Err::CmpUnsupported;
      return false;
    }
    if (expectEnc >= 0 && h.enc != uint8_t(expectEnc)) {
      m_last = Err::EncMismatch;
      return false;
    }

    size_t off = 1;
    uint32_t rawSize = 0;
    if (!readVarint32(inFrameOrCard.data, inFrameOrCard.size, off, rawSize)) {
      m_last = Err::VarintOverflow;
      return false;
    }
    if (rawSize > calibfit::ItemLimits::max_package_proto_bytes) {
      m_last = Err::BufferTooSmall;
      return false;
    }
    if (off > inFrameOrCard.size) {
      m_last = Err::NotEnoughInput;
      return false;
    }
    ConstBuffer comp{inFrameOrCard.data + off, inFrameOrCard.size - off};

    // 解压 -> raw（固定缓冲）
    if (!raw.data || raw.capacity < rawSize) {
      m_last = Err::BufferTooSmall;
      return false;
    }
    raw.size = 0;
    Buffer decoded(raw.data, 0, rawSize);
    if (!m_backend.decompress(comp, decoded)) {
      m_last = Err::DecompressFail;
      return false;
    }
    raw.size = decoded.size;
    if (raw.size != rawSize) {
      m_last = Err::RawSizeMismatch;
      return false;
    }

    // 反序列化
    ProtoMessage candidate{};
    if (!m_backend.deserializeProto(ConstBuffer{raw.data, raw.size},
                                    candidate)) {
      m_last = Err::DeserializeProtoFail;
      return false;
    }
    outProto = std::move(candidate);
    return true;
  }
};

} // namespace pkg
} // namespace item_io

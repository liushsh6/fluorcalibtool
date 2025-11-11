#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

// ---------------------- 选择 Qt or 非 Qt 缓冲类型 ----------------------
#if defined(QT_CORE_LIB)
#include <QByteArray>
#include <QDataStream>
#else
#include <string>
#endif

// ---------------------- 压缩开关（任选其一；都不定义则不压缩）
// ---------------------- #define USE_ZLIB   // 若你的平台有 zlib #define
// USE_MINIZ  // 或者使用 miniz（单头文件库）

#if defined(USE_ZLIB)
#include <zlib.h>
#elif defined(USE_MINIZ)
// 假设你已集成 miniz.h
#include "miniz.h"
#endif

// ---------------------- Protobuf 选择（由 PB_PROTO_HEADER_VERSION 区分）
// ----------------------
#if defined(PB_PROTO_HEADER_VERSION)
// ======= nanopb =======
#include <pb.h>
#include <pb_decode.h>
#include <pb_encode.h>

#include "signal.pb.h"  // 由 nanopb 生成的 C 头；包含 fluor_signal 等
#else
// ======= gpb (C++ Protobuf) =======
#include "signal.pb.h"  // 由 protoc 生成的 C++ 头；namespace fluor { class signal ... }
#endif

class SignalAdapter {
 public:
  // ======================== Qt 版本接口（桌面） ========================
#if defined(QT_CORE_LIB)

  // QT通用
  template <class T>
  static QByteArray serializeQt(const T &vec, bool isCompress = false) {
    QByteArray buf;
    QDataStream out(&buf, QIODevice::WriteOnly);
    out.setVersion(QDataStream::Qt_4_2);
    out << vec;
    return isCompress ? qCompress(buf) : buf;
  }

  // 读（避免模板实参推断失败）：提供“输出参数”版本，编译器可推断T
  template <class T>
  static bool deserializeQt(const QByteArray &buf, T &outVec,
                            bool isCompress = false) {
    QByteArray raw = isCompress ? qUncompress(buf) : buf;
    if (raw.isEmpty()) {
      outVec = T{};
      return false;
    }
    QDataStream in(&raw, QIODevice::ReadOnly);
    in.setVersion(QDataStream::Qt_4_2);
    in >> outVec;
    return (in.status() == QDataStream::Ok);
  }

  // 若你更喜欢返回值版本，也能用，但需要显式写模板实参：
  // auto v = SignalAdapter::deserializeQt<QVector<quint16>>(ba);
  template <class T>
  static T deserializeQt(const QByteArray &buf) {
    T vec{};
    deserializeQt<T>(buf, vec);
    return vec;
  }

  // 输入字节（uint8_t*），序列化为 QByteArray；自动压缩（若可用）
  static QByteArray serialize(const uint8_t *samples, std::size_t size) {
    QByteArray out;
    if (!samples) return out;
    // 检查大小：最大 2560 字节（=1280 * uint16）
    if (size > kMaxRawBytes || (size & 0x1)) return out;  // 必须偶数

    // 先组装 payload（可能压缩）
    bool compressed = false;
    QByteArray payload = maybeCompress(samples, size, compressed);

#if defined(PB_PROTO_HEADER_VERSION)
    // ---------- nanopb: 构造消息 ----------
    fluor_signal msg = fluor_signal_init_zero;
    msg.count = static_cast<uint32_t>(size / 2);
    msg.compressed = compressed;

    // 准备 bytes 字段的缓冲
    const size_t n = static_cast<size_t>(payload.size());
    // nanopb 的 bytes 用 pb_bytes_array_t
    // 这里做一次小栈/小堆临时容器（桌面端可用，如果你要纯静态，请自行改为静态大数组）
    struct DynBytes {
      pb_bytes_array_t *arr = nullptr;
      ~DynBytes() {
        if (arr) free(arr);
      }
    } holder;

    holder.arr = (pb_bytes_array_t *)malloc(PB_BYTES_ARRAY_T_ALLOCSIZE(n));
    if (!holder.arr) return QByteArray();
    holder.arr->size = static_cast<pb_size_t>(n);
    std::memcpy(holder.arr->bytes, payload.constData(), n);
    msg.data_le = *holder.arr;  // 注意：nanopb 的 bytes 是 by value 拷贝语义

    // 先 sizing
    pb_ostream_t s1 = PB_OSTREAM_SIZING;
    if (!pb_encode(&s1, fluor_signal_fields, &msg)) return QByteArray();

    out.resize(static_cast<int>(s1.bytes_written));
    pb_ostream_t s2 =
        pb_ostream_from_buffer(reinterpret_cast<pb_byte_t *>(out.data()),
                               static_cast<size_t>(out.size()));
    if (!pb_encode(&s2, fluor_signal_fields, &msg)) return QByteArray();
    return out;

#else
    // ---------- gpb: 构造消息 ----------
    fluor::signal msg;
    msg.set_count(static_cast<uint32_t>(size / 2));
    msg.set_compressed(compressed);
    msg.set_data_le(payload.constData(), static_cast<int>(payload.size()));

    std::string buf;
    if (!msg.SerializeToString(&buf)) return QByteArray();
    return QByteArray(buf.data(), static_cast<int>(buf.size()));
#endif
  }

  // 反序列化到字节数组（uint8_t*）
  static bool deserialize(QByteArray buf, uint8_t *samples, std::size_t &size) {
    if (buf.isEmpty() || !samples) return false;

    uint32_t count = 0;
    bool compressed = false;
    QByteArray dataBytes;

    if (!decodeMessage(buf.constData(), buf.size(), count, compressed,
                       dataBytes))
      return false;

    // 检查字节长度（未解压前应为 2*count；若压缩已解压为原始字节）
    if (static_cast<size_t>(dataBytes.size()) != static_cast<size_t>(count) * 2)
      return false;

    const size_t need = static_cast<size_t>(count) * 2;
    if (size < need) {
      size = need;
      return false;
    }  // 通知需要的大小
    std::memcpy(samples, dataBytes.constData(), need);
    size = need;
    return true;
  }

  // 反序列化并直接还原为 uint16_t*（沿用你给的公式：hi<<8 | lo）
  static bool deserialize(QByteArray buf, uint16_t *samplesRaw,
                          std::size_t &countU16) {
    if (buf.isEmpty() || !samplesRaw) return false;

    uint32_t count = 0;
    bool compressed = false;
    QByteArray dataBytes;
    if (!decodeMessage(buf.constData(), buf.size(), count, compressed,
                       dataBytes))
      return false;

    if (static_cast<size_t>(dataBytes.size()) != static_cast<size_t>(count) * 2)
      return false;

    if (countU16 < static_cast<size_t>(count)) {
      countU16 = count;
      return false;
    }

    const uint8_t *p = reinterpret_cast<const uint8_t *>(dataBytes.constData());
    for (size_t i = 0; i < count; ++i) {
      const size_t bi = i * 2;
      const uint16_t v =
          static_cast<uint16_t>((static_cast<uint16_t>(p[bi]) << 8) |
                                static_cast<uint16_t>(p[bi + 1]));
      samplesRaw[i] = v;
    }
    countU16 = count;
    return true;
  }

#else
  // ======================== 非 Qt 版本接口（MCU/标准 C++）
  // ========================
  // 返回 std::string 容器（MCU 若不想动态内存，可改为调用下面的
  // “写入外部缓冲”的版本）
  static std::string serialize(const uint8_t *samples, std::size_t size) {
    std::string out;
    if (!samples) return out;
    if (size > kMaxRawBytes || (size & 0x1)) return out;

    bool compressed = false;
    std::string payload = maybeCompress(samples, size, compressed);

#if defined(PB_PROTO_HEADER_VERSION)
    fluor_signal msg = fluor_signal_init_zero;
    msg.count = static_cast<uint32_t>(size / 2);
    msg.compressed = compressed;

    const size_t n = payload.size();
    struct DynBytes {
      pb_bytes_array_t *arr = nullptr;
      ~DynBytes() {
        if (arr) free(arr);
      }
    } holder;
    holder.arr = (pb_bytes_array_t *)malloc(PB_BYTES_ARRAY_T_ALLOCSIZE(n));
    if (!holder.arr) return std::string();
    holder.arr->size = static_cast<pb_size_t>(n);
    std::memcpy(holder.arr->bytes, payload.data(), n);
    msg.data_le = *holder.arr;

    pb_ostream_t s1 = PB_OSTREAM_SIZING;
    if (!pb_encode(&s1, fluor_signal_fields, &msg)) return std::string();

    out.resize(s1.bytes_written);
    pb_ostream_t s2 = pb_ostream_from_buffer(
        reinterpret_cast<pb_byte_t *>(&out[0]), out.size());
    if (!pb_encode(&s2, fluor_signal_fields, &msg)) return std::string();
    return out;

#else
    fluor::signal msg;
    msg.set_count(static_cast<uint32_t>(size / 2));
    msg.set_compressed(compressed);
    msg.set_data_le(payload.data(), static_cast<int>(payload.size()));

    if (!msg.SerializeToString(&out)) return std::string();
    return out;
#endif
  }

  // 反序列化到字节数组（uint8_t*），buf 用原始指针 + 长度
  static bool deserialize(const uint8_t *buf, std::size_t bufSize,
                          uint8_t *samples, std::size_t &size) {
    if (!buf || !samples) return false;

    uint32_t count = 0;
    bool compressed = false;
    std::string dataBytes;
    if (!decodeMessage(buf, bufSize, count, compressed, dataBytes))
      return false;

    if (dataBytes.size() != static_cast<size_t>(count) * 2) return false;

    const size_t need = static_cast<size_t>(count) * 2;
    if (size < need) {
      size = need;
      return false;
    }
    std::memcpy(samples, dataBytes.data(), need);
    size = need;
    return true;
  }

  // 反序列化并直接还原为 uint16_t*
  static bool deserialize(const uint8_t *buf, std::size_t bufSize,
                          uint16_t *samplesRaw, std::size_t &countU16) {
    if (!buf || !samplesRaw) return false;

    uint32_t count = 0;
    bool compressed = false;
    std::string dataBytes;
    if (!decodeMessage(buf, bufSize, count, compressed, dataBytes))
      return false;

    if (dataBytes.size() != static_cast<size_t>(count) * 2) return false;

    if (countU16 < static_cast<size_t>(count)) {
      countU16 = count;
      return false;
    }

    const uint8_t *p = reinterpret_cast<const uint8_t *>(dataBytes.data());
    for (size_t i = 0; i < count; ++i) {
      const size_t bi = i * 2;
      const uint16_t v =
          static_cast<uint16_t>((static_cast<uint16_t>(p[bi]) << 8) |
                                static_cast<uint16_t>(p[bi + 1]));
      samplesRaw[i] = v;
    }
    countU16 = count;
    return true;
  }
#endif

 private:
  static constexpr size_t kMaxU16 = 1280;  // 最大 uint16 样本个数
  static constexpr size_t kMaxRawBytes = kMaxU16 * 2;  // 最大原始字节数：2560

// ---------------- 压缩/解压：若无库可用则直通 ----------------
#if defined(QT_CORE_LIB)
  static QByteArray maybeCompress(const uint8_t *data, size_t n,
                                  bool &compressed) {
#if defined(USE_ZLIB) || defined(USE_MINIZ)
    QByteArray out;
    if (n == 0) {
      compressed = false;
      return out;
    }
    // 预估空间：zlib 压缩上界（粗略），这里先用 1.1x + 12 的保险
    out.resize(int(n + n / 10 + 64));
    uLongf dstLen = static_cast<uLongf>(out.size());
    int zret = Z_OK;

#if defined(USE_ZLIB)
    zret = compress2(reinterpret_cast<Bytef *>(out.data()), &dstLen,
                     reinterpret_cast<const Bytef *>(data),
                     static_cast<uLong>(n), Z_BEST_SPEED);
#elif defined(USE_MINIZ)
    mz_ulong dst_len = static_cast<mz_ulong>(out.size());
    int mret =
        mz_compress2(reinterpret_cast<unsigned char *>(out.data()), &dst_len,
                     reinterpret_cast<const unsigned char *>(data),
                     static_cast<mz_ulong>(n), MZ_BEST_SPEED);
    zret = (mret == MZ_OK) ? Z_OK : Z_BUF_ERROR;
    dstLen = static_cast<uLongf>(dst_len);
#endif

    if (zret == Z_OK && dstLen < n) {
      out.resize(int(dstLen));
      compressed = true;
      return out;
    }
    // 压缩无收益或失败：存原始
    compressed = false;
    return QByteArray(reinterpret_cast<const char *>(data), int(n));
#else
    compressed = false;
    return QByteArray(reinterpret_cast<const char *>(data), int(n));
#endif
  }

  static bool maybeDecompress(bool compressedFlag, const uint8_t *in,
                              size_t nIn, QByteArray &out) {
    if (!compressedFlag) {
      out = QByteArray(reinterpret_cast<const char *>(in), int(nIn));
      return true;
    }
#if defined(USE_ZLIB) || defined(USE_MINIZ)
    // 需要知道解压后应为 2*count 字节；但我们在 decodeMessage() 已先读到 count
    // 这里 out 的大小由调用方保证，这个函数仅做实际解压
    // 为了通用，这里先尝试若干次扩容（保底：不需要，多数场景已知目标大小）
    // 实现简化：调用方传来目标大小，我们这里不再猜测
    (void)in;
    (void)nIn;  // 由上层实现解压（见 decodeMessage 中）
    return true;
#else
    // 无解压库
    return false;
#endif
  }

#else
  // 非 Qt：返回 std::string
  static std::string maybeCompress(const uint8_t *data, size_t n,
                                   bool &compressed) {
#if defined(USE_ZLIB) || defined(USE_MINIZ)
    std::string out;
    if (n == 0) {
      compressed = false;
      return out;
    }
    out.resize(n + n / 10 + 64);
    uLongf dstLen = static_cast<uLongf>(out.size());
    int zret = Z_OK;

#if defined(USE_ZLIB)
    zret = compress2(reinterpret_cast<Bytef *>(&out[0]), &dstLen,
                     reinterpret_cast<const Bytef *>(data),
                     static_cast<uLong>(n), Z_BEST_SPEED);
#elif defined(USE_MINIZ)
    mz_ulong dst_len = static_cast<mz_ulong>(out.size());
    int mret =
        mz_compress2(reinterpret_cast<unsigned char *>(&out[0]), &dst_len,
                     reinterpret_cast<const unsigned char *>(data),
                     static_cast<mz_ulong>(n), MZ_BEST_SPEED);
    zret = (mret == MZ_OK) ? Z_OK : Z_BUF_ERROR;
    dstLen = static_cast<uLongf>(dst_len);
#endif

    if (zret == Z_OK && dstLen < n) {
      out.resize(dstLen);
      compressed = true;
      return out;
    }
    compressed = false;
    return std::string(reinterpret_cast<const char *>(data), n);
#else
    compressed = false;
    return std::string(reinterpret_cast<const char *>(data), n);
#endif
  }
#endif

// ---------------- 反序列化公共实现：解出 count/compressed/data
// ----------------
#if defined(QT_CORE_LIB)
  static bool decodeMessage(const void *buf, size_t bufSize, uint32_t &count,
                            bool &compressed, QByteArray &dataOut) {
#if defined(PB_PROTO_HEADER_VERSION)
    // nanopb 解码
    fluor_signal msg = fluor_signal_init_zero;
    // 为 bytes 提供回调式接收（避免一次性大栈对象）
    pb_istream_t istream = pb_istream_from_buffer(
        reinterpret_cast<const pb_byte_t *>(buf), bufSize);
    if (!pb_decode(&istream, fluor_signal_fields, &msg)) return false;

    count = msg.count;
    compressed = msg.compressed;
    if (count == 0 || count > kMaxU16) return false;

    // data bytes
    const pb_bytes_array_t &arr = msg.data_le;
    const size_t n = arr.size;

    if (!compressed) {
      if (n != static_cast<size_t>(count) * 2) return false;
      dataOut = QByteArray(reinterpret_cast<const char *>(arr.bytes), int(n));
      return true;
    }
    // 需要解压：目标应为 2*count
#if defined(USE_ZLIB) || defined(USE_MINIZ)
    dataOut.resize(int(count * 2));
#if defined(USE_ZLIB)
    uLongf dstLen = static_cast<uLongf>(dataOut.size());
    int zret = uncompress(reinterpret_cast<Bytef *>(dataOut.data()), &dstLen,
                          reinterpret_cast<const Bytef *>(arr.bytes),
                          static_cast<uLong>(n));
    if (zret != Z_OK || dstLen != dataOut.size()) return false;
#else
    mz_ulong dst_len = static_cast<mz_ulong>(dataOut.size());
    int mret = mz_uncompress(reinterpret_cast<unsigned char *>(dataOut.data()),
                             &dst_len,
                             reinterpret_cast<const unsigned char *>(arr.bytes),
                             static_cast<mz_ulong>(n));
    if (mret != MZ_OK || dst_len != static_cast<mz_ulong>(dataOut.size()))
      return false;
#endif
    return true;
#else
    return false;  // 没有解压库且数据是压缩的
#endif

#else
    // gpb 解码
    fluor::signal msg;
    if (!msg.ParseFromArray(buf, static_cast<int>(bufSize))) return false;

    count = msg.count();
    compressed = msg.compressed();
    if (count == 0 || count > kMaxU16) return false;

    const std::string &bytes = msg.data_le();
    if (!compressed) {
      if (bytes.size() != static_cast<size_t>(count) * 2) return false;
      dataOut = QByteArray(bytes.data(), int(bytes.size()));
      return true;
    }
#if defined(USE_ZLIB) || defined(USE_MINIZ)
    dataOut.resize(int(count * 2));
#if defined(USE_ZLIB)
    uLongf dstLen = static_cast<uLongf>(dataOut.size());
    int zret = uncompress(reinterpret_cast<Bytef *>(dataOut.data()), &dstLen,
                          reinterpret_cast<const Bytef *>(bytes.data()),
                          static_cast<uLong>(bytes.size()));
    if (zret != Z_OK || dstLen != dataOut.size()) return false;
#else
    mz_ulong dst_len = static_cast<mz_ulong>(dataOut.size());
    int mret = mz_uncompress(
        reinterpret_cast<unsigned char *>(dataOut.data()), &dst_len,
        reinterpret_cast<const unsigned char *>(bytes.data()),
        static_cast<mz_ulong>(bytes.size()));
    if (mret != MZ_OK || dst_len != static_cast<mz_ulong>(dataOut.size()))
      return false;
#endif
    return true;
#else
    return false;
#endif
#endif
  }

#else  // 非 Qt
  static bool decodeMessage(const void *buf, size_t bufSize, uint32_t &count,
                            bool &compressed, std::string &dataOut) {
#if defined(PB_PROTO_HEADER_VERSION)
    fluor_signal msg = fluor_signal_init_zero;
    pb_istream_t istream = pb_istream_from_buffer(
        reinterpret_cast<const pb_byte_t *>(buf), bufSize);
    if (!pb_decode(&istream, fluor_signal_fields, &msg)) return false;

    count = msg.count;
    compressed = msg.compressed;
    if (count == 0 || count > kMaxU16) return false;

    const pb_bytes_array_t &arr = msg.data_le;
    const size_t n = arr.size;
    if (!compressed) {
      if (n != static_cast<size_t>(count) * 2) return false;
      dataOut.assign(reinterpret_cast<const char *>(arr.bytes), n);
      return true;
    }
#if defined(USE_ZLIB) || defined(USE_MINIZ)
    dataOut.resize(count * 2);
#if defined(USE_ZLIB)
    uLongf dstLen = static_cast<uLongf>(dataOut.size());
    int zret = uncompress(reinterpret_cast<Bytef *>(&dataOut[0]), &dstLen,
                          reinterpret_cast<const Bytef *>(arr.bytes),
                          static_cast<uLong>(n));
    if (zret != Z_OK || dstLen != dataOut.size()) return false;
#else
    mz_ulong dst_len = static_cast<mz_ulong>(dataOut.size());
    int mret =
        mz_uncompress(reinterpret_cast<unsigned char *>(&dataOut[0]), &dst_len,
                      reinterpret_cast<const unsigned char *>(arr.bytes),
                      static_cast<mz_ulong>(n));
    if (mret != MZ_OK || dst_len != static_cast<mz_ulong>(dataOut.size()))
      return false;
#endif
    return true;
#else
    return false;
#endif

#else
    fluor::signal msg;
    if (!msg.ParseFromArray(buf, static_cast<int>(bufSize))) return false;

    count = msg.count();
    compressed = msg.compressed();
    if (count == 0 || count > kMaxU16) return false;

    const std::string &bytes = msg.data_le();
    if (!compressed) {
      if (bytes.size() != static_cast<size_t>(count) * 2) return false;
      dataOut = bytes;
      return true;
    }
#if defined(USE_ZLIB) || defined(USE_MINIZ)
    dataOut.resize(count * 2);
#if defined(USE_ZLIB)
    uLongf dstLen = static_cast<uLongf>(dataOut.size());
    int zret = uncompress(reinterpret_cast<Bytef *>(&dataOut[0]), &dstLen,
                          reinterpret_cast<const Bytef *>(bytes.data()),
                          static_cast<uLong>(bytes.size()));
    if (zret != Z_OK || dstLen != dataOut.size()) return false;
#else
    mz_ulong dst_len = static_cast<mz_ulong>(dataOut.size());
    int mret =
        mz_uncompress(reinterpret_cast<unsigned char *>(&dataOut[0]), &dst_len,
                      reinterpret_cast<const unsigned char *>(bytes.data()),
                      static_cast<mz_ulong>(bytes.size()));
    if (mret != MZ_OK || dst_len != static_cast<mz_ulong>(dataOut.size()))
      return false;
#endif
    return true;
#else
    return false;
#endif
#endif
  }
#endif
};

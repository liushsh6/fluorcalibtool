#pragma once
#include <cstddef>
#include <cstdint>

namespace cobscrc {

// ---- 配置：CRC16-CCITT (poly=0x1021, init=0xFFFF, refin=false, refout=false,
// xorout=0x0000)
constexpr uint16_t kCrc16Poly = 0x1021;
constexpr uint16_t kCrc16Init = 0xFFFF;
constexpr uint16_t kCrc16XorOut = 0x0000;

// 最大编码后长度估算（COBS 最坏情况每 254 个字节多 1 个长度字节，+2 CRC，+1
// 分隔 0x00）
inline constexpr std::size_t maxEncodedSize(std::size_t n_raw) {
  // 原始净荷 + CRC2 字节 —— 先做 COBS，再末尾再加 0x00 作为帧分隔
  std::size_t n = n_raw + 2;
  return n + n / 254 + 1 /*code byte at head*/ + 1 /*delimiter 0x00*/ +
         1; // 冗余1给边界
}

enum class Status : uint8_t {
  Ok = 0,
  OutputTooSmall,
  InputTooShort, // 原始/帧长度不够（至少要有 CRC）
  CrcMismatch,
  BadFormat
};

// 计算 CRC16-CCITT
uint16_t crc16_ccitt(const uint8_t *data, std::size_t len);

// COBS 编码：把 (payload + 2字节CRC) 编码到 out；不写入 0x00 分隔
// 返回：Status 与 out_len
Status cobsEncode(const uint8_t *in, std::size_t in_len, uint8_t *out,
                  std::size_t out_cap, std::size_t &out_len);

// COBS 解码（不包含分隔 0x00）；返回 out_len
Status cobsDecode(const uint8_t *in, std::size_t in_len, uint8_t *out,
                  std::size_t out_cap, std::size_t &out_len);

// 打包帧：对 payload 先附加 CRC16，再 COBS 编码，最后在结尾追加 0x00 分隔
Status packFrame(const uint8_t *payload, std::size_t payload_len,
                 uint8_t *out_frame, std::size_t out_cap, std::size_t &out_len);

// 解包帧：移除末尾分隔 0x00，COBS 解码，校验 CRC16，输出净荷
Status unpackFrame(const uint8_t *frame, std::size_t frame_len,
                   uint8_t *out_payload, std::size_t out_cap,
                   std::size_t &out_len);

} // namespace cobscrc

// ====== 可选：Qt 便捷接口（如果可用） ======
#ifdef QT_CORE_LIB
#include <QByteArray>
namespace cobscrc {
Status packFrameQt(const QByteArray &payload /*原始载荷*/,
                   QByteArray &out_frame /*COBS+CRC+0x00*/);
Status unpackFrameQt(const QByteArray &frame /*无0x00尾时也可*/,
                     QByteArray &out_payload /*原始载荷*/);
} // namespace cobscrc
#endif

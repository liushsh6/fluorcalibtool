#include "cobs_crc_frame.h"

namespace cobscrc {

uint16_t crc16_ccitt(const uint8_t *data, std::size_t len) {
  uint16_t crc = kCrc16Init;
  for (std::size_t i = 0; i < len; ++i) {
    crc ^= static_cast<uint16_t>(data[i]) << 8;
    for (int b = 0; b < 8; ++b) {
      if (crc & 0x8000)
        crc = (crc << 1) ^ kCrc16Poly;
      else
        crc = (crc << 1);
    }
  }
  return crc ^ kCrc16XorOut;
}

Status cobsEncode(const uint8_t *in, std::size_t in_len, uint8_t *out,
                  std::size_t out_cap, std::size_t &out_len) {
  if (out_cap == 0)
    return Status::OutputTooSmall;

  const uint8_t *in_end = in + in_len;
  uint8_t *code_ptr = out;      // 当前位置的“code”字节地址
  uint8_t *write_ptr = out + 1; // 数据写入位置
  const uint8_t *read_ptr = in;
  uint8_t code = 1;

  while (read_ptr < in_end) {
    if (write_ptr >= out + out_cap)
      return Status::OutputTooSmall;
    if (*read_ptr == 0) {
      *code_ptr = code;
      code_ptr = write_ptr++;
      code = 1;
      ++read_ptr;
    } else {
      *write_ptr++ = *read_ptr++;
      ++code;
      if (code == 0xFF) {
        if (write_ptr > out + out_cap)
          return Status::OutputTooSmall;
        *code_ptr = code;
        code_ptr = write_ptr++;
        code = 1;
      }
    }
  }
  if (write_ptr > out + out_cap)
    return Status::OutputTooSmall;
  *code_ptr = code;
  out_len = static_cast<std::size_t>(write_ptr - out);
  return Status::Ok;
}

Status cobsDecode(const uint8_t *in, std::size_t in_len, uint8_t *out,
                  std::size_t out_cap, std::size_t &out_len) {
  const uint8_t *in_end = in + in_len;
  uint8_t *write_ptr = out;

  while (in < in_end) {
    uint8_t code = *in++;
    if (code == 0)
      return Status::BadFormat;
    if (static_cast<std::size_t>(code - 1) >
        static_cast<std::size_t>(in_end - in))
      return Status::BadFormat;

    for (uint8_t i = 1; i < code; ++i) {
      if (write_ptr >= out + out_cap)
        return Status::OutputTooSmall;
      *write_ptr++ = *in++;
    }
    if (code < 0xFF && in < in_end) {
      if (write_ptr >= out + out_cap)
        return Status::OutputTooSmall;
      *write_ptr++ = 0x00;
    }
  }
  out_len = static_cast<std::size_t>(write_ptr - out);
  return Status::Ok;
}

Status packFrame(const uint8_t *payload, std::size_t payload_len,
                 uint8_t *out_frame, std::size_t out_cap,
                 std::size_t &out_len) {
  // 仍然沿用原来的容量判断逻辑
  if (out_cap < maxEncodedSize(payload_len))
    return Status::OutputTooSmall;
  if (out_cap == 0)
    return Status::OutputTooSmall;

  uint8_t *const out_begin = out_frame;
  uint8_t *const out_end = out_frame + out_cap;

  // 先算 CRC16（big-endian）
  const uint16_t crc = crc16_ccitt(payload, payload_len);
  const uint8_t crc_hi = static_cast<uint8_t>((crc >> 8) & 0xFF);
  const uint8_t crc_lo = static_cast<uint8_t>((crc >> 0) & 0xFF);

  // 这里手写一份 COBS 状态机，相当于原来的 cobsEncode，
  // 只是输入数据来源变成了：payload 字节流 + CRC 两个字节。

  uint8_t *code_ptr = out_frame;      // 当前 block 的 code 字节位置
  uint8_t *write_ptr = out_frame + 1; // 写实际数据的位置
  uint8_t code = 1;

  auto feed_byte = [&](uint8_t byte) -> Status {
    if (byte == 0) {
      // 遇到 0：结束当前 block，写入 code
      if (write_ptr >= out_end)
        return Status::OutputTooSmall;
      *code_ptr = code;
      code_ptr = write_ptr++;
      code = 1;
    } else {
      // 正常非 0 数据
      if (write_ptr >= out_end)
        return Status::OutputTooSmall;
      *write_ptr++ = byte;
      ++code;
      if (code == 0xFF) {
        // block 长度用完了，强制切块
        if (write_ptr >= out_end)
          return Status::OutputTooSmall;
        *code_ptr = code;
        code_ptr = write_ptr++;
        code = 1;
      }
    }
    return Status::Ok;
  };

  // 1) 先送 payload 的每个字节进 COBS 编码状态机
  for (std::size_t i = 0; i < payload_len; ++i) {
    Status st = feed_byte(payload[i]);
    if (st != Status::Ok)
      return st;
  }

  // 2) 再送 CRC16 的高字节、低字节
  {
    Status st = feed_byte(crc_hi);
    if (st != Status::Ok)
      return st;
    st = feed_byte(crc_lo);
    if (st != Status::Ok)
      return st;
  }

  // 3) 收尾：写入最后一个 code
  if (write_ptr > out_end)
    return Status::OutputTooSmall;
  *code_ptr = code;

  // 4) 末尾添加 0x00 作为帧分隔符
  if (write_ptr >= out_end)
    return Status::OutputTooSmall;
  *write_ptr++ = 0x00;

  out_len = static_cast<std::size_t>(write_ptr - out_begin);
  return Status::Ok;
}

Status unpackFrame(const uint8_t *frame, std::size_t frame_len,
                   uint8_t *out_payload, std::size_t out_cap,
                   std::size_t &out_len) {
  if (frame_len < 2)
    return Status::InputTooShort; // 至少要有 code + 0x00
  if (frame[frame_len - 1] != 0x00)
    return Status::BadFormat;

  const std::size_t enc_len = frame_len - 1; // 去掉分隔
  // 先解 COBS 到临时（直接解到 out_payload，稍后再去掉 CRC）
  std::size_t dec_len = 0;
  Status st = cobsDecode(frame, enc_len, out_payload, out_cap, dec_len);
  if (st != Status::Ok)
    return st;
  if (dec_len < 2)
    return Status::InputTooShort; // 必须至少包含 CRC2

  // 校验 CRC16
  const std::size_t payload_len = dec_len - 2;
  const uint16_t crc_be =
      (static_cast<uint16_t>(out_payload[payload_len]) << 8) |
      (static_cast<uint16_t>(out_payload[payload_len + 1]));
  const uint16_t calc = crc16_ccitt(out_payload, payload_len);
  if (crc_be != calc)
    return Status::CrcMismatch;

  out_len = payload_len;
  return Status::Ok;
}

} // namespace cobscrc

#ifdef QT_CORE_LIB
#include <QtCore/QByteArray>

namespace cobscrc {
Status packFrameQt(const QByteArray &payload, QByteArray &out_frame) {
  const std::size_t need =
      maxEncodedSize(static_cast<std::size_t>(payload.size()));
  out_frame.resize(static_cast<int>(need));
  std::size_t out_len = 0;
  Status st = packFrame(reinterpret_cast<const uint8_t *>(payload.constData()),
                        static_cast<std::size_t>(payload.size()),
                        reinterpret_cast<uint8_t *>(out_frame.data()),
                        static_cast<std::size_t>(out_frame.size()), out_len);
  if (st == Status::Ok)
    out_frame.resize(static_cast<int>(out_len));
  else
    out_frame.clear();
  return st;
}

Status unpackFrameQt(const QByteArray &frame, QByteArray &out_payload) {
  // 允收无 0x00 尾的帧：如果缺失，先补上再解包
  QByteArray framed = frame;
  if (framed.isEmpty() || framed.at(framed.size() - 1) != '\0') {
    framed.push_back('\0');
  }
  out_payload.resize(framed.size());

  std::size_t out_len = 0;
  Status st =
      unpackFrame(reinterpret_cast<const uint8_t *>(framed.constData()),
                  static_cast<std::size_t>(framed.size()),
                  reinterpret_cast<uint8_t *>(out_payload.data()),
                  static_cast<std::size_t>(out_payload.size()), out_len);
  if (st == Status::Ok)
    out_payload.resize(static_cast<int>(out_len));
  else
    out_payload.clear();
  return st;
}
} // namespace cobscrc
#endif

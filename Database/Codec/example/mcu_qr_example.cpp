// mcu_qr_example.cpp
#include "ItemPackageCodec.h"
#include "NanopbBackend.hpp"

using namespace item_io;

static NanopbBackend s_backend;

void mcu_init_codec() {
  ItemPackageCodec::setBackend(
      &s_backend); // 全局一次 :contentReference[oaicite:7]{index=7}
}

bool mcu_qr_encode_decode_demo(const char *scanned_qr, size_t scanned_len) {
  mcu_init_codec();

  // 1) 构造 Proto
  ItemPackageCodec::ProtoMessage proto{};
  // TODO: 填充你的业务字段...

  // 2) 预分配缓冲（注意 compressedBuf 需要 +3B 余量以容纳长度头）
  static uint8_t protoMem[2048];
  static uint8_t compMem[2048 + 3]; // 预留3字节头
  static uint8_t qrMem[4096];       // Base45 文本（ASCII）

  ItemPackageCodec::Buffer protoBuf{protoMem, 0, sizeof(protoMem)};
  ItemPackageCodec::Buffer compBuf{compMem, 0, sizeof(compMem)};
  ItemPackageCodec::Buffer qrOut{qrMem, 0, sizeof(qrMem)};

  // 3) 生成二维码“字符串”（写到了 qrOut 内存里）
  //    -> protoToQr(const ProtoMessage&, Buffer& qrOut, Buffer& protoBuf,
  //    Buffer& compressedBuf)
  if (!ItemPackageCodec::protoToQr(
          proto, qrOut, protoBuf,
          compBuf)) { // :contentReference[oaicite:8]{index=8}
    return false;
  }
  // qrOut.data[0..qrOut.size-1] 即扫描/显示用文本（Base45）

  // 4) 解码（从扫码得到的字符串 -> Proto）
  ItemPackageCodec::ConstBuffer qrPayload{
      reinterpret_cast<const uint8_t *>(scanned_qr), scanned_len};
  ItemPackageCodec::Buffer decodedComp{compMem, 0,
                                       sizeof(compMem)}; // 复用 compMem
  ItemPackageCodec::Buffer decodedProto{protoMem, 0, sizeof(protoMem)};
  ItemPackageCodec::ProtoMessage parsed{};

  //    -> qrToProto(ConstBuffer qrPayload, ProtoMessage& proto, Buffer&
  //    compressedBuf, Buffer& protoBuf)
  if (!ItemPackageCodec::qrToProto(
          qrPayload, parsed, decodedComp,
          decodedProto)) { // :contentReference[oaicite:9]{index=9}
    return false;
  }

  // parsed 即为还原的消息。若二维码包含3字节长度头，解压一次到位；
  // 若是旧格式（无头），内部会自动走“翻倍重试”兼容逻辑。:contentReference[oaicite:10]{index=10}
  return true;
}

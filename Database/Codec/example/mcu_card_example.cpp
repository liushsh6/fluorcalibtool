// mcu_card_example.cpp
#include "ItemPackageCodec.h" // Buffer/ConstBuffer/ProtoMessage 与 API
#include "NanopbBackend.hpp" // 你的 nanopb+miniz 后端（实现 Backend 虚类）

using namespace item_io;

static NanopbBackend s_backend;

void mcu_init_codec() {
  ItemPackageCodec::setBackend(
      &s_backend); // 切换后端（全局一次即可）
                   // :contentReference[oaicite:2]{index=2}
}

bool mcu_card_encode_decode_demo() {
  mcu_init_codec();

  // 1) 准备一个 nanopb 的 ProtoMessage（fluor_ItemPackage），自己填充字段
  ItemPackageCodec::ProtoMessage proto{};
  // TODO: 填充你的业务字段...

  // 2) 预分配静态缓冲（无堆）
  static uint8_t protoMem[2048]; // 存放“序列化后的proto原文”
  static uint8_t compMem[2048];  // 存放“zlib压缩后数据”
  static uint8_t cardMem[2048]; // 存放“要写入卡的payload（即压缩数据拷贝）”

  ItemPackageCodec::Buffer protoBuf{protoMem, 0, sizeof(protoMem)};
  ItemPackageCodec::Buffer compBuf{compMem, 0, sizeof(compMem)};
  ItemPackageCodec::Buffer cardOut{cardMem, 0, sizeof(cardMem)};
  uint32_t rawSize = 0;

  // 3) 编码到“卡片”二进制（cardOut = 压缩数据；rawSize = 解压后长度）
  //    -> protoToCard(const ProtoMessage&, Buffer& cardOut, uint32_t& rawSize,
  //    Buffer& protoBuf, Buffer& compressedBuf)
  //                                                                                                    ↑ 你自己提供缓冲（无堆）
  if (!ItemPackageCodec::protoToCard(
          proto, cardOut, rawSize, protoBuf,
          compBuf)) { // :contentReference[oaicite:3]{index=3}
    return false;
  }

  // 此时：cardOut.data[0..cardOut.size-1] 可直接写卡/写文件；rawSize
  // 需一起保存。

  // 4) 从“卡片”二进制解回 Proto（解压到 protoBuf 再反序列化）
  ItemPackageCodec::ProtoMessage parsed{};
  ItemPackageCodec::ConstBuffer cardData{cardOut.data, cardOut.size};
  //    -> cardToProto(uint32_t rawSize, ConstBuffer cardData, ProtoMessage&
  //    proto, Buffer& protoBuf)
  if (!ItemPackageCodec::cardToProto(
          rawSize, cardData, parsed,
          protoBuf)) { // :contentReference[oaicite:4]{index=4}
    return false;
  }

  // TODO: 使用 parsed（与 proto 等价）
  return true;
}

// pc_qr_example.cpp
#include "ItemPackageCodec.h"
#include <string>
using namespace item_io;

int pc_qr_demo() {
  // 1) 准备 Proto
  ItemPackageCodec::ProtoMessage proto;
  // TODO: 填充或由 itemToProto(...) 获取

  // 2) 生成二维码Payload（ASCII 文本，可直接给前端渲染）
  //    -> std::string protoToQr(const ProtoMessage&)
  std::string qrPayload = ItemPackageCodec::protoToQr(
      proto); // :contentReference[oaicite:17]{index=17}

  // 3) 解析：二维码字符串 -> ProtoMessage
  //    -> ProtoMessage qrToProto(const std::string&)
  ItemPackageCodec::ProtoMessage parsed = ItemPackageCodec::qrToProto(
      qrPayload); // :contentReference[oaicite:18]{index=18}

  // 备注：
  // - 若 qrPayload 内含 3 字节长度头：[0x71 |
  // 解压后长度BE16]，会一次性按长度解压；
  // - 否则（旧码流），内部走“翻倍重试”解压，兼容老数据。
  // :contentReference[oaicite:19]{index=19}
  return 0;
}

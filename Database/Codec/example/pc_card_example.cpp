// pc_card_example.cpp
#include "ItemPackageCodec.h"
using namespace item_io;

int pc_card_demo() {
  // 1) 构造/获取 ProtoMessage（PC 上你也可以通过 itemToProto(...)
  // 获得）:contentReference[oaicite:12]{index=12}
  ItemPackageCodec::ProtoMessage proto;
  // TODO: 填充或从业务对象转换

  // 2) 一步得到“卡片载荷”（压缩串 + rawSize），友好接口会自动扩容
  //    -> CardPayload protoToCard(const ProtoMessage&)
  ItemPackageCodec::CardPayload payload = ItemPackageCodec::protoToCard(
      proto); // :contentReference[oaicite:13]{index=13}
  // payload.rawSize   = 解压长度
  // payload.compressed= 压缩后的二进制（std::string）

  // 3) 再读回 Proto（通常在另一端/另一个时刻）
  //    -> ProtoMessage cardToProto(uint32_t rawSize, const std::string&
  //    compressed)
  ItemPackageCodec::ProtoMessage parsed = ItemPackageCodec::cardToProto(
      payload.rawSize,
      payload.compressed); // :contentReference[oaicite:14]{index=14}

  // TODO: 使用 parsed
  return 0;
}

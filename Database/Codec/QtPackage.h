// QtPackage.h
#pragma once
#include "Backend.h"
#include "PackageCommon.hpp"
#ifdef QT_CORE_LIB
#include "../Po/FittingPo.h"
#include "../Po/ItemPo.h"
#include "DefaultBackend.hpp"
#include <QVector>

namespace item_io {

class QtPackage {
public:
  explicit QtPackage(Backend *custom = nullptr)
      : m_backend(custom ? *custom : m_default) {}

  Backend &backend() { return m_backend; }

  // Item <-> Proto
  ProtoMessage itemToProto(const ItemPtr &item) {
    return pkg::itemToProtoImpl(m_backend, item);
  }
  bool protoToItem(const ProtoMessage &proto, ItemPtr &item,
                   QVector<FittingPtr> &fittings) {
    return pkg::protoToItemImpl(m_backend, proto, item, fittings);
  }
  ItemPtr protoToItem(const ProtoMessage &proto) {
    ItemPtr item;
    QVector<FittingPtr> fits;
    if (!protoToItem(proto, item, fits))
      ITEM_CODEC_THROW("protoToItem backend failed");
    return item;
  }

  // Item <-> Card/Qr
  bool itemToCard(const ItemPtr &item, Buffer &cardOut, uint32_t &rawSize,
                  Buffer &protoBuf, Buffer &compressedBuf) {
    ProtoMessage proto;
    if (!m_backend.itemToProto(item, proto))
      return false;
    const auto fits = DataSrv::fetchCalibrations(item); // 你原来就这样拼的
    if (!m_backend.attachFittings(item, proto, fits))
      return false;
    return pkg::protoToCardImpl(m_backend, proto, cardOut, rawSize, protoBuf,
                                compressedBuf);
  }

  bool cardToItem(uint32_t rawSize, ConstBuffer cardData, ItemPtr &item,
                  Buffer &protoBuf) {
    ProtoMessage proto;
    if (!pkg::cardToProtoImpl(m_backend, rawSize, cardData, proto, protoBuf))
      return false;
    QVector<FittingPtr> dummy;
    return pkg::protoToItemImpl(m_backend, proto, item, dummy);
  }

  std::string itemToQrPayload(const ItemPtr &item,
                              const QVector<FittingPtr> &fittings) {
    return pkg::itemToQrPayloadImpl(m_backend, item, fittings);
  }
  bool qrPayloadToItem(const std::string &base45Payload, ItemPtr &item,
                       QVector<FittingPtr> &fittings) {
    ProtoMessage proto = pkg::qrToProtoImpl(m_backend, base45Payload);
    return pkg::protoToItemImpl(m_backend, proto, item, fittings);
  }

  // 仍然暴露底层 proto <-> qr/card，方便调试
  using Low = PcPackage; // 可选：直接复用 PcPackage 的接口风格

private:
  DefaultBackend m_default; // Qt 侧仍走 PC 的默认后端
  Backend &m_backend;
};

} // namespace item_io
#endif // QT_CORE_LIB

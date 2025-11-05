// PcPackage.h
#pragma once
#include "Backend.h"
#include "PackageCommon.hpp"
#if !defined(PB_PROTO_HEADER_VERSION)
#include "DefaultBackend.hpp" // Google Protobuf 版后端
#endif

namespace item_io {

class PcPackage {
public:
  explicit PcPackage(Backend *custom = nullptr)
#if !defined(PB_PROTO_HEADER_VERSION)
      : m_backend(custom ? *custom : m_default)
#else
      : m_backend(requireBackend(custom))
#endif
  {
  }

  Backend &backend() { return m_backend; }
  const Backend &backend() const { return m_backend; }

  // proto <-> card
  bool protoToCard(const ProtoMessage &proto, Buffer &cardOut,
                   uint32_t &rawSize, Buffer &protoBuf, Buffer &compressedBuf) {
    return pkg::protoToCardImpl(m_backend, proto, cardOut, rawSize, protoBuf,
                                compressedBuf);
  }
  bool cardToProto(uint32_t rawSize, ConstBuffer cardData, ProtoMessage &proto,
                   Buffer &protoBuf) {
    return pkg::cardToProtoImpl(m_backend, rawSize, cardData, proto, protoBuf);
  }

  // proto <-> qr (Buffer)
  bool protoToQr(const ProtoMessage &proto, Buffer &qrOut, Buffer &protoBuf,
                 Buffer &compressedBuf) {
    return pkg::protoToQrImpl(m_backend, proto, qrOut, protoBuf, compressedBuf);
  }
  bool qrToProto(ConstBuffer qrPayload, ProtoMessage &proto,
                 Buffer &compressedBuf, Buffer &protoBuf) {
    return pkg::qrToProtoImpl(m_backend, qrPayload, proto, compressedBuf,
                              protoBuf);
  }

  // proto <-> qr (string)
  std::string protoToQr(const ProtoMessage &proto) {
    return pkg::protoToQrImpl(m_backend, proto);
  }
  ProtoMessage qrToProto(const std::string &base45Payload) {
    return pkg::qrToProtoImpl(m_backend, base45Payload);
  }

  // proto <-> card (string)
  CardPayload protoToCard(const ProtoMessage &proto) {
    return pkg::protoToCardImpl(m_backend, proto);
  }
  ProtoMessage cardToProto(uint32_t rawSize, const std::string &compressed) {
    return pkg::cardToProtoImpl(m_backend, rawSize, compressed);
  }

private:
#if defined(PB_PROTO_HEADER_VERSION)
  static Backend &requireBackend(Backend *custom) {
    if (!custom)
      ITEM_CODEC_THROW("PcPackage requires an explicit backend when PB_PROTO_HEADER_VERSION is defined");
    return *custom;
  }
#endif
#if !defined(PB_PROTO_HEADER_VERSION)
  DefaultBackend m_default; // PC 端默认 Google Protobuf
#endif
  Backend &m_backend;
};

} // namespace item_io

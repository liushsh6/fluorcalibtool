// Real fixed-buffer package entry points for compiler resource inspection.
// Scratch bytes and the input/output message are owned by the firmware caller.
#include "database/codec/Package.hpp"
#include "package.pb.h"
bool packageEncodeQr(const fluor_ItemPackage &message, item_io::Buffer &out,
                     uint8_t *raw, size_t rawCapacity, uint8_t *cmp,
                     size_t cmpCapacity) {
  item_io::McuPackage package;
  package.setScratch(raw, rawCapacity, cmp, cmpCapacity);
  return package.protoToQr(message, out);
}
bool packageDecodeQr(item_io::ConstBuffer input, fluor_ItemPackage &out,
                     uint8_t *raw, size_t rawCapacity, uint8_t *cmp,
                     size_t cmpCapacity) {
  item_io::McuPackage package;
  package.setScratch(raw, rawCapacity, cmp, cmpCapacity);
  return package.qrToProto(input, out);
}
bool packageDecodeCard(item_io::ConstBuffer input, fluor_ItemPackage &out,
                       uint8_t *raw, size_t rawCapacity) {
  item_io::McuPackage package;
  package.setRawScratch(raw, rawCapacity);
  return package.cardToProto(input, out);
}

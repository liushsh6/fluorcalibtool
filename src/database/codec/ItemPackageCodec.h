#pragma once
#include "database/po/ItemPo.h"
class ItemPackageCodec {
public:
  static bool encodeQr(const ItemPo &, QByteArray &, QString *error = nullptr);
  static bool decodeQr(const QByteArray &, ItemPo &, QString *error = nullptr);
  // capacity is all writable card bytes, including CardReader's six-byte
  // envelope.
  static bool encodeCard(const ItemPo &, qsizetype capacity, QByteArray &,
                         QString *error = nullptr);
  static bool decodeCard(const QByteArray &, ItemPo &,
                         QString *error = nullptr);
};

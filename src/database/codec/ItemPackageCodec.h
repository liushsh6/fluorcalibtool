#pragma once
#include "database/po/ItemPo.h"
class ItemPackageCodec {
public:
  static bool encodeQr(const ItemPo &, QByteArray &, QString *error = nullptr,
                       bool *usedFallback = nullptr);
  static bool decodeQr(const QByteArray &, ItemPo &, QString *error = nullptr);
  // FluorReagent uses the same V2 Base45 frame without the QR size limit.
  static constexpr int MaxReagentFileBytes = 1024 * 1024;
  static bool encodeReagentFile(const ItemPo &, QByteArray &,
                                QString *error = nullptr);
  static bool decodeReagentFile(const QByteArray &, ItemPo &,
                                QString *error = nullptr);
  // capacity is all writable card bytes, including CardReader's six-byte
  // envelope.
  static bool encodeCard(const ItemPo &, qsizetype capacity, QByteArray &,
                         QString *error = nullptr);
  static bool decodeCard(const QByteArray &, ItemPo &,
                         QString *error = nullptr);
};

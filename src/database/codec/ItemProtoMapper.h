#pragma once
#include "database/po/ItemPo.h"
#include "package.pb.h"
class ItemProtoMapper {
public:
  static bool toProto(const ItemPo &, fluor::ItemPackage &,
                      QString *error = nullptr);
  static bool fromProto(const fluor::ItemPackage &, ItemPo &,
                        QString *error = nullptr);
};

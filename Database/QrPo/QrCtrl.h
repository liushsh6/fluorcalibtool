#ifndef QRCTRL_H
#define QRCTRL_H

#include "Database/Po/ItemGroupPo.h"
#include "Database/QrPo/QrModel.h"

class QrCtrl {
 public:
  static void convertItemGroupToQrModel(const ItemGroupPtr &src, QrModel &dst);
};

#endif  // QRCTRL_H

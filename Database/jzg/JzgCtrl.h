#ifndef JZGCTRL_H
#define JZGCTRL_H

#include "Database/Po/ItemGroupPo.h"
#include "JzgCardData.h"

class JzgCtrl {
 public:
  JzgCtrl();

  static JzgCardData fromItemGroupPtr(ItemGroupPtr igPtr);
};

#endif  // JZGCTRL_H

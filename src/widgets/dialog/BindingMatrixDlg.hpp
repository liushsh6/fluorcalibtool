#pragma once
#include "database/po/CalibrationBindingPo.h"
#include <QWidget>

namespace calibration_ui {
bool editBindings(const ItemPtr &item,
                  CalibrationBindingPtrVect &deletedBindings,
                  RangePtrVect &deletedRanges,
                  QWidget *parent);
}

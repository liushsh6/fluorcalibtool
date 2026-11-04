#pragma once

#include "database/po/CalibrationBindingPo.h"
#include "database/po/RangeProfilePo.h"
#include <QWidget>

namespace calibration_ui {
// Apply changes only after the user accepts a fully validated dialog.
// Deleted persisted children are returned for one transactional save by the page.
bool editConfiguration(const ItemPtr &item,
                       CalibrationBindingPtrVect &deletedBindings,
                       RangeProfilePtrVect &deletedProfiles,
                       RangePtrVect &deletedRanges,
                       QWidget *parent);
}

#pragma once

#include "database/po/ItemPo.h"

enum class ValidationMode {
  Draft,
  Export
}; // 草稿校验；导出时额外要求协议容量、曲线域和绑定完整性。
// 输入校验检查本模块字段与协议容量；不要求已拟合、可反算或完整绑定。
enum class ValidationModule { Project, Calibration, Measurement, Card };
struct ValidationError {
  QString path;    // 出错字段路径，可包含集合下标，如 subItems[0].formulaType。
  QString message; // 该字段未满足的业务或协议约束说明。
};
struct ItemValidationResult {
  QVector<ValidationError> errors; // 本次校验收集的全部错误；为空表示校验通过。
  bool isValid() const { return errors.isEmpty(); }
  explicit operator bool() const { return isValid(); }
  QString message() const;
  QString userMessage() const; // 只向用户展示首条错误，路径供界面定位。
};
ItemValidationResult validateItem(const ItemPo &document,
                                  ValidationMode mode = ValidationMode::Draft);

ItemValidationResult validateModuleInputs(const ItemPo &document,
                                          ValidationModule module);
ItemValidationResult validateProjectMetadata(const ItemPo &document);
ItemValidationResult validateCalibrationConfiguration(const ItemPo &document);

#pragma once

#include "database/po/ItemPo.h"

enum class ValidationMode {
  Draft,
  Export
}; // 草稿校验；导出时额外要求协议容量和绑定完整性。
struct ValidationError {
  QString path;    // 出错字段路径，可包含集合下标，如 subItems[0].formulaType。
  QString message; // 该字段未满足的业务或协议约束说明。
};
struct ItemValidationResult {
  QVector<ValidationError> errors; // 本次校验收集的全部错误；为空表示校验通过。
  bool isValid() const { return errors.isEmpty(); }
  explicit operator bool() const { return isValid(); }
  QString message() const;
};
ItemValidationResult validateItem(const ItemPo &document,
                                  ValidationMode mode = ValidationMode::Draft);

#include "DoubleSpinBoxDelegate.h"

#include <QDoubleSpinBox>

DoubleSpinBoxDelegate::DoubleSpinBoxDelegate(QObject *parent)
    : QStyledItemDelegate{parent} {}

QWidget *DoubleSpinBoxDelegate::createEditor(QWidget *parent,
                                             const QStyleOptionViewItem &option,
                                             const QModelIndex &index) const {
  QDoubleSpinBox *editor = new QDoubleSpinBox(parent);
  editor->setMaximum(2550);
  editor->setDecimals(5);
  return editor;
}

void DoubleSpinBoxDelegate::setEditorData(QWidget *editor,
                                          const QModelIndex &index) const {
  auto value = index.model()->data(index).toDouble();
  QDoubleSpinBox *lineEdit = static_cast<QDoubleSpinBox *>(editor);
  lineEdit->setValue(value);
}

void DoubleSpinBoxDelegate::setModelData(QWidget *editor,
                                         QAbstractItemModel *model,
                                         const QModelIndex &index) const {
  QDoubleSpinBox *lineEdit = static_cast<QDoubleSpinBox *>(editor);
  auto value = lineEdit->value();
  model->setData(index, value);
}

#include "SpinBoxDelegate.h"

#include <QSpinBox>

SpinBoxDelegate::SpinBoxDelegate(QObject *parent)
    : QStyledItemDelegate{parent} {}

QWidget *SpinBoxDelegate::createEditor(QWidget *parent,
                                       const QStyleOptionViewItem &option,
                                       const QModelIndex &index) const {
  QSpinBox *editor = new QSpinBox(parent);
  editor->setMaximum(600);
  editor->setButtonSymbols(QAbstractSpinBox::NoButtons);
  return editor;
}

void SpinBoxDelegate::setEditorData(QWidget *editor,
                                    const QModelIndex &index) const {
  auto value = index.model()->data(index).toInt();
  QSpinBox *lineEdit = static_cast<QSpinBox *>(editor);
  lineEdit->setValue(value);
}

void SpinBoxDelegate::setModelData(QWidget *editor, QAbstractItemModel *model,
                                   const QModelIndex &index) const {
  QSpinBox *lineEdit = static_cast<QSpinBox *>(editor);
  auto value = lineEdit->value();
  model->setData(index, value);
}

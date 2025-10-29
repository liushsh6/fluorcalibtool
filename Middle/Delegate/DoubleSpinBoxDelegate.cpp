#include "DoubleSpinBoxDelegate.h"

DoubleSpinBoxDelegate::DoubleSpinBoxDelegate(QObject *parent)
    : QStyledItemDelegate{parent}, m_decimals(5) {}

DoubleSpinBoxDelegate::DoubleSpinBoxDelegate(int dec, QObject *parent)
    : QStyledItemDelegate{parent} {
  m_decimals = dec;
}

void DoubleSpinBoxDelegate::setDecimals(int dec) { m_decimals = dec; }

void DoubleSpinBoxDelegate::setRange(double min, double max) {
  m_min = min;
  m_max = max;
}

QWidget *DoubleSpinBoxDelegate::createEditor(QWidget *parent,
                                             const QStyleOptionViewItem &option,
                                             const QModelIndex &index) const {
  QDoubleSpinBox *editor = new QDoubleSpinBox(parent);
  editor->setMaximum(2550);
  editor->setRange(m_min, m_max);
  editor->setButtonSymbols(QAbstractSpinBox::NoButtons);
  return editor;
}

void DoubleSpinBoxDelegate::setEditorData(QWidget *editor,
                                          const QModelIndex &index) const {
  auto value = index.model()->data(index).toDouble();
  QDoubleSpinBox *lineEdit = static_cast<QDoubleSpinBox *>(editor);
  lineEdit->setDecimals(m_decimals);
  lineEdit->setValue(value);
}

void DoubleSpinBoxDelegate::setModelData(QWidget *editor,
                                         QAbstractItemModel *model,
                                         const QModelIndex &index) const {
  QDoubleSpinBox *lineEdit = static_cast<QDoubleSpinBox *>(editor);
  lineEdit->setDecimals(m_decimals);
  auto value = lineEdit->value();
  model->setData(index, value);
}

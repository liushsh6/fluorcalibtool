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
  editor->setDecimals(m_decimals);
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

QString DoubleSpinBoxDelegate::displayText(const QVariant &value,
                                           const QLocale &locale) const {
  bool ok = false;
  const double number = value.toDouble(&ok);
  if (!ok)
    return QStyledItemDelegate::displayText(value, locale);

  QString text = locale.toString(number, 'f', m_decimals);
  const QChar decPoint = locale.decimalPoint();
  const int decPos = text.indexOf(decPoint);
  if (decPos != -1) {
    int last = text.size() - 1;
    while (last > decPos && text.at(last) == QLatin1Char('0'))
      --last;
    if (last == decPos)
      --last; // drop trailing decimal point
    text.truncate(last + 1);
  }

  return text;
}

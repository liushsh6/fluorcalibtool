#include "DoubleSpinBoxDelegate.h"

#include <cmath>
#include <QLineEdit>

namespace {
constexpr auto kInitialEditorValue = "initialEditorValue";
constexpr auto kInitialEditorBlank = "initialEditorBlank";
constexpr auto kEditorTextEdited = "editorTextEdited";
}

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
  editor->setDecimals(m_decimals);
  editor->setRange(m_min, m_max);
  editor->setButtonSymbols(QAbstractSpinBox::NoButtons);
  if (auto *line = editor->findChild<QLineEdit *>())
    connect(line, &QLineEdit::textEdited, editor, [editor] {
      editor->setProperty(kEditorTextEdited, true);
    });
  return editor;
}

void DoubleSpinBoxDelegate::setEditorData(QWidget *editor,
                                          const QModelIndex &index) const {
  auto value = index.model()->data(index).toDouble();
  QDoubleSpinBox *lineEdit = static_cast<QDoubleSpinBox *>(editor);
  lineEdit->setDecimals(m_decimals);
  lineEdit->setValue(value);
  lineEdit->setProperty(kInitialEditorValue, lineEdit->value());
  const auto stored = index.data(Qt::EditRole);
  lineEdit->setProperty(kInitialEditorBlank,
                        !stored.isValid() || stored.toString().trimmed().isEmpty());
  lineEdit->setProperty(kEditorTextEdited, false);
}

void DoubleSpinBoxDelegate::setModelData(QWidget *editor,
                                         QAbstractItemModel *model,
                                         const QModelIndex &index) const {
  QDoubleSpinBox *lineEdit = static_cast<QDoubleSpinBox *>(editor);
  const double value = lineEdit->value();
  const auto initial = lineEdit->property(kInitialEditorValue);
  // Opening a rounded or clamped editor must preserve the stored value.
  if (initial.isValid() && value == initial.toDouble() &&
      !(lineEdit->property(kInitialEditorBlank).toBool() &&
        lineEdit->property(kEditorTextEdited).toBool()))
    return;
  model->setData(index, value);
}

QString DoubleSpinBoxDelegate::displayText(const QVariant &value,
                                           const QLocale &locale) const {
  bool ok = false;
  const double number = value.toDouble(&ok);
  if (!ok)
    return QStyledItemDelegate::displayText(value, locale);
  if (number != 0.0 && std::abs(number) < std::pow(10.0, -m_decimals))
    return locale.toString(number, 'g', QLocale::FloatingPointShortest);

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

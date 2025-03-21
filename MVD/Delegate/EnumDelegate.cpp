#include "EnumDelegate.h"

#include <QComboBox>

EnumDelegate::EnumDelegate(QMap<int, QString> enumValue, QObject *parent)
    : QStyledItemDelegate{parent}, m_enumValue(enumValue) {}

void EnumDelegate::setEnable(bool en) { m_enable = en; }

QWidget *EnumDelegate::createEditor(QWidget *parent,
                                    const QStyleOptionViewItem &option,
                                    const QModelIndex &index) const {
  QComboBox *editor = new QComboBox(parent);
  editor->setEnabled(m_enable);
  for (const auto &key : m_enumValue.keys()) {
    editor->addItem(m_enumValue[key], static_cast<int>(key));
  }
  return editor;
}

void EnumDelegate::setEditorData(QWidget *editor,
                                 const QModelIndex &index) const {
  int value = index.model()->data(index, Qt::EditRole).toInt();
  QComboBox *comboBox = static_cast<QComboBox *>(editor);
  int comboIndex = comboBox->findData(value);
  if (comboIndex >= 0) {
    comboBox->setCurrentIndex(comboIndex);
  }
}

void EnumDelegate::setModelData(QWidget *editor, QAbstractItemModel *model,
                                const QModelIndex &index) const {
  QComboBox *comboBox = static_cast<QComboBox *>(editor);
  int value = comboBox->currentData().toInt();
  model->setData(index, value, Qt::EditRole);
}

void EnumDelegate::updateEditorGeometry(QWidget *editor,
                                        const QStyleOptionViewItem &option,
                                        const QModelIndex &index) const {
  editor->setGeometry(option.rect);
}

QString EnumDelegate::displayText(const QVariant &value,
                                  const QLocale &locale) const {
  return m_enumValue.value(value.toInt());
}

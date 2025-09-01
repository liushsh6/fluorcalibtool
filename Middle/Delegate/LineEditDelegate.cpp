#include "LineEditDelegate.h"

#include <QLineEdit>

LineEditDelegate::LineEditDelegate(QString reg, QObject *parent)
    : QStyledItemDelegate{parent}, m_len(65535) {
  m_validator = new QRegularExpressionValidator(QRegularExpression(reg), this);
}

LineEditDelegate::LineEditDelegate(int len, QString reg, QObject *parent)
    : QStyledItemDelegate{parent}, m_len(len) {
  m_validator = new QRegularExpressionValidator(QRegularExpression(reg), this);
}

QWidget *LineEditDelegate::createEditor(QWidget *parent,
                                        const QStyleOptionViewItem &option,
                                        const QModelIndex &index) const {
  QLineEdit *editor = new QLineEdit(parent);
  editor->setValidator(m_validator);
  editor->setMaxLength(m_len);
  return editor;
}

void LineEditDelegate::setEditorData(QWidget *editor,
                                     const QModelIndex &index) const {
  auto value = index.model()->data(index).toString();
  QLineEdit *lineEdit = static_cast<QLineEdit *>(editor);
  lineEdit->setText(value);
}

void LineEditDelegate::setModelData(QWidget *editor, QAbstractItemModel *model,
                                    const QModelIndex &index) const {
  QLineEdit *lineEdit = static_cast<QLineEdit *>(editor);
  auto value = lineEdit->text();
  model->setData(index, value);
}

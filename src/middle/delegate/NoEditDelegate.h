#ifndef NOEDITDELEGATE_H
#define NOEDITDELEGATE_H

#include <QStyledItemDelegate>

class NoEditDelegate : public QStyledItemDelegate {
 public:
  QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option,
                        const QModelIndex &index) const override {
    return nullptr;
    return QStyledItemDelegate::createEditor(parent, option, index);
  }
};

#endif  // NOEDITDELEGATE_H

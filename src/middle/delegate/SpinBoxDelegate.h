#ifndef SPINBOXDELEGATE_H
#define SPINBOXDELEGATE_H

#include <QStyledItemDelegate>

class SpinBoxDelegate : public QStyledItemDelegate {
  Q_OBJECT
 public:
  explicit SpinBoxDelegate(QObject *parent = nullptr);

  void setMaximum(int maximum);

  QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option,
                        const QModelIndex &index) const override;

  void setEditorData(QWidget *editor, const QModelIndex &index) const override;

  void setModelData(QWidget *editor, QAbstractItemModel *model,
                    const QModelIndex &index) const override;

 private:
  int m_maximum = 600;
};

#endif  // SPINBOXDELEGATE_H

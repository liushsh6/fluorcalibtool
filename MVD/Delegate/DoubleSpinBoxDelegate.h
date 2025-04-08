#ifndef DOUBLESPINBOXDELEGATE_H
#define DOUBLESPINBOXDELEGATE_H

#include <QDoubleSpinBox>
#include <QStyledItemDelegate>

class DoubleSpinBoxDelegate : public QStyledItemDelegate {
  Q_OBJECT
 public:
  explicit DoubleSpinBoxDelegate(QObject *parent = nullptr);
  DoubleSpinBoxDelegate(int dec, QObject *parent = nullptr);

  void setDecimals(int dec);

  QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option,
                        const QModelIndex &index) const override;

  void setEditorData(QWidget *editor, const QModelIndex &index) const override;

  void setModelData(QWidget *editor, QAbstractItemModel *model,
                    const QModelIndex &index) const override;

 private:
  int m_decimals;
};

#endif  // DOUBLESPINBOXDELEGATE_H

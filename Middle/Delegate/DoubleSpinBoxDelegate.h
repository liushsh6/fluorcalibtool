#ifndef DOUBLESPINBOXDELEGATE_H
#define DOUBLESPINBOXDELEGATE_H

#include <QDoubleSpinBox>
#include <QLocale>
#include <QStyledItemDelegate>

class DoubleSpinBoxDelegate : public QStyledItemDelegate {
  Q_OBJECT
 public:
  explicit DoubleSpinBoxDelegate(QObject *parent = nullptr);
  DoubleSpinBoxDelegate(int dec, QObject *parent = nullptr);

  void setDecimals(int dec);
  void setRange(double min, double max);

  QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option,
                        const QModelIndex &index) const override;

  void setEditorData(QWidget *editor, const QModelIndex &index) const override;

  void setModelData(QWidget *editor, QAbstractItemModel *model,
                    const QModelIndex &index) const override;

  QString displayText(const QVariant &value,
                      const QLocale &locale) const override;

 private:
  int m_decimals;
  double m_min = 0;
  double m_max = 2550;
};

#endif  // DOUBLESPINBOXDELEGATE_H

#ifndef LINEEDITDELEGATE_H
#define LINEEDITDELEGATE_H

#include <QRegularExpressionValidator>
#include <QStyledItemDelegate>

class LineEditDelegate : public QStyledItemDelegate {
  Q_OBJECT
 public:
  explicit LineEditDelegate(QString reg = "^[A-Za-z0-9_-]+$",
                            QObject *parent = nullptr);
  LineEditDelegate(int len, QString reg = "^[A-Za-z0-9_-]+$",
                   QObject *parent = nullptr);
  QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option,
                        const QModelIndex &index) const override;

  void setEditorData(QWidget *editor, const QModelIndex &index) const override;

  void setModelData(QWidget *editor, QAbstractItemModel *model,
                    const QModelIndex &index) const override;

 private:
  int m_len;
  QRegularExpressionValidator *m_validator;
};

#endif  // LINEEDITDELEGATE_H

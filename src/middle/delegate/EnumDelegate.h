#ifndef ENUMDELEGATE_H
#define ENUMDELEGATE_H

#include <QComboBox>
#include <QStyledItemDelegate>

class EnumDelegate : public QStyledItemDelegate {
  Q_OBJECT
 public:
  explicit EnumDelegate(QMap<int, QString> enumValue,
                        QObject *parent = nullptr);

  void setEnable(bool en);

  QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option,
                        const QModelIndex &index) const override;

  void setEditorData(QWidget *editor, const QModelIndex &index) const override;

  void setModelData(QWidget *editor, QAbstractItemModel *model,
                    const QModelIndex &index) const override;

  void updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option,
                            const QModelIndex &index) const override;

  QString displayText(const QVariant &value,
                      const QLocale &locale) const override;

 private:
  bool m_enable = true;
  QMap<int, QString> m_enumValue;
};

#endif  // ENUMDELEGATE_H

#ifndef COMBOBOXDELEGATE_H
#define COMBOBOXDELEGATE_H

#include <QApplication>
#include <QComboBox>
#include <QStyle>
#include <QStyledItemDelegate>

class ComboBoxDelegate : public QStyledItemDelegate {
  Q_OBJECT
 public:
  // 使用 QList<QPair<显示文本, 用户数据>> 初始化
  explicit ComboBoxDelegate(const QMap<QVariant, QString>& items,
                            QObject* parent = nullptr)
      : QStyledItemDelegate(parent), m_valueToText(items) {}

  QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem& option,
                        const QModelIndex& index) const override {
    QComboBox* editor = new QComboBox(parent);
    for (const auto& key : m_valueToText.keys()) {
      editor->addItem(m_valueToText[key], key);
    }

    auto* self = const_cast<ComboBoxDelegate*>(this);

    // 1) 用户选择时提交
    QObject::connect(editor, QOverload<int>::of(&QComboBox::activated), self,
                     [editor, self](int) {
                       emit self->commitData(editor);
                       emit self->closeEditor(editor,
                                              QAbstractItemDelegate::NoHint);
                     });
    // 2) 索引变化也提交（有些样式下 activated 不触发）
    QObject::connect(editor,
                     QOverload<int>::of(&QComboBox::currentIndexChanged), self,
                     [editor, self](int) { emit self->commitData(editor); });

    return editor;
  }

  void setEditorData(QWidget* editor, const QModelIndex& index) const override {
    QComboBox* comboBox = static_cast<QComboBox*>(editor);
    QVariant currentData = index.data(Qt::EditRole);
    int idx = comboBox->findData(currentData);
    if (idx >= 0) comboBox->setCurrentIndex(idx);
  }

  void setModelData(QWidget* editor, QAbstractItemModel* model,
                    const QModelIndex& index) const override {
    QComboBox* comboBox = static_cast<QComboBox*>(editor);
    model->setData(index, comboBox->currentData(), Qt::EditRole);
  }

  void paint(QPainter* painter, const QStyleOptionViewItem& option,
             const QModelIndex& index) const override {
    // 获取存储的数据值
    QVariant data = index.data(Qt::EditRole);
    QString displayText = m_valueToText.value(data, data.toString());

    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);
    opt.text = displayText;

    const QWidget* widget = opt.widget;
    const QStyle* style = widget ? widget->style() : QApplication::style();
    style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, widget);
  }

  // 动态更新选项
  void updateItems(const QList<QPair<QString, QVariant>>& newItems) {
    ComboBoxDelegate::updateItems(newItems);
    m_valueToText.clear();
    for (const auto& item : newItems) {
      m_valueToText[item.second] = item.first;
    }
  }

 private:
  QMap<QVariant, QString> m_valueToText;
};

#endif  // COMBOBOXDELEGATE_H

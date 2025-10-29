#ifndef COMBOBOXDELEGATE_H
#define COMBOBOXDELEGATE_H

#include <QApplication>
#include <QComboBox>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QSizePolicy>

class ComboBoxDelegate : public QStyledItemDelegate {
  Q_OBJECT
 public:
  // 使用 QList<QPair<显示文本, 用户数据>> 初始化
  explicit ComboBoxDelegate(const QMap<QVariant, QString>& items,
                            QObject* parent = nullptr, int minRowHeight = 25)
      : QStyledItemDelegate(parent), m_valueToText(items),
        m_minRowHeight(minRowHeight) {}

  QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem& option,
                        const QModelIndex& index) const override {
    QComboBox* editor = new QComboBox(parent);
    for (const auto& key : m_valueToText.keys()) {
      editor->addItem(m_valueToText[key], key);
    }

    editor->setMinimumHeight(m_minRowHeight);
    editor->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    editor->setProperty("embeddedViewCombo", true);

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

  QSize sizeHint(const QStyleOptionViewItem& option,
                 const QModelIndex& index) const override {
    QStyleOptionViewItem opt(option);
    initStyleOption(&opt, index);
    QSize size = QStyledItemDelegate::sizeHint(opt, index);
    if (size.height() < m_minRowHeight) {
      size.setHeight(m_minRowHeight);
    }
    return size;
  }

  void updateEditorGeometry(QWidget* editor,
                            const QStyleOptionViewItem& option,
                            const QModelIndex& index) const override {
    QStyleOptionViewItem opt(option);
    initStyleOption(&opt, index);
    const QWidget* widget = opt.widget;
    const QStyle* style = widget ? widget->style() : QApplication::style();
    QRect rect = style->subElementRect(QStyle::SE_ItemViewItemText, &opt, widget);
    if (!rect.isValid())
      rect = opt.rect;
    int height = rect.height();
    if (height < m_minRowHeight) {
      height = m_minRowHeight;
      rect.setHeight(height);
    }
    editor->setGeometry(rect);
    editor->setFixedHeight(height);
  }

  // 动态更新选项
  void updateItems(const QList<QPair<QString, QVariant>>& newItems) {
    m_valueToText.clear();
    for (const auto& item : newItems) {
      m_valueToText[item.second] = item.first;
    }
  }

 private:
  QMap<QVariant, QString> m_valueToText;
  int m_minRowHeight;
};

#endif  // COMBOBOXDELEGATE_H

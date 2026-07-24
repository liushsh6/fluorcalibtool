#pragma once
#include <QApplication>
#include <QPainter>
#include <QStyleOptionViewItem>
#include <QStyledItemDelegate>

class RoundedItemDelegate : public QStyledItemDelegate {
  Q_OBJECT
public:
  explicit RoundedItemDelegate(QObject *parent = nullptr, int radius = 6,
                               int inset = 2, int minRowHeight = 22)
      : QStyledItemDelegate(parent), m_radius(radius), m_inset(inset),
        m_minRowHeight(minRowHeight) {}

  QSize sizeHint(const QStyleOptionViewItem &opt,
                 const QModelIndex &idx) const override {
    QSize s = QStyledItemDelegate::sizeHint(opt, idx);
    if (s.height() < m_minRowHeight)
      s.setHeight(m_minRowHeight);
    return s;
  }

  void paint(QPainter *p, const QStyleOptionViewItem &option,
             const QModelIndex &index) const override {
    QStyleOptionViewItem opt(option);
    initStyleOption(&opt, index);

    // 先画我们自己的圆角背景（选中/hover）
    const bool selected = opt.state.testFlag(QStyle::State_Selected);
    const bool hovered = opt.state.testFlag(QStyle::State_MouseOver);

    if (selected || hovered) {
      p->save();
      p->setRenderHint(QPainter::Antialiasing, true);
      QRect r = opt.rect.adjusted(m_inset, m_inset, -m_inset, -m_inset);

      QColor bg = selected ? opt.palette.highlight().color()
                           : QColor(0, 0, 0, 20); // hover 的轻微色
      p->setPen(Qt::NoPen);
      p->setBrush(bg);
      p->drawRoundedRect(r, m_radius, m_radius);
      p->restore();
    }

    // 再让 Qt 画文本/图标/复选框等（使用我们刚才画好的背景）
    QStyledItemDelegate::paint(p, opt, index);
  }

private:
  int m_radius;
  int m_inset;
  int m_minRowHeight;
};

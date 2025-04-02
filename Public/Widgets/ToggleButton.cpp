#include "ToggleButton.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QStyleOption>

#include "Public/Utils/MacrosLog.h"

ToggleButton::ToggleButton(QWidget *parent)
    : QFrame(parent),
      m_leftText(tr("开")),
      m_rightText(tr("关")),
      m_isLeftSelected(true) {}

void ToggleButton::setText(const QString &left, const QString &right) {
  m_leftText = left;
  m_rightText = right;
  update();
}

void ToggleButton::setLeftText(const QString &text) {
  m_leftText = text;
  update();
}

void ToggleButton::setRightText(const QString &text) {
  m_rightText = text;
  update();
}

QColor ToggleButton::getCheckedColor() const { return m_checkedColor; }

void ToggleButton::setCheckedColor(const QColor &color) {
  m_checkedColor = color;
}

void ToggleButton::setChecked(bool ck) { m_isLeftSelected = ck; }

bool ToggleButton::isChecked() const { return m_isLeftSelected; }

void ToggleButton::paintEvent(QPaintEvent *event) {
  // 获取qss中相关信息
  QStyleOptionFrame opt;
  opt.initFrom(this);
  //  int borderWidth =
  //      style()->pixelMetric(QStyle::PM_DefaultFrameWidth, &opt, this);

  QColor bgColor = opt.palette.color(QPalette::Window);
  QColor fgColor = opt.palette.color(QPalette::WindowText);

  // 绘制图形
  QPainter painter(this);
  painter.setRenderHint(QPainter::Antialiasing);
  QRect leftRect(1, 1, width() / 2, height() - 1);
  QRect rightRect(width() / 2, 1, width() / 2 + width() % 2, height() - 1);
  QPainterPath leftPath = createLeftRoundedRect(leftRect, 4);
  QPainterPath rightPath = createRightRoundedRect(rightRect, 4);

  if (m_isLeftSelected) {
    painter.fillPath(leftPath, m_checkedColor);
    painter.fillPath(rightPath, bgColor);
    painter.setPen(fgColor);
    painter.drawText(leftRect, Qt::AlignCenter, m_leftText);
    painter.setPen(Qt::black);
    painter.drawText(rightRect, Qt::AlignCenter, m_rightText);
  } else {
    painter.fillPath(leftPath, bgColor);
    painter.fillPath(rightPath, m_checkedColor);
    painter.setPen(Qt::black);
    painter.drawText(leftRect, Qt::AlignCenter, m_leftText);
    painter.setPen(fgColor);
    painter.drawText(rightRect, Qt::AlignCenter, m_rightText);
  }

  painter.setPen(Qt::NoPen);
  painter.drawRoundedRect(rect(), 10, 5);

  QFrame::paintEvent(event);
}

void ToggleButton::mousePressEvent(QMouseEvent *event) {
  if (event->button() == Qt::LeftButton) {
    if (event->pos().x() <= width() / 2) {
      if (!m_isLeftSelected) {
        m_isLeftSelected = true;
        emit toggled(true);
        update();
      }
    } else {
      if (m_isLeftSelected) {
        m_isLeftSelected = false;
        emit toggled(false);
        update();
      }
    }
  }
}

QPainterPath ToggleButton::createLeftRoundedRect(const QRect &rect,
                                                 int radius) {
  QPainterPath path;
  path.moveTo(rect.bottomRight());
  path.lineTo(rect.topRight());
  path.lineTo(rect.topLeft() + QPoint(radius, 0));
  path.arcTo(QRect(rect.topLeft(), QSize(2 * radius, 2 * radius)), 90, 90);
  path.lineTo(rect.bottomLeft() - QPoint(0, radius));
  path.arcTo(QRect(rect.bottomLeft() - QPoint(0, 2 * radius),
                   QSize(2 * radius, 2 * radius)),
             180, 90);
  path.closeSubpath();
  return path;
}

QPainterPath ToggleButton::createRightRoundedRect(const QRect &rect,
                                                  int radius) {
  QPainterPath path;
  path.moveTo(rect.topLeft());
  path.lineTo(rect.bottomLeft());
  path.lineTo(rect.bottomRight() - QPoint(radius, 0));
  path.arcTo(QRect(rect.bottomRight() - QPoint(radius * 2, radius * 2),
                   QSize(2 * radius, 2 * radius)),
             270, 90);
  path.lineTo(rect.topRight() + QPoint(0, radius));
  path.arcTo(QRect(rect.topRight() - QPoint(radius * 2, 0),
                   QSize(2 * radius, 2 * radius)),
             0, 90);

  path.closeSubpath();
  return path;
}

/*
ToggleButton *toggle = new ToggleButton(this);
toggle->setLeftText("Option 1");
toggle->setRightText("Option 2");
toggle->setGeometry(50, 50, 200, 50);
connect(toggle, &ToggleButton::toggled, [=](bool isLeftSelected) {
    LOG_DEBUG << (isLeftSelected ? "Left option selected" : "Right option
selected");
});

*/

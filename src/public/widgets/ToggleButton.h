#ifndef TOGGLEBUTTON_H
#define TOGGLEBUTTON_H

#include <QFrame>

class ToggleButton : public QFrame {
  Q_OBJECT
  Q_PROPERTY(QColor checkedColor READ getCheckedColor WRITE setCheckedColor)

 public:
  explicit ToggleButton(QWidget *parent = nullptr);
  void setText(const QString &left, const QString &right);
  void setLeftText(const QString &text);
  void setRightText(const QString &text);
  bool isChecked() const;
  void setChecked(bool ck);

 public:
  QColor getCheckedColor() const;
  void setCheckedColor(const QColor &color);

 signals:
  void toggled(bool isLeftSelected);

 protected:
  void paintEvent(QPaintEvent *event) override;
  void mousePressEvent(QMouseEvent *event) override;

 private:
  QPainterPath createLeftRoundedRect(const QRect &rect, int radius);
  QPainterPath createRightRoundedRect(const QRect &rect, int radius);

 private:
  QString m_leftText;
  QString m_rightText;
  bool m_isLeftSelected;
  QColor m_checkedColor;
};

#endif  // TOGGLEBUTTON_H

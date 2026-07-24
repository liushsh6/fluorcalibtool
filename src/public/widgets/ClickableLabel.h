#ifndef CLICKABLELABEL_H
#define CLICKABLELABEL_H

#include <QLabel>

class ClickableLabel : public QLabel {
  Q_OBJECT
 public:
  explicit ClickableLabel(QWidget *parent = nullptr) : QLabel(parent) {
    setFixedSize(50, 25);  // 小圆点大小
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);
    setStatus(false);
  }

  void setStatus(bool on) {
    m_isOn = on;
    if (on) {
      setStyleSheet("background:green;border-radius:8px;");
    } else {
      setStyleSheet("background:#c00;border-radius:8px;");
    }
  }

 signals:
  void clicked();

 protected:
  void mousePressEvent(QMouseEvent *) override { emit clicked(); }

 private:
  bool m_isOn;
};
#endif  // CLICKABLELABEL_H

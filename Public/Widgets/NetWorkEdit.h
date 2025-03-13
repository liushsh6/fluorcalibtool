#ifndef NETWORKEDIT_H
#define NETWORKEDIT_H

#include <QFrame>

namespace Ui {
class NetWorkEdit;
}

class NetWorkEdit : public QFrame {
  Q_OBJECT

 public:
  explicit NetWorkEdit(QWidget *parent = nullptr);
  ~NetWorkEdit();
  void setText(const QString &val);
  QString text();
  QString text() const;

 private:
  Ui::NetWorkEdit *ui;
};

#endif  // NETWORKEDIT_H

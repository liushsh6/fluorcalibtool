#ifndef LOGINDLG_H
#define LOGINDLG_H

#include <QDialog>

#include "Singleton.h"

namespace Ui {
class LoginDlg;
}

class LoginDlg : public QDialog, public Singleton<LoginDlg> {
  Q_OBJECT
  friend class Singleton<LoginDlg>;
  explicit LoginDlg(QWidget *parent = nullptr);
  ~LoginDlg();

 public slots:
  void onLogout();

 signals:
  void levelOneLogin();
  void levelTowLogin();
  void loginlogout(bool on);

 private slots:
  void on_pushButton_clicked();

 private:
  Ui::LoginDlg *ui;
};

#endif  // LOGINDLG_H

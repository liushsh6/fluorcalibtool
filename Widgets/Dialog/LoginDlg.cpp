#include "LoginDlg.h"

#include <QMessageBox>

#include "ui_LoginDlg.h"

LoginDlg::LoginDlg(QWidget *parent) : QDialog(parent), ui(new Ui::LoginDlg) {
  ui->setupUi(this);
}

LoginDlg::~LoginDlg() { delete ui; }

void LoginDlg::onLogout() { emit loginlogout(false); }

void LoginDlg::on_pushButton_clicked() {
  auto un = ui->letUserName->text();
  auto pw = ui->letPassWord->text();

  if (un == "Research" && pw == "r123456") {
    emit levelOneLogin();
    emit loginlogout(true);
    accept();
  } else if (un == "Administrator" && pw == "a123456") {
    emit levelTowLogin();
    emit loginlogout(true);
    accept();
  } else {
    QMessageBox::warning(this, QString::fromLocal8Bit("登陆错误"),
                         QString::fromLocal8Bit("用户名不存在或密码错误"));
  }
}

#ifndef INSTRCONNDLG_H
#define INSTRCONNDLG_H

#include <QDialog>
#include <QTcpSocket>

#include "Public/Utils/Singleton.h"

/*****************************************************
    通信协议
    1   头   :
    2~5 命令
    6~9 数据长度
    9~n 数据
*****************************************************/

namespace Ui {
class InstrConnDlg;
}

class InstrConnDlg : public QDialog, public Singleton<InstrConnDlg> {
  Q_OBJECT
  friend class Singleton<InstrConnDlg>;
  explicit InstrConnDlg(QWidget *parent = nullptr);

 public:
  ~InstrConnDlg();

  void showEvent(QShowEvent *e) override;
  void hideEvent(QHideEvent *e) override;

 private slots:
  void stateChanged(QAbstractSocket::SocketState sta);
  void errorOccurred(QAbstractSocket::SocketError err);

 private slots:
  void on_btnConnect_clicked();

 private:
  Ui::InstrConnDlg *ui;
};

#endif  // INSTRCONNDLG_H

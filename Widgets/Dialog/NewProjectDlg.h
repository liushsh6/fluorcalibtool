#ifndef NEWPROJECTDLG_H
#define NEWPROJECTDLG_H

#include <QDialog>

#include "Database/Po/ItemGroupPo.h"

namespace Ui {
class NewProjectDlg;
}

class NewProjectDlg : public QDialog {
  Q_OBJECT

 public:
  explicit NewProjectDlg(QWidget *parent = nullptr);
  ~NewProjectDlg();

  ItemGroupPtr getData();

 private slots:
  void on_btnOk_clicked();

  void on_btnCancel_clicked();

 private:
  Ui::NewProjectDlg *ui;
};

#endif  // NEWPROJECTDLG_H

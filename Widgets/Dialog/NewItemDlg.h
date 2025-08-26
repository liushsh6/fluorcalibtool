#ifndef NEWITEMDLG_H
#define NEWITEMDLG_H

#include <QDialog>
#include <QWindow>

#include "Database/Po/ItemPo.h"

namespace Ui {
class NewItemDlg;
}

class NewItemDlg : public QDialog {
  Q_OBJECT

 public:
  explicit NewItemDlg(QWidget *parent = nullptr);
  ~NewItemDlg();

  ItemPtr getData();

 private slots:
  void on_btnOk_clicked();

  void on_btnCancel_clicked();

 private:
  Ui::NewItemDlg *ui;
};

#endif  // NEWITEMDLG_H

#pragma once

#include <QDialog>

namespace Ui {
class AboutDlg;
}

class AboutDlg : public QDialog {
  Q_OBJECT

public:
  explicit AboutDlg(QWidget *parent = nullptr);
  ~AboutDlg() override;

private:
  Ui::AboutDlg *ui;
};

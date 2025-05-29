#ifndef HOMEPAGEWGT_H
#define HOMEPAGEWGT_H

#include <QItemSelection>
#include <QTableView>
#include <QWidget>

// #include "Middle/Model/IGroupModel.h"

namespace Ui {
class HomePageWgt;
}

class HomePageWgt : public QWidget {
  Q_OBJECT

 public:
  explicit HomePageWgt(QWidget *parent = nullptr);
  ~HomePageWgt();

  void showEvent(QShowEvent *e) override;

 private slots:
  void on_btnAdd_clicked();

  void on_btnDel_clicked();

  void on_btnSave_clicked();

  void onSelectionChanged(const QItemSelection &selected,
                          const QItemSelection &deselected);

 private:
  Ui::HomePageWgt *ui;
};

#endif  // HOMEPAGEWGT_H

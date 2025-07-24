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

 private:
  Ui::HomePageWgt *ui;
};

#endif  // HOMEPAGEWGT_H

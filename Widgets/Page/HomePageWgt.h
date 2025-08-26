#ifndef HOMEPAGEWGT_H
#define HOMEPAGEWGT_H

#include <QItemSelection>
#include <QTableView>
#include <QWidget>

#include "ModelProxy/Proxy/TableViewProxy.h"
#include "Widgets/Widget/IPageWidget.h"

namespace Ui {
class HomePageWgt;
}

class HomePageWgt : public IPageWidget {
  Q_OBJECT

 public:
  explicit HomePageWgt(QWidget *parent = nullptr);
  ~HomePageWgt();

  void showEvent(QShowEvent *e) override;

 signals:
  void hasSelectRow(int row);

 private:
  void initTable();

 private slots:
  void onSelectionChanged(const QItemSelection &selected,
                          const QItemSelection &deselected);

  void on_btnAdd_clicked();

  void on_btnDel_clicked();

 private:
  Ui::HomePageWgt *ui;
};

#endif  // HOMEPAGEWGT_H

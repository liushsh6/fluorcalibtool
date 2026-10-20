#ifndef HOMEPAGEWGT_H
#define HOMEPAGEWGT_H

#include <QItemSelection>
#include <QTableView>
#include <QWidget>

#include "modelproxy/proxy/TableViewProxy.h"
#include "widgets/widget/IPageWidget.h"

namespace Ui {
class HomePageWgt;
}

class HomePageWgt : public IPageWidget {
  Q_OBJECT

 public:
  explicit HomePageWgt(QWidget *parent = nullptr);
  ~HomePageWgt();

  void showEvent(QShowEvent *e) override;
  void selectRow(int row);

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

  int m_selectAfterPageChanged = -1;
};

#endif  // HOMEPAGEWGT_H

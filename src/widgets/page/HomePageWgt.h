#pragma once
#include "database/po/ItemPo.h"
#include "widgets/widget/IPageWidget.h"
#include <QItemSelection>
namespace Ui {
class HomePageWgt;
}
class ItemModel;
class HomePageWgt : public IPageWidget {
  Q_OBJECT
public:
  explicit HomePageWgt(QWidget *parent = nullptr);
  ~HomePageWgt();
  void showEvent(QShowEvent *event) override;
  bool selectItem(EntityId id);
  bool importItem(ItemPo document);
  void refreshAfterRestore();
public slots:
  void on_btnLoadQRcode_clicked();
  void on_btnImportReagent_clicked();
signals:
  void hasSelectRow(int row);
private slots:
  void onSelectionChanged(const QItemSelection &selected,
                          const QItemSelection &deselected);
  void on_btnAdd_clicked();
  void on_btnDel_clicked();

private:
  void initTable();
  Ui::HomePageWgt *ui;
  ItemModel *m_model;
  bool m_refreshing = false;
};

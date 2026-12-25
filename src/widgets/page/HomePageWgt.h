#pragma once
#include "database/po/ItemPo.h"
#include "widgets/widget/IPageWidget.h"
#include <QItemSelection>
namespace Ui {
class HomePageWgt;
}
class ItemModel;
class NewItemDlg;
class HomePageWgt : public IPageWidget {
  Q_OBJECT
public:
  explicit HomePageWgt(QWidget *parent = nullptr);
  ~HomePageWgt();
  void showEvent(QShowEvent *event) override;
  bool selectItem(EntityId id);
  bool importItem(ItemPo document);
  void refreshAfterRestore();
  void importInstrumentReagentQr();
  void importInstrumentReagentFile();
signals:
  void hasSelectRow(int row);
  void newItemDialogPrepared(NewItemDlg *dialog);
  void importProjectRequested();
  void exportProjectRequested();
  void importQrRequested();
private slots:
  void onSelectionChanged(const QItemSelection &selected,
                          const QItemSelection &deselected);
  void on_btnAdd_clicked();
  void on_btnDel_clicked();

private:
  void initTable();
  void applyEditionUi();
  void updateProjectActions();
  Ui::HomePageWgt *ui;
  ItemModel *m_model;
  bool m_refreshing = false;
};

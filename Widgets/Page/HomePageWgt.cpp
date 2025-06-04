#include "HomePageWgt.h"

#include <QDateTime>
#include <QMessageBox>

#include "Database/Po/ItemPo.h"
#include "Database/Po/PeakValuePo.h"
#include "Middle/Control/MainCtrl.h"
#include "Middle/Delegate/EnumDelegate.h"
#include "Middle/Delegate/LineEditDelegate.h"
#include "Middle/Service/DataSrv.h"
#include "Widgets/Dialog/LoginDlg.h"
#include "Widgets/Dialog/NewProjectDlg.h"
#include "ui_HomePageWgt.h"

HomePageWgt::HomePageWgt(QWidget *parent)
    : QWidget(parent), ui(new Ui::HomePageWgt) {
  ui->setupUi(this);

  // ui->btnAdd->setEnabled(false);
  // ui->btnDel->setEnabled(false);
  connect(&LoginDlg::instance(), &LoginDlg::loginlogout, this, [=](bool on) {
    ui->btnAdd->setEnabled(on);
    ui->btnDel->setEnabled(on);
  });

  auto model = DataSrv::instance().model();
  ui->tableView->setModel(model);
  auto *hHeader = ui->tableView->horizontalHeader();
  hHeader->setSectionResizeMode(7, QHeaderView::Stretch);

  auto *delegateDevType =
      new EnumDelegate({{(int)DeviceType::DT_Fluor, tr("半自动荧光")},
                        {(int)DeviceType::DT_FluorPet, tr("半自动荧光宠物")},
                        {(int)DeviceType::DT_Handle, tr("手持荧光")},
                        {(int)DeviceType::DT_Handle, tr("半自动荧光2025")}});

  ui->btnSave->hide();
  ui->tableView->setEditTriggers(QTableView::NoEditTriggers);

  ui->tableView->setItemDelegateForColumn(0, delegateDevType);
  ui->tableView->setItemDelegateForColumn(1, new LineEditDelegate());
  ui->tableView->setItemDelegateForColumn(4, new LineEditDelegate());
  ui->tableView->setItemDelegateForColumn(5, new LineEditDelegate());

  model->fetchAll();

  QItemSelectionModel *selectionModel = ui->tableView->selectionModel();
  connect(selectionModel, &QItemSelectionModel::selectionChanged, this,
          &HomePageWgt::onSelectionChanged);
}

HomePageWgt::~HomePageWgt() { delete ui; }

void HomePageWgt::showEvent(QShowEvent *e) {
  ui->tableView->selectRow(DataSrv::instance().selectRow());

  QWidget::showEvent(e);
}

void HomePageWgt::on_btnAdd_clicked() {
  NewProjectDlg dlg;
  if (dlg.exec() == QDialog::Accepted) {
    auto poPtr = dlg.getData();
    DataSrv::instance().model()->pushBack(poPtr);
    ui->tableView->selectRow(0);
    DataSrv::instance().setSelectRow(0);
  }
}

void HomePageWgt::on_btnDel_clicked() {
  QModelIndexList selectedRows =
      ui->tableView->selectionModel()->selectedRows();
  if (!selectedRows.isEmpty()) {
    auto rst = QMessageBox::question(this, "删除提示",
                                     "你是否要删除选中数据，删除后无法恢复?");
    if (rst == QMessageBox::Yes) {
      int row = selectedRows.first().row();
      auto model = DataSrv::instance().model();
      model->remove(row);
      if (model->rowCount() == 0) {
        MainCtrl::instance().mainWin()->enNavButton(false);
      }
    }
  }
}

void HomePageWgt::on_btnSave_clicked() { DataSrv::instance().model()->save(); }

void HomePageWgt::onSelectionChanged(const QItemSelection &selected,
                                     const QItemSelection &deselected) {
  Q_UNUSED(deselected);

  if (!selected.indexes().isEmpty()) {
    QModelIndex index = selected.indexes().first();  // 获取选中的第一个索引
    int row = index.row();
    if (row != -1) {
      auto ptr = DataSrv::instance().model()->atRow(row);
      DataSrv::instance().setItemGroup(ptr);
    } else {
      DataSrv::instance().setItemGroup(nullptr);
    }

    DataSrv::instance().setSelectRow(row);
    MainCtrl::instance().mainWin()->enNavButton(row != -1);
  }
}

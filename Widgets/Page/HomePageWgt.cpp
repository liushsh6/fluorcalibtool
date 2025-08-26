#include "HomePageWgt.h"

#include <QDateTime>
#include <QMessageBox>

#include "Middle/Delegate/EnumDelegate.h"
#include "Middle/Delegate/LineEditDelegate.h"
#include "Middle/Service/DataSrv.h"
#include "Widgets/Dialog/NewItemDlg.h"
#include "ui_HomePageWgt.h"

HomePageWgt::HomePageWgt(QWidget *parent)
    : IPageWidget(parent), ui(new Ui::HomePageWgt) {
  ui->setupUi(this);

  this->initTable();
}

HomePageWgt::~HomePageWgt() { delete ui; }

void HomePageWgt::showEvent(QShowEvent *e) {
  ui->tableView->selectRow(DataSrv::instance().selectRow());
  QWidget::showEvent(e);
}

void HomePageWgt::initTable() {
  auto model = DataSrv::instance().model();
  ui->tableView->setModel(model);

  auto hHeader = ui->tableView->horizontalHeader();
  hHeader->setSectionResizeMode(6, QHeaderView::Stretch);

  auto *delegateDevType =
      new EnumDelegate({{(int)DeviceType::DT_Fluor, tr("半自动荧光")},
                        // {(int)DeviceType::DT_FluorPet, tr("半自动荧光宠物")},
                        {(int)DeviceType::DT_Handle, tr("手持荧光")},
                        {(int)DeviceType::DT_Handle, tr("半自动荧光2025")}});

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

void HomePageWgt::onSelectionChanged(const QItemSelection &selected,
                                     const QItemSelection &deselected) {
  Q_UNUSED(deselected);

  if (!selected.indexes().isEmpty()) {
    QModelIndex index = selected.indexes().first();
    int row = index.row();
    DataSrv::instance().setSelectRow(row);
    emit hasSelectRow(row);
  } else {
    emit hasSelectRow(-1);
  }
}

void HomePageWgt::on_btnAdd_clicked() {
  NewItemDlg dlg(this);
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
      model->removeRowPersistent(row);
    }
  }
}

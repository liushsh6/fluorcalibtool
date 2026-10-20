#include "HomePageWgt.h"

#include <QDateTime>
#include <QMessageBox>

#include "database/po/PoCleanup.h"
#include "middle/delegate/EnumDelegate.h"
#include "middle/delegate/LineEditDelegate.h"
#include "middle/service/DataSrv.h"
#include "widgets/dialog/NewItemDlg.h"
#include "ui_HomePageWgt.h"

HomePageWgt::HomePageWgt(QWidget *parent)
    : IPageWidget(parent), ui(new Ui::HomePageWgt) {
  ui->setupUi(this);

  this->initTable();
}

HomePageWgt::~HomePageWgt() { delete ui; }

void HomePageWgt::selectRow(int row) {
  m_selectAfterPageChanged = row;
  ui->tableView->selectRow(row);
}

void HomePageWgt::showEvent(QShowEvent *e) {
  ui->tableView->selectRow(DataSrv::instance().selectRow());
  QWidget::showEvent(e);
}

void HomePageWgt::initTable() {

  auto model = DataSrv::instance().model();
  ui->tableView->setModel(model);

  auto hHeader = ui->tableView->horizontalHeader();
  hHeader->setSectionResizeMode(6, QHeaderView::Stretch);
  hHeader->resizeSection(0, 160);
  const int columnCount = model->columnCount();
  for (int col = 1; col < columnCount; ++col) {
    hHeader->resizeSection(col, 140);
  }

  auto *delegateDevType = new EnumDelegate(
      {{(int)DeviceType::DT_Fluor, tr("免疫荧光分析仪")},
       {(int)DeviceType::DT_Animal, tr("免疫荧光分析仪(宠物)")}});

  ui->tableView->setEditTriggers(QTableView::NoEditTriggers);

  ui->tableView->setItemDelegateForColumn(0, delegateDevType);
  ui->tableView->setItemDelegateForColumn(1, new LineEditDelegate());
  ui->tableView->setItemDelegateForColumn(2, new LineEditDelegate());
  ui->tableView->setItemDelegateForColumn(3, new LineEditDelegate());
  ui->tableView->setItemDelegateForColumn(4, new LineEditDelegate());
  ui->tableView->setItemDelegateForColumn(5, new LineEditDelegate());

  QItemSelectionModel *selectionModel = ui->tableView->selectionModel();
  connect(selectionModel, &QItemSelectionModel::selectionChanged, this,
          &HomePageWgt::onSelectionChanged);

  // 翻页相关功能...

  connect(
      model, &ItemModel::pageChanged, this,
      [this](int cur, int pc, qint64 total) {
        ui->sbxPageNum->setValue(cur + 1);
        ui->lblPage->setText(QString(tr("第 %1 / %2 页，共 %3 条"))
                                 .arg(cur + 1)
                                 .arg(pc)
                                 .arg(total));
        ui->tableView->selectionModel()->clearSelection();

        QMetaObject::invokeMethod(
            this,
            [this] {
              auto *sel = ui->tableView->selectionModel();
              auto *m = ui->tableView->model();
              if (!sel || !m)
                return;

              // 如果不是“新增”触发的刷新：保持“翻页不选中”的默认策略
              if (m_selectAfterPageChanged < 0) {
                sel->clearSelection();
                sel->setCurrentIndex(QModelIndex(),
                                     QItemSelectionModel::NoUpdate);
                // 若你希望无选中也更新外部状态，放开下一行
                // onSelectionChanged(QItemSelection{}, QItemSelection{});
                return;
              }

              // 新增触发：刷新后选中指定行
              const int want =
                  std::clamp(m_selectAfterPageChanged, 0, m->rowCount() - 1);
              sel->clearSelection();
              sel->setCurrentIndex(QModelIndex(),
                                   QItemSelectionModel::NoUpdate);
              if (want >= 0) {
                ui->tableView->selectRow(want);
                DataSrv::instance().setSelectRow(want);
              }
              m_selectAfterPageChanged = -1; // 用完即清
            },
            Qt::QueuedConnection);
      },
      Qt::QueuedConnection);

  auto wireSelection = [this] {
    if (!ui->tableView->selectionModel())
      return;
    connect(ui->tableView->selectionModel(),
            &QItemSelectionModel::selectionChanged, this,
            &HomePageWgt::onSelectionChanged, Qt::UniqueConnection);
  };
  wireSelection();
  connect(model, &QAbstractItemModel::modelReset, this, wireSelection,
          Qt::UniqueConnection);

  model->setPageSize(40);
  model->setQuery(qx_query());
  model->fetchFirstPage();

  connect(ui->tbtnPrev, &QPushButton::clicked, model, &ItemModel::prevPage);
  connect(ui->tbtnNext, &QPushButton::clicked, model, &ItemModel::nextPage);
  connect(ui->tbtnFirst, &QPushButton::clicked, model, &ItemModel::firstPage);
  connect(ui->tbtnLast, &QPushButton::clicked, model, &ItemModel::lastPage);
  connect(ui->tbtnJump, &QPushButton::clicked, this, [this]() {
    auto model = DataSrv::instance().model();
    model->goToPage(ui->sbxPageNum->value() - 1);
  });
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

    m_selectAfterPageChanged = 0;

    DataSrv::instance().model()->pushBack(poPtr);
    // ui->tableView->selectRow(0);
    // DataSrv::instance().setSelectRow(0);
    PoCleanup::detachAndFree(poPtr);
  }
}

void HomePageWgt::on_btnDel_clicked() {
  QModelIndexList selectedRows =
      ui->tableView->selectionModel()->selectedRows();
  if (!selectedRows.isEmpty()) {
    auto rst = QMessageBox::question(
        this, tr("删除提示"), tr("你是否要删除选中数据，删除后无法恢复?"));
    if (rst == QMessageBox::Yes) {
      int row = selectedRows.first().row();
      auto model = DataSrv::instance().model();
      model->removeRowPersistent(row);
    }
  }
}

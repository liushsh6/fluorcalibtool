#include "HomePageWgt.h"
#include "middle/model/ItemModel.h"
#include "middle/service/ItemEditSession.h"
#include "ui_HomePageWgt.h"
#include "widgets/dialog/NewItemDlg.h"
#include "widgets/widget/delegate/EnumDelegate.h"
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QMessageBox>
#include <QScopedValueRollback>

HomePageWgt::HomePageWgt(QWidget *parent)
    : IPageWidget(parent), ui(new Ui::HomePageWgt),
      m_model(new ItemModel(this)) {
  ui->setupUi(this);
  initTable();
}
HomePageWgt::~HomePageWgt() { delete ui; }
void HomePageWgt::selectItem(EntityId id) {
  int selectedRow = -1;
  {
    QScopedValueRollback<bool> refreshing(m_refreshing, true);
    m_model->fetchFirstPage();
    for (int page = 0; page < m_model->pageCount(); ++page) {
      if (page)
        m_model->goToPage(page);
      for (int row = 0; row < m_model->rowCount(); ++row) {
        if (m_model->summaryAt(row)->id == id) {
          selectedRow = row;
          break;
        }
      }
      if (selectedRow >= 0)
        break;
    }
  }
  if (selectedRow >= 0)
    ui->tableView->selectRow(selectedRow);
}
void HomePageWgt::showEvent(QShowEvent *event) {
  EntityId selected = 0;
  const auto &session = ItemEditSession::instance();
  if (session.hasItem())
    selected = session.current().id;
  {
    QScopedValueRollback<bool> refreshing(m_refreshing, true);
    m_model->refresh();
    if (selected)
      for (int row = 0; row < m_model->rowCount(); ++row) {
        if (m_model->summaryAt(row)->id == selected) {
          ui->tableView->selectRow(row);
          break;
        }
      }
  }
  QWidget::showEvent(event);
}
void HomePageWgt::initTable() {
  ui->tableView->setModel(m_model);
  ui->tableView->setSelectionMode(QAbstractItemView::SingleSelection);
  ui->tableView->setSelectionBehavior(QAbstractItemView::SelectRows);
  ui->tableView->setEditTriggers(QAbstractItemView::NoEditTriggers);
  ui->btnDel->setEnabled(false);
  auto *header = ui->tableView->horizontalHeader();
  header->setSectionResizeMode(5, QHeaderView::Stretch);
  header->resizeSection(0, 160);
  for (int column = 1; column < 5; ++column)
    header->resizeSection(column, 140);
  ui->tableView->setItemDelegateForColumn(
      0, new EnumDelegate(
             {{int(DeviceType::DT_Fluor), tr("免疫荧光分析仪")},
              {int(DeviceType::DT_Animal), tr("免疫荧光分析仪(宠物)")}},
             this));
  connect(m_model, &ItemModel::queryFailed, this, [this](const QString &error) {
    QMessageBox::warning(this, tr("读取失败"), error);
  });
  connect(m_model, &ItemModel::pageChanged, this,
          [this](int page, int pages, qint64 total) {
            ui->sbxPageNum->setValue(page + 1);
            ui->lblPage->setText(tr("第 %1 / %2 页，共 %3 条")
                                     .arg(page + 1)
                                     .arg(qMax(1, pages))
                                     .arg(total));
            ui->btnDel->setEnabled(false);
          });
  connect(ui->tableView->selectionModel(),
          &QItemSelectionModel::selectionChanged, this,
          &HomePageWgt::onSelectionChanged);
  m_model->setPageSize(40);
  m_model->fetchFirstPage();
  connect(ui->tbtnPrev, &QPushButton::clicked, m_model, &ItemModel::prevPage);
  connect(ui->tbtnNext, &QPushButton::clicked, m_model, &ItemModel::nextPage);
  connect(ui->tbtnFirst, &QPushButton::clicked, m_model, &ItemModel::firstPage);
  connect(ui->tbtnLast, &QPushButton::clicked, m_model, &ItemModel::lastPage);
  connect(ui->tbtnJump, &QPushButton::clicked, this,
          [this] { m_model->goToPage(ui->sbxPageNum->value() - 1); });
}
void HomePageWgt::onSelectionChanged(const QItemSelection &selected,
                                     const QItemSelection &) {
  ui->btnDel->setEnabled(
      !ui->tableView->selectionModel()->selectedRows().isEmpty());
  if (m_refreshing || selected.indexes().isEmpty())
    return;
  const int row = selected.indexes().first().row();
  const auto *summary = m_model->summaryAt(row);
  if (!summary)
    return;
  auto &session = ItemEditSession::instance();
  if (session.hasItem() && session.current().id == summary->id) {
    emit hasSelectRow(row);
    return;
  }
  QString error;
  if (!session.open(summary->id, &error)) {
    QMessageBox::warning(this, tr("读取失败"), error);
    return;
  }
  emit hasSelectRow(row);
}
void HomePageWgt::on_btnAdd_clicked() {
  if (ItemEditSession::instance().isDirty()) {
    QMessageBox::warning(this, tr("未保存修改"),
                         tr("请先保存或放弃当前试剂的修改。"));
    return;
  }
  NewItemDlg dialog(this);
  if (dialog.exec() != QDialog::Accepted)
    return;
  SaveResult saved;
  QString error;
  if (!ItemRepository::instance().save({}, dialog.document(), saved, &error)) {
    QMessageBox::warning(this, tr("保存失败"), error);
    return;
  }
  selectItem(saved.document.id);
}
void HomePageWgt::on_btnDel_clicked() {
  const auto selected = ui->tableView->selectionModel()->selectedRows();
  if (selected.isEmpty())
    return;
  const int row = selected.first().row();
  const auto *summary = m_model->summaryAt(row);
  if (!summary)
    return;
  const EntityId id = summary->id;
  if (QMessageBox::question(this, tr("删除提示"),
                            tr("你是否要删除选中数据，删除后无法恢复？")) !=
      QMessageBox::Yes)
    return;
  auto &session = ItemEditSession::instance();
  if (session.hasItem() && session.current().id == id && session.isDirty()) {
    QMessageBox::warning(this, tr("未保存修改"),
                         tr("请先保存或放弃当前试剂的修改。"));
    return;
  }
  QString error;
  if (!m_model->removeSummary(row, &error)) {
    QMessageBox::warning(this, tr("删除失败"), error);
    return;
  }
  if (session.hasItem() && session.current().id == id)
    session.clear();
  emit hasSelectRow(-1);
}

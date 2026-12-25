#include "edition.hpp"
#include "HomePageWgt.h"
#include "database/codec/ItemPackageCodec.h"
#include "database/store/ItemRepository.h"
#include "middle/model/ItemModel.h"
#include "middle/service/ItemEditSession.h"
#include "ui_HomePageWgt.h"
#include "widgets/dialog/NewItemDlg.h"
#include "widgets/widget/delegate/EnumDelegate.h"
#include "qrcode/QrCodeSrv.h"
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QMessageBox>
#include <QPushButton>
#include <QAbstractButton>
#include <QScopedValueRollback>
#include <QSignalBlocker>
#include <utility>

HomePageWgt::HomePageWgt(QWidget *parent)
    : IPageWidget(parent), ui(new Ui::HomePageWgt),
      m_model(new ItemModel(this)) {
  ui->setupUi(this);
  initTable();
  connect(ui->btnImportProject, &QPushButton::clicked, this,
          &HomePageWgt::importProjectRequested);
  connect(ui->btnExportProject, &QPushButton::clicked, this,
          &HomePageWgt::exportProjectRequested);
  applyEditionUi();
}
HomePageWgt::~HomePageWgt() { delete ui; }
bool HomePageWgt::selectItem(EntityId id) {
  int selectedRow = -1;
  {
    QScopedValueRollback<bool> refreshing(m_refreshing, true);
    m_model->fetchFirstPage();
    for (int page = 0; page < m_model->pageCount(); ++page) {
      if (page)
        m_model->goToPage(page);
      for (int row = 0; row < m_model->rowCount(); ++row) {
        const auto *summary = m_model->summaryAt(row);
        if (summary && summary->id == id) {
          selectedRow = row;
          break;
        }
      }
      if (selectedRow >= 0)
        break;
    }
  }
  if (selectedRow < 0) {
    QMessageBox::warning(this, tr("读取失败"), tr("无法在列表中找到该试剂。"));
    return false;
  }
  QString error;
  if (!ItemEditSession::instance().open(id, &error)) {
    QMessageBox::warning(this, tr("读取失败"), error);
    return false;
  }
  {
    const QSignalBlocker blocker(ui->tableView->selectionModel());
    ui->tableView->selectRow(selectedRow);
  }
  updateProjectActions();
  emit hasSelectRow(selectedRow);
  return true;
}
void HomePageWgt::refreshAfterRestore() {
  QScopedValueRollback<bool> refreshing(m_refreshing, true);
  ui->tableView->clearSelection();
  m_model->fetchFirstPage();
  updateProjectActions();
  emit hasSelectRow(-1);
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
  updateProjectActions();
  QWidget::showEvent(event);
}
void HomePageWgt::initTable() {
  ui->tableView->setModel(m_model);
  ui->tableView->setSelectionMode(QAbstractItemView::SingleSelection);
  ui->tableView->setSelectionBehavior(QAbstractItemView::SelectRows);
  ui->tableView->setEditTriggers(QAbstractItemView::NoEditTriggers);
  updateProjectActions();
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
            ui->btnExportProject->setEnabled(false);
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
void HomePageWgt::applyEditionUi() {
#if FLUORCALIBTOOL_LITE
  for (auto *button : {ui->btnAdd, ui->btnImportProject, ui->btnExportProject}) {
    button->setEnabled(false);
    button->hide();
  }
  auto *importQr = new QPushButton(tr("导入仪器试剂二维码"), ui->widget);
  importQr->setObjectName("btnImportQr");
  ui->gridLayout->addWidget(importQr, 0, 0);
  connect(importQr, &QPushButton::clicked, this, &HomePageWgt::importQrRequested);
  // Hide view columns only; ItemModel continues to supply all stored fields.
  ui->tableView->setColumnHidden(3, true);
  ui->tableView->setColumnHidden(5, true);
  auto *header = ui->tableView->horizontalHeader();
  header->setSectionResizeMode(2, QHeaderView::Stretch);
  header->setSectionResizeMode(4, QHeaderView::Stretch);
#endif
}

void HomePageWgt::updateProjectActions() {
  const auto rows = ui->tableView->selectionModel()->selectedRows();
  const auto *summary = rows.isEmpty() ? nullptr
                                      : m_model->summaryAt(rows.first().row());
  const auto &session = ItemEditSession::instance();
  ui->btnDel->setEnabled(summary != nullptr);
  ui->btnExportProject->setEnabled(!FLUORCALIBTOOL_LITE && summary && session.hasItem() &&
                                   session.current().id == summary->id);
}
void HomePageWgt::onSelectionChanged(const QItemSelection &selected,
                                     const QItemSelection &) {
  updateProjectActions();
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
  updateProjectActions();
  emit hasSelectRow(row);
}
void HomePageWgt::on_btnAdd_clicked() {
#if FLUORCALIBTOOL_LITE
  return;
#endif
  if (ItemEditSession::instance().isDirty()) {
    QMessageBox::warning(this, tr("未保存修改"),
                         tr("请先保存或放弃当前试剂的修改。"));
    return;
  }
  NewItemDlg dialog(this);
  emit newItemDialogPrepared(&dialog);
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
bool HomePageWgt::importItem(ItemPo imported) {
  if (ItemEditSession::instance().isDirty()) {
    QMessageBox::warning(this, tr("未保存修改"),
                         tr("请先保存或放弃当前试剂的修改。"));
    return false;
  }

  auto &repository = ItemRepository::instance();
  EntityId duplicateId = 0;
  QString error;
  if (!repository.findDuplicate(imported.code, imported.name,
                                imported.batchNumber, duplicateId, &error)) {
    qWarning() << "Cannot find duplicate reagent:" << error;
    QMessageBox::warning(this, tr("导入失败"),
                         error.contains(tr("匹配到多条"))
                             ? error
                             : tr("无法检查现有试剂。"));
    return false;
  }

  ItemPo base;
  if (duplicateId > 0) {
    QMessageBox confirmation(
        QMessageBox::Question, tr("试剂已存在"),
        tr("同批号下已有相同名称或代号的试剂，是否覆盖？"
           "\n覆盖会替换原试剂和测量数据。"),
        QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, this);
    confirmation.button(QMessageBox::Yes)->setText(tr("覆盖"));
    confirmation.button(QMessageBox::No)->setText(tr("另存为新试剂"));
    confirmation.setDefaultButton(QMessageBox::Cancel);
    confirmation.setEscapeButton(QMessageBox::Cancel);
    const auto answer = confirmation.exec();
    if (answer == QMessageBox::Cancel)
      return false;
    if (answer == QMessageBox::Yes) {
      if (!repository.load(duplicateId, base, &error)) {
        qWarning() << "Cannot load reagent to overwrite:" << error;
        QMessageBox::warning(this, tr("导入失败"),
                             tr("无法读取原试剂，暂时不能覆盖。"));
        return false;
      }
      imported.id = base.id;
    } else {
      NewItemDlg dialog(this);
      dialog.setImportedItem(imported);
      if (dialog.exec() != QDialog::Accepted)
        return false;
      imported = dialog.document();
    }
  }

  SaveResult saved;
  if (!repository.save(base, imported, saved, &error)) {
    qWarning() << "Cannot save imported reagent:" << error;
    QMessageBox::warning(this, tr("导入失败"),
                         error.contains(tr("同批号"))
                             ? tr("同批号下已有相同名称或代号的试剂。")
                             : tr("试剂保存失败，请检查试剂内容。"));
    return false;
  }
  return selectItem(saved.document.id);
}

void HomePageWgt::importInstrumentReagentQr() {
  if (ItemEditSession::instance().isDirty()) {
    QMessageBox::warning(this, tr("未保存修改"),
                         tr("请先保存或放弃当前试剂的修改。"));
    return;
  }
  const auto fileName = QFileDialog::getOpenFileName(
      this, tr("导入仪器试剂二维码"), QDir::homePath(),
      tr("图片 (*.png *.jpg *.jpeg *.bmp)"));
  if (fileName.isEmpty())
    return;

  QString error;
  const auto payload = QrCodeSrv::decodeQrImageFile(fileName, &error);
  if (!payload) {
    qWarning() << "QR image decoding failed";
    QMessageBox::warning(this, tr("导入失败"), tr("二维码识别失败，请换一张图片重试。"));
    return;
  }
  ItemPo imported;
  if (!ItemPackageCodec::decodeQr(QByteArray::fromStdString(*payload),
                                  imported, &error)) {
    qWarning() << "Reagent QR package decoding failed:" << error;
    QMessageBox::warning(this, tr("导入失败"),
                         tr("无法读取试剂信息，请选择荧光项目二维码。"));
    return;
  }
  importItem(std::move(imported));
}

void HomePageWgt::importInstrumentReagentFile() {
  if (ItemEditSession::instance().isDirty()) {
    QMessageBox::warning(this, tr("未保存修改"),
                         tr("请先保存或放弃当前试剂的修改。"));
    return;
  }
  const auto fileName = QFileDialog::getOpenFileName(
      this, tr("导入仪器试剂文件"), QDir::homePath(),
      tr("试剂文件 (FluorReagent);;所有文件 (*)"));
  if (fileName.isEmpty())
    return;

  QFile file(fileName);
  if (!file.open(QIODevice::ReadOnly)) {
    qWarning() << "Reagent package open failed:" << file.errorString();
    QMessageBox::warning(this, tr("导入失败"), tr("无法打开试剂文件。"));
    return;
  }
  const QByteArray bytes = file.read(ItemPackageCodec::MaxReagentFileBytes + 1);
  if (file.error() != QFile::NoError || bytes.isEmpty()) {
    qWarning() << "Reagent package read failed, bytes:" << bytes.size()
               << "error:" << int(file.error());
    QMessageBox::warning(this, tr("导入失败"), tr("试剂文件为空或读取失败。"));
    return;
  }
  ItemPo imported;
  QString error;
  if (!ItemPackageCodec::decodeReagentFile(bytes, imported, &error)) {
    qWarning() << "Reagent package decoding failed:" << error;
    QMessageBox::warning(this, tr("导入失败"),
                         tr("试剂文件无效或内容不完整。"));
    return;
  }
  importItem(std::move(imported));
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
  QMessageBox confirmation(QMessageBox::Question, tr("删除提示"),
                           tr("你是否要删除选中数据，删除后无法恢复？"),
                           QMessageBox::Yes | QMessageBox::No, this);
  confirmation.button(QMessageBox::Yes)->setText(tr("删除"));
  confirmation.button(QMessageBox::No)->setText(tr("取消"));
  confirmation.setDefaultButton(QMessageBox::No);
  confirmation.setEscapeButton(QMessageBox::No);
  if (confirmation.exec() != QMessageBox::Yes)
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
  updateProjectActions();
  emit hasSelectRow(-1);
}

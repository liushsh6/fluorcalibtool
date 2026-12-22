#include "CalibrationConfigDlg.h"
#include "database/item/ItemValidation.h"
#include "database/show/EnumMappings.h"
#include "ui_CalibrationConfigDlg.h"
#include "widgets/widget/ModuleEditGuard.h"
#include "widgets/widget/delegate/DoubleSpinBoxDelegate.h"
#include <QComboBox>
#include <QHeaderView>
#include <QInputDialog>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <algorithm>
#include <cmath>
#include <limits>

namespace {
constexpr int kCalibrationFactorColumn = 4;

QString rangeBoundText(double value) {
  // Unedited bounds are parsed back from this text when the dialog is saved.
  return QString::number(value, 'f', QLocale::FloatingPointShortest);
}

int decimalPlaces(const QString &text) {
  const int point = text.indexOf(QLatin1Char('.'));
  return point < 0 ? 0 : text.size() - point - 1;
}
}

CalibrationConfigDlg::CalibrationConfigDlg(const ItemPo &document,
                                           QWidget *parent)
    : QDialog(parent), ui(new Ui::CalibrationConfigDlg), m_document(document) {
  ui->setupUi(this);
  loadDrafts();
  ui->tabs->setCurrentWidget(ui->tabBindings);
  ui->rangeRows->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  ui->rangeRows->verticalHeader()->setDefaultSectionSize(32);
  ui->rangeRows->verticalHeader()->setMinimumSectionSize(32);
  ui->rangeRows->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
  ui->rangeRows->setWordWrap(true);
  ui->rangeRows->setSelectionBehavior(QAbstractItemView::SelectRows);
  ui->rangeRows->setSelectionMode(QAbstractItemView::SingleSelection);
  ui->referenceRangeLibrary->setSelectionMode(
      QAbstractItemView::SingleSelection);
  initializeBindingTable();
  connect(ui->referenceRangeLibrary, &QListWidget::itemSelectionChanged, this,
          &CalibrationConfigDlg::showProfile);
  connect(ui->rangeRows->selectionModel(),
          &QItemSelectionModel::selectionChanged, this,
          &CalibrationConfigDlg::updateRowActions);
  connect(ui->rangeRows, &QTableWidget::itemChanged, this,
          &CalibrationConfigDlg::onRangeCellChanged);
  connect(ui->rangeRows, &QTableWidget::itemActivated, this,
          [this](QTableWidgetItem *item) {
            if (!item || item->column() != 3)
              return;
            bool accepted = false;
            const QString text = QInputDialog::getMultiLineText(
                this, tr("结论"), tr("参考范围结论"), item->text(), &accepted);
            if (accepted)
              item->setText(text);
          });
  connect(ui->buttonBox, &QDialogButtonBox::accepted, this,
          &CalibrationConfigDlg::accept);
  connect(ui->buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
  refreshProfiles(m_profiles.isEmpty() ? 0 : m_profiles.first().id);
}
CalibrationConfigDlg::~CalibrationConfigDlg() { delete ui; }
QVector<CalibrationConfigDlg::RangeDraft>
CalibrationConfigDlg::defaultRanges() {
  QVector<RangeDraft> ranges;
  for (int i = 0; i < 6; ++i)
    ranges.append(
        {QString::number(i * 10), QString::number((i + 1) * 10), {}, i == 0});
  return ranges;
}
void CalibrationConfigDlg::loadDrafts() {
  for (const auto &source : m_document.rangeProfiles) {
    ProfileDraft draft{source.id, source.name, {}};
    for (const auto &range : source.ranges)
      draft.ranges.append({rangeBoundText(range.minValue),
                           rangeBoundText(range.maxValue),
                           range.label, range.isNormal, range.id, range.tag});
    m_profiles.append(draft);
  }
  if (m_profiles.isEmpty())
    m_profiles.append({TemporaryIdAllocator(m_document).next(),
                       tr("参考范围组1"), defaultRanges()});
  for (const auto &sub : m_document.subItems) {
    for (const auto &sample : m_document.sampleTypes) {
      BindingPo binding{sub.id, sample.id, {}, {}};
      for (const auto &existing : m_document.bindings)
        if (existing.subItemId == sub.id &&
            existing.sampleTypeId == sample.id) {
          binding = existing;
          break;
        }
      m_bindings.append(binding);
    }
  }
}
void CalibrationConfigDlg::initializeBindingTable() {
  auto *table = ui->bindingMatrix;
  table->setRowCount(m_bindings.size());
  table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  table->verticalHeader()->setDefaultSectionSize(34);
  auto *factorDelegate = new DoubleSpinBoxDelegate(6, table);
  factorDelegate->setRange(0.000001, std::numeric_limits<double>::max());
  table->setItemDelegateForColumn(kCalibrationFactorColumn, factorDelegate);
  for (int i = 0; i < m_bindings.size(); ++i) {
    const auto &binding = m_bindings.at(i);
    const auto *sub = findEntityById(m_document.subItems, binding.subItemId);
    const auto *sample =
        findEntityById(m_document.sampleTypes, binding.sampleTypeId);
    auto *name = new QTableWidgetItem(sub ? sub->name : QString());
    auto *type = new QTableWidgetItem(
        sample ? EnumMappings::toText(SampType(sample->sampleType))
               : QString());
    name->setFlags(Qt::ItemIsEnabled);
    type->setFlags(Qt::ItemIsEnabled);
    table->setItem(i, 0, name);
    table->setItem(i, 1, type);
    auto *curve = new QComboBox(table);
    curve->addItem(tr("未选择"), QVariant::fromValue<EntityId>(0));
    for (const auto &candidate : m_document.curves)
      curve->addItem(candidate.name, QVariant::fromValue(candidate.id));
    curve->setCurrentIndex(
        curve->findData(QVariant::fromValue(binding.curveId)));
    table->setCellWidget(i, 2, curve);
    connect(curve, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this, i, curve] {
              const EntityId id = curve->currentData().toLongLong();
              m_bindings[i].curveId = id;
            });
    auto *range = new QComboBox(table);
    table->setCellWidget(i, 3, range);
    m_rangeCombos.append(range);
    connect(range, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this, i, range] {
              const EntityId id = range->currentData().toLongLong();
              m_bindings[i].rangeProfileId = id;
            });
    auto *factor = new QTableWidgetItem;
    factor->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable |
                     Qt::ItemIsEditable);
    factor->setData(Qt::EditRole, binding.calibrationFactor);
    table->setItem(i, kCalibrationFactorColumn, factor);
  }
  connect(table, &QTableWidget::itemChanged, this,
          [this](QTableWidgetItem *item) {
            if (item->column() == kCalibrationFactorColumn)
              m_bindings[item->row()].calibrationFactor =
                  item->data(Qt::EditRole).toDouble();
          });
}
EntityId CalibrationConfigDlg::selectedProfile() const {
  auto *item = ui->referenceRangeLibrary->currentItem();
  return item && item->isSelected() ? item->data(Qt::UserRole).toLongLong() : 0;
}
int CalibrationConfigDlg::selectedRangeRow() const {
  const auto rows = ui->rangeRows->selectionModel()->selectedRows();
  return rows.isEmpty() ? -1 : rows.first().row();
}
CalibrationConfigDlg::ProfileDraft *CalibrationConfigDlg::profile(EntityId id) {
  return findEntityById(m_profiles, id);
}
const CalibrationConfigDlg::ProfileDraft *
CalibrationConfigDlg::profile(EntityId id) const {
  return findEntityById(m_profiles, id);
}
void CalibrationConfigDlg::updateRowActions() {
  const auto *selected = profile(selectedProfile());
  ui->btnAddRow->setEnabled(selected && selected->ranges.size() < 6);
  ui->btnRemoveRow->setEnabled(selected && selected->ranges.size() > 1 &&
                               selectedRangeRow() >= 0);
  ui->btnRenameProfile->setEnabled(selected);
  ui->btnDeleteProfile->setEnabled(selected);
  ui->btnAddProfile->setEnabled(m_profiles.size() < 30);
}
void CalibrationConfigDlg::showProfile() {
  const auto *selected = profile(selectedProfile());
  const QSignalBlocker tableBlocker(ui->rangeRows);
  ui->rangeRows->setEnabled(selected);
  ui->rangeRows->setRowCount(0);
  if (selected)
    for (const auto &range : selected->ranges) {
      const int row = ui->rangeRows->rowCount();
      ui->rangeRows->insertRow(row);
      ui->rangeRows->setItem(row, 0, new QTableWidgetItem(range.tag));
      ui->rangeRows->setItem(row, 1, new QTableWidgetItem(range.min));
      ui->rangeRows->setItem(row, 2, new QTableWidgetItem(range.max));
      auto *label = new QTableWidgetItem(range.label);
      label->setFlags(label->flags() & ~Qt::ItemIsEditable);
      ui->rangeRows->setItem(row, 3, label);
      auto *normal = new QTableWidgetItem;
      normal->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable |
                       Qt::ItemIsUserCheckable);
      normal->setCheckState(range.normal ? Qt::Checked : Qt::Unchecked);
      ui->rangeRows->setItem(row, 4, normal);
    }
  if (ui->rangeRows->rowCount())
    ui->rangeRows->selectRow(0);
  updateRowActions();
}
void CalibrationConfigDlg::refreshRangeCombos() {
  for (int i = 0; i < m_rangeCombos.size(); ++i) {
    auto *combo = m_rangeCombos.at(i);
    const QSignalBlocker blocker(combo);
    combo->clear();
    combo->addItem(tr("未选择"), QVariant::fromValue<EntityId>(0));
    for (const auto &draft : m_profiles)
      combo->addItem(draft.name, QVariant::fromValue(draft.id));
    combo->setCurrentIndex(
        combo->findData(QVariant::fromValue(m_bindings.at(i).rangeProfileId)));
  }
}
void CalibrationConfigDlg::refreshProfiles(EntityId wanted) {
  const QSignalBlocker blocker(ui->referenceRangeLibrary);
  ui->referenceRangeLibrary->clear();
  int selected = 0;
  for (const auto &draft : m_profiles) {
    auto *item = new QListWidgetItem(draft.name, ui->referenceRangeLibrary);
    item->setData(Qt::UserRole, QVariant::fromValue(draft.id));
    if (draft.id == wanted)
      selected = ui->referenceRangeLibrary->count() - 1;
  }
  if (ui->referenceRangeLibrary->count())
    ui->referenceRangeLibrary->setCurrentRow(
        selected, QItemSelectionModel::ClearAndSelect);
  showProfile();
  refreshRangeCombos();
}
void CalibrationConfigDlg::onRangeCellChanged(QTableWidgetItem *cell) {
  auto *draft = profile(selectedProfile());
  if (!draft || !cell || cell->row() < 0 || cell->row() >= draft->ranges.size())
    return;
  auto &range = draft->ranges[cell->row()];
  switch (cell->column()) {
  case 0:
    range.tag = cell->text();
    break;
  case 1:
    range.min = cell->text();
    break;
  case 2:
    range.max = cell->text();
    break;
  case 3:
    range.label = cell->text();
    break;
  case 4:
    range.normal = cell->checkState() == Qt::Checked;
    break;
  }
}
void CalibrationConfigDlg::on_btnAddProfile_clicked() {
  if (m_profiles.size() >= 30)
    return;
  ItemPo candidate = m_document;
  for (const auto &draft : m_profiles)
    if (!findEntityById(candidate.rangeProfiles, draft.id)) {
      RangeProfilePo profile;
      profile.id = draft.id;
      profile.name = draft.name;
      candidate.rangeProfiles.append(profile);
    }
  const EntityId id = TemporaryIdAllocator(candidate).next();
  int serial = m_profiles.size() + 1;
  QString name;
  do {
    name = tr("参考范围组%1").arg(serial++);
  } while (
      std::any_of(m_profiles.cbegin(), m_profiles.cend(),
                  [&name](const ProfileDraft &p) { return p.name == name; }));
  m_profiles.append({id, name, defaultRanges()});
  refreshProfiles(id);
}
void CalibrationConfigDlg::on_btnRenameProfile_clicked() {
  auto *draft = profile(selectedProfile());
  if (!draft)
    return;
  bool ok = false;
  const QString name =
      QInputDialog::getText(this, tr("重命名参考范围"), tr("配置名称"),
                            QLineEdit::Normal, draft->name, &ok)
          .trimmed();
  if (!ok || name.isEmpty() || name == draft->name)
    return;
  draft->name = name;
  ui->referenceRangeLibrary->currentItem()->setText(name);
  refreshRangeCombos();
}
void CalibrationConfigDlg::on_btnDeleteProfile_clicked() {
  const EntityId id = selectedProfile();
  if (!id)
    return;
  for (const auto &binding : m_bindings)
    if (binding.rangeProfileId == id) {
      QMessageBox::warning(this, tr("配置仍被引用"),
                           tr("请先将使用该配置的组合切换到其他参考范围。"));
      return;
    }
  for (int row = 0; row < m_profiles.size(); ++row)
    if (m_profiles[row].id == id) {
      m_profiles.removeAt(row);
      break;
    }
  refreshProfiles(0);
}
void CalibrationConfigDlg::on_btnAddRow_clicked() {
  auto *draft = profile(selectedProfile());
  if (!draft || draft->ranges.size() >= 6)
    return;
  bool ok = false;
  double low =
      draft->ranges.isEmpty() ? 0 : draft->ranges.last().max.toDouble(&ok);
  if (!ok)
    low = 0;
  const QString minText = rangeBoundText(low);
  QString maxText = rangeBoundText(low + 10);
  // Adding an integer should not introduce extra decimal places (1.12 + 10).
  const int decimals = decimalPlaces(minText);
  if (decimalPlaces(maxText) > decimals)
    maxText = QString::number(low + 10, 'f', decimals);
  const int row = draft->ranges.size();
  draft->ranges.append({minText, maxText, {}, row == 0});
  showProfile();
  ui->rangeRows->selectRow(row);
}
void CalibrationConfigDlg::on_btnRemoveRow_clicked() {
  auto *draft = profile(selectedProfile());
  const int row = selectedRangeRow();
  if (!draft || row < 0 || row >= draft->ranges.size() ||
      draft->ranges.size() <= 1)
    return;
  draft->ranges.removeAt(row);
  if (std::none_of(draft->ranges.cbegin(), draft->ranges.cend(),
                   [](const RangeDraft &r) { return r.normal; }))
    draft->ranges[0].normal = true;
  showProfile();
  ui->rangeRows->selectRow(qMin(row, draft->ranges.size() - 1));
}
bool CalibrationConfigDlg::buildDocument(ItemPo &candidate, QString &error,
                                         QString &errorPath) const {
  candidate = m_document;
  candidate.rangeProfiles.clear();
  candidate.bindings.clear();
  for (int profileIndex = 0; profileIndex < m_profiles.size(); ++profileIndex) {
    const auto &draft = m_profiles[profileIndex];
    RangeProfilePo result;
    result.id = draft.id;
    result.name = draft.name.trimmed();
    for (int rangeIndex = 0; rangeIndex < draft.ranges.size(); ++rangeIndex) {
      const auto &entry = draft.ranges[rangeIndex];
      bool minOk = false, maxOk = false;
      const double low = entry.min.toDouble(&minOk),
                   high = entry.max.toDouble(&maxOk);
      if (!minOk || !maxOk || !std::isfinite(low) || !std::isfinite(high)) {
        const bool invalidMin = !minOk || !std::isfinite(low);
        errorPath = QStringLiteral("rangeProfiles[%1].ranges[%2].%3")
                        .arg(profileIndex)
                        .arg(rangeIndex)
                        .arg(invalidMin ? QStringLiteral("minValue")
                                        : QStringLiteral("maxValue"));
        error = tr("第%1组第%2行%3无效。")
                    .arg(profileIndex + 1)
                    .arg(rangeIndex + 1)
                    .arg(invalidMin ? tr("最小值") : tr("最大值"));
        return false;
      }
      RangePo value;
      value.id = entry.id;
      value.minValue = low;
      value.maxValue = high;
      value.label = entry.label;
      value.tag = entry.tag;
      value.isNormal = entry.normal;
      result.ranges.append(value);
    }
    candidate.rangeProfiles.append(result);
  }
  for (const auto &binding : m_bindings)
    if (!binding.empty())
      candidate.bindings.append(binding);
  const auto validation = validateCalibrationConfiguration(candidate);
  if (!validation) {
    error = validation.userMessage();
    errorPath = validation.errors.first().path;
    return false;
  }
  return true;
}
void CalibrationConfigDlg::accept() {
  finishActiveEditor(this);
  ItemPo candidate;
  QString error, errorPath;
  if (!buildDocument(candidate, error, errorPath)) {
    QMessageBox::warning(this, tr("配置无效"), error);
    focusValidationError(errorPath);
    return;
  }
  m_document = std::move(candidate);
  QDialog::accept();
}

void CalibrationConfigDlg::focusValidationError(const QString &path) {
  QWidget *editor = ui->bindingMatrix;
  if (path.startsWith("rangeProfiles")) {
    ui->tabs->setCurrentWidget(ui->tabRanges);
    editor = ui->referenceRangeLibrary;
    const auto match =
        QRegularExpression(
            QStringLiteral(
                "^rangeProfiles\\[(\\d+)\\](?:\\.ranges\\[(\\d+)\\])?"))
            .match(path);
    if (match.hasMatch()) {
      ui->referenceRangeLibrary->setCurrentRow(
          match.captured(1).toInt(), QItemSelectionModel::ClearAndSelect);
      if (path.endsWith(".name")) {
        editor = ui->btnRenameProfile;
      } else if (!match.captured(2).isEmpty()) {
        const int row = match.captured(2).toInt();
        const int column = path.endsWith(".tag")       ? 0
                           : path.endsWith(".maxValue") ? 2
                           : path.endsWith(".label")    ? 3
                           : path.endsWith(".isNormal") ? 4
                                                        : 1;
        ui->rangeRows->setCurrentCell(row, column);
        ui->rangeRows->scrollToItem(ui->rangeRows->item(row, column));
        editor = ui->rangeRows;
      }
    }
  } else {
    ui->tabs->setCurrentWidget(ui->tabBindings);
    const auto match =
        QRegularExpression(QStringLiteral("^bindings\\[(\\d+)\\]")).match(path);
    if (match.hasMatch()) {
      int remaining = match.captured(1).toInt();
      for (int row = 0; row < m_bindings.size(); ++row) {
        if (!m_bindings[row].empty() && remaining-- == 0) {
          const int column = path.endsWith(".calibrationFactor")
                                 ? kCalibrationFactorColumn
                                 : path.endsWith(".rangeProfileId") ? 3 : 2;
          ui->bindingMatrix->setCurrentCell(row, column);
          ui->bindingMatrix->scrollTo(
              ui->bindingMatrix->model()->index(row, column));
          if (auto *cell = ui->bindingMatrix->cellWidget(row, column))
            editor = cell;
          break;
        }
      }
    }
  }
  editor->setFocus();
}

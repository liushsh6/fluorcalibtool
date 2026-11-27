#include "CalibPageWgt.h"

#include <QColor>
#include <QImage>
#include <QEvent>
#include <QPainter>
#include <QSvgRenderer>
#include <QDebug>
#include <QInputDialog>
#include <QItemSelectionModel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPalette>
#include <QPushButton>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <algorithm>
#include <cmath>
#include <memory>
#include <limits>
#include <string>
#include <vector>

#include "database/calibfit/iface/PcModelAdapter.hpp"
#include "database/item/ItemValidation.h"
#include "database/show/EnumMappings.h"
#include "middle/service/ItemEditSession.h"
#include "ui_CalibPageWgt.h"
#include "widgets/dialog/CalibrationConfigDlg.h"
#include "widgets/dialog/SegmentConfigDlg.h"
#include "widgets/widget/delegate/DoubleSpinBoxDelegate.h"
#include "widgets/widget/ModuleEditGuard.h"

namespace {
struct AlgoMeta {
  const char *label;
  const char *icon;
  calibfit::FittingAlgo algo;
  bool requireFluor;
};

constexpr double kDefaultLineMin = 0.0;
constexpr double kDefaultLineMax = 100.0;

// Reject half-filled/invalid rows; (0,0) is a legitimate calibrator.
bool readCalibrationPoints(const QStandardItemModel *model,
                           std::vector<double> &xs, std::vector<double> &ys,
                           std::vector<int> *sourceRows = nullptr,
                           QModelIndex *invalidCell = nullptr) {
  xs.clear();
  ys.clear();
  if (sourceRows)
    sourceRows->clear();
  for (int row = 0; row < model->rowCount(); ++row) {
    const QVariant xv = model->data(model->index(row, 0), Qt::EditRole);
    const QVariant yv = model->data(model->index(row, 1), Qt::EditRole);
    const bool blankX = !xv.isValid() || xv.toString().trimmed().isEmpty();
    const bool blankY = !yv.isValid() || yv.toString().trimmed().isEmpty();
    if (blankX && blankY)
      continue;
    if (blankX || blankY) {
      if (invalidCell)
        *invalidCell = model->index(row, blankX ? 0 : 1);
      return false;
    }
    bool okX = false, okY = false;
    const double x = xv.toDouble(&okX), y = yv.toDouble(&okY);
    if (!okX || !okY || !std::isfinite(x) || !std::isfinite(y)) {
      if (invalidCell)
        *invalidCell = model->index(row, !okX || !std::isfinite(x) ? 0 : 1);
      return false;
    }
    xs.push_back(x);
    ys.push_back(y);
    if (sourceRows)
      sourceRows->push_back(row);
  }
  return true;
}

static const AlgoMeta kAlgoMeta[] = {
    {QT_TRANSLATE_NOOP("CalibPageWgt", "1.直线拟合"), "1.Linear.svg",
     calibfit::FittingAlgo::Linear, false},
    {QT_TRANSLATE_NOOP("CalibPageWgt", "2.对数拟合"), "2.Log.svg",
     calibfit::FittingAlgo::Log, true},
    {QT_TRANSLATE_NOOP("CalibPageWgt", "3.指数拟合"), "3.Exp.svg",
     calibfit::FittingAlgo::Exp, true},
    {QT_TRANSLATE_NOOP("CalibPageWgt", "4.幂函数拟合"), "4.Power.svg",
     calibfit::FittingAlgo::Power, true},
    {QT_TRANSLATE_NOOP("CalibPageWgt", "5.希尔曲线拟合"), "5.Hill.svg",
     calibfit::FittingAlgo::Hill, true},
    {QT_TRANSLATE_NOOP("CalibPageWgt", "6.逻辑斯蒂3参数"), "6.Logist3P.svg",
     calibfit::FittingAlgo::Logist3P, true},
    {QT_TRANSLATE_NOOP("CalibPageWgt", "7.逻辑斯蒂4参数"), "7.Logist4P.svg",
     calibfit::FittingAlgo::Logist4P, false},
    {QT_TRANSLATE_NOOP("CalibPageWgt", "8.逻辑斯蒂5参数"), "8.Logist5P.svg",
     calibfit::FittingAlgo::Logist5P, false},
    {QT_TRANSLATE_NOOP("CalibPageWgt", "9.指数5参数"), "9.Exp5P.svg",
     calibfit::FittingAlgo::Exp5P, false},
    {QT_TRANSLATE_NOOP("CalibPageWgt", "10.四参数增长模型"), "10.MMF.svg",
     calibfit::FittingAlgo::MMF, true},
    {QT_TRANSLATE_NOOP("CalibPageWgt", "11.三次样条"), "11.SplineCubic.svg",
     calibfit::FittingAlgo::SplineCubic, false},
    {QT_TRANSLATE_NOOP("CalibPageWgt", "12.分段线性"), "12.MultiLine.svg",
     calibfit::FittingAlgo::MultiLine, false},
    {QT_TRANSLATE_NOOP("CalibPageWgt", "13.分段多项式"), "13.Poly.svg",
     calibfit::FittingAlgo::Poly, false},
};

QPixmap themedFormulaPixmap(const QString &iconName, ThemeMode theme,
                            const QSize &availableSize,
                            qreal devicePixelRatio) {
  if (iconName.isEmpty() || availableSize.isEmpty())
    return QPixmap();

  QSvgRenderer renderer(QStringLiteral(":/Res/calibfit/%1").arg(iconName));
  const QSizeF sourceSize = renderer.viewBoxF().size();
  if (!renderer.isValid() || sourceSize.isEmpty())
    return QPixmap();

  // Keep the formula legible without changing the two-column layout.
  const qreal contentWidth = qMax(0, availableSize.width() - 24);
  const qreal contentHeight = qMax(0, availableSize.height() - 20);
  const qreal scale =
      std::min(qreal(1.8), std::min(contentWidth / sourceSize.width(),
                                    contentHeight / sourceSize.height()));
  if (!(scale > 0.0))
    return QPixmap();

  const QSizeF displaySize = sourceSize * scale;
  const qreal dpr = qMax(qreal(1.0), devicePixelRatio);
  const QSize pixelSize(int(std::ceil(displaySize.width() * dpr)),
                        int(std::ceil(displaySize.height() * dpr)));
  QImage image(pixelSize, QImage::Format_ARGB32_Premultiplied);
  image.fill(Qt::transparent);
  {
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(dpr, dpr);
    renderer.render(&painter, QRectF(QPointF(0.0, 0.0), displaySize));
  }
  if (theme == ThemeMode::VsDark) {
    QPainter painter(&image);
    painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
    painter.fillRect(image.rect(), Qt::white);
  }

  QPixmap pixmap = QPixmap::fromImage(image);
  pixmap.setDevicePixelRatio(dpr);
  return pixmap;
}

std::shared_ptr<calibfit::PcModelAdapter>
modelForCurve(const FittingPo *curve) {
  if (!curve || !curve->coefficients)
    return {};
  auto model = std::make_shared<calibfit::PcModelAdapter>();
  if (!model->create(calibfit::FittingAlgo(curve->method),
                     *curve->coefficients))
    return {};
  model->setDomain(curve->lineMin, curve->lineMax);
  std::vector<double> x, y;
  for (const auto &point : curve->points) {
    x.push_back(point.concentration);
    y.push_back(point.response);
  }
  model->setPoint(x, y);
  return model;
}
void curveData(const FittingPo *curve, std::vector<double> &x,
               std::vector<double> &y) {
  if (curve)
    for (const auto &point : curve->points) {
      x.push_back(point.concentration);
      y.push_back(point.response);
    }
}
} // namespace

CalibPageWgt::CalibPageWgt(QWidget *parent)
    : IPageWidget(parent), ui(new Ui::CalibPageWgt) {
  ui->setupUi(this);

  this->initUi();
  this->initModel();
  connect(&ItemEditSession::instance(), &ItemEditSession::committed, this,
          [this](const IdMap &ids) {
            m_currentCurveId = ids.value(m_currentCurveId, m_currentCurveId);
          });

  connect(&ItemEditSession::instance(), &ItemEditSession::itemChanged, this,
          [this] {
            if (!m_updating)
              refreshItem();
          });
}

CalibPageWgt::~CalibPageWgt() { delete ui; }

void CalibPageWgt::applyTheme(ThemeMode theme) {
  IPageWidget::applyTheme(theme);
  m_themeMode = theme;
  ui->wgtGraphics->applyTheme(theme);
  updateParameterPalette();

  auto index = ui->cbbFittingAlgo->currentIndex();
  if (index < 0 || index >= m_algoOptions.size())
    return;
  const auto &opt = m_algoOptions[index];
  updateFormulaPixmap(opt.iconName);
}

void CalibPageWgt::updateFormulaPixmap(QString currentFormulaIcon) {
  m_formulaIcon = currentFormulaIcon;
  if (m_formulaIcon.isEmpty()) {
    ui->lblFunc->clear();
    return;
  }

  const QPixmap pixmap =
      themedFormulaPixmap(m_formulaIcon, m_themeMode, ui->lblFunc->size(),
                          ui->lblFunc->devicePixelRatioF());
  if (pixmap.isNull())
    ui->lblFunc->clear();
  else
    ui->lblFunc->setPixmap(pixmap);
}

bool CalibPageWgt::eventFilter(QObject *watched, QEvent *event) {
  if (watched == ui->lblFunc && event->type() == QEvent::Resize &&
      !m_formulaIcon.isEmpty())
    updateFormulaPixmap(m_formulaIcon);
  return IPageWidget::eventFilter(watched, event);
}

void CalibPageWgt::updateParameterPalette() {
  if (!ui || !ui->textBrowser)
    return;

  QPalette pal = ui->textBrowser->palette();
  if (m_themeMode == ThemeMode::VsDark) {
    pal.setColor(QPalette::Base, QColor("#1e1e1e"));
    pal.setColor(QPalette::Text, QColor("#ffffff"));
    pal.setColor(QPalette::Link, QColor("#3daee9"));
    pal.setColor(QPalette::Highlight, QColor("#007acc"));
    pal.setColor(QPalette::HighlightedText, QColor("#ffffff"));
    ui->textBrowser->setStyleSheet(
        "QTextBrowser { background-color: #1e1e1e; color: #ffffff; "
        "border: 1px solid #3f3f46; }");
  } else {
    pal.setColor(QPalette::Base, QColor("#ffffff"));
    pal.setColor(QPalette::Text, QColor("#000000"));
    pal.setColor(QPalette::Link, QColor("#2677c0"));
    pal.setColor(QPalette::Highlight, QColor("#3399ff"));
    pal.setColor(QPalette::HighlightedText, QColor("#ffffff"));
    ui->textBrowser->setStyleSheet(
        "QTextBrowser { background-color: #ffffff; color: #000000; "
        "border: 1px solid #d0d0d0; }");
  }
  ui->textBrowser->setPalette(pal);
  ui->textBrowser->viewport()->setPalette(pal);
}

void CalibPageWgt::onEnter(EPageModel) { refreshItem(); }

bool CalibPageWgt::importSolutionResponses(int curveRow,
                                           const QVector<double> &responses) {
  auto &session = ItemEditSession::instance();
  if (!session.hasItem() || responses.isEmpty() || responses.size() > 16 ||
      std::none_of(responses.cbegin(), responses.cend(),
                   [](double v) { return std::isfinite(v); }))
    return false;
  auto next = session.current();
  if (curveRow < -1 || curveRow >= next.curves.size())
    return false;
  if (curveRow == -1) {
    FittingPo curve;
    curve.id = TemporaryIdAllocator(next).next();
    int number = next.curves.size() + 1;
    do {
      curve.name = tr("曲线 %1").arg(number++);
    } while (std::any_of(next.curves.cbegin(), next.curves.cend(),
                        [&](const FittingPo &c) { return c.name == curve.name; }));
    next.curves.append(curve);
    curveRow = next.curves.size() - 1;
  }
  auto &curve = next.curves[curveRow];
  const auto target = curve.id;
  // The newly transferred calibrators must be fitted again before export.
  curve.coefficients.reset();
  curve.coefficientBlob.clear();
  if (!publish(std::move(next))) return false;
  if (m_currentCurveId != target) resetVerificationFactor();
  m_currentCurveId = target;
  refreshItem();
  {
    QSignalBlocker block(m_calibModel);
    for (int row = 0; row < responses.size(); ++row)
      if (std::isfinite(responses[row]))
        m_calibModel->setData(m_calibModel->index(row, 1), responses[row]);
  }
  // Preserve existing X values; missing concentrations stay genuinely blank.
  // The normal edit guard prevents saving or fitting an incomplete row.
  QModelIndex missing;
  if (!syncCalibrationPoints(false, nullptr, &missing)) {
    setValueChange();
    if (missing.isValid()) focusValidationError({}, missing);
  }
  updateSegmentControls();
  return true;
}

bool CalibPageWgt::onLeave(EPageModel) { return finishEditing(true); }

bool CalibPageWgt::save() { return finishEditing(false); }

bool CalibPageWgt::finishEditing(bool leaving) {
  auto &session = ItemEditSession::instance();
  if (!session.hasItem())
    return leaving;
  finishActiveEditor(this);
  QString error, path;
  QModelIndex invalidCell;
  if (syncCalibrationPoints(false, &error, &invalidCell)) {
    const auto validation =
        validateModuleInputs(session.current(), ValidationModule::Calibration);
    if (!validation) {
      error = validation.userMessage();
      path = validation.errors.first().path;
    }
  }
  const bool finished =
      finishModuleEditing(this, error, session.isDirty() || isChangeData(),
                          leaving, tr("继续拟合"));
  if (finished)
    refreshItem();
  else if (!error.isEmpty() && session.hasItem())
    focusValidationError(path, invalidCell);
  return finished;
}

void CalibPageWgt::giveUp() {
  ItemEditSession::instance().discard();
  IPageWidget::giveUp();
  refreshItem();
}

void CalibPageWgt::onSwitchFitting() {
  if (m_updating)
    return;
  const auto *entry = ui->listSubItem->currentItem();
  const EntityId next = entry ? entry->data(Qt::UserRole).toLongLong() : 0;
  if (next != m_currentCurveId && !syncCalibrationPoints(true)) {
    populateProfileList(m_currentCurveId);
    return;
  }
  if (m_currentCurveId != next) resetVerificationFactor();
  m_currentCurveId = next;
  const auto *curve = currentCurve();
  ui->groupBox_2->setEnabled(curve);
  displayFittingPointData(curve);
  displayFittingResult(curve);
  updateSegmentControls();
}

void CalibPageWgt::on_cbbFittingAlgo_currentIndexChanged(int index) {
  if (index < 0 || index >= m_algoOptions.size())
    return;

  const auto &opt = m_algoOptions[index];
  refreshFittingResultForAlgo(opt.algo);
  updateFormulaPixmap(opt.iconName);
  updateSegmentControls();
}

void CalibPageWgt::initUi() {
  ui->lblFunc->installEventFilter(this);
  ui->listSubItem->setSelectionMode(QAbstractItemView::SingleSelection);
  connect(ui->listSubItem, &QListWidget::currentRowChanged, this,
          &CalibPageWgt::onSwitchFitting);
  connect(ui->listSubItem, &QListWidget::itemSelectionChanged, this,
          [this] { updateFittingRowActions(); });
  // The Designer-named buttons are connected by setupUi/connectSlotsByName.
  ui->ledBiasR->setReadOnly(true);
  ui->ledBiasR->setPlaceholderText(QStringLiteral(""));
  ui->dsbxYCoefficient->setDecimals(6);
  ui->dsbxYCoefficient->setRange(0.000001, 999999999.0);
  ui->dsbxYCoefficient->setValue(1.0);
}

void CalibPageWgt::initModel() {
  m_calibModel = new QStandardItemModel(16, 2, this);
  connect(
      m_calibModel, &QAbstractItemModel::dataChanged, this,
      [this](const QModelIndex &, const QModelIndex &, const QVector<int> &) {
        if (!m_updating && !syncCalibrationPoints())
          setValueChange();
        updateSegmentControls();
      });
  m_calibModel->setHeaderData(0, Qt::Horizontal, tr("浓度"));
  m_calibModel->setHeaderData(1, Qt::Horizontal, tr("反应度"));
  ui->tableViewCalib->setModel(m_calibModel);
  ui->tableViewCalib->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);

  DoubleSpinBoxDelegate *delegate;
  ui->tableViewCalib->setItemDelegateForColumn(
      0, delegate = new DoubleSpinBoxDelegate(6, this));
  delegate->setRange(0, 65535 * 100);
  ui->tableViewCalib->setItemDelegateForColumn(
      1, delegate = new DoubleSpinBoxDelegate(6, this));
  delegate->setRange(0, 65535 * 100);

  m_verifyModel = new QStandardItemModel(100, 2, this);
  m_verifyModel->setHeaderData(0, Qt::Horizontal, tr("反应度"));
  m_verifyModel->setHeaderData(1, Qt::Horizontal, tr("校准后浓度"));

  ui->tableViewVerify->setItemDelegateForColumn(
      0, delegate = new DoubleSpinBoxDelegate(6, this));
  delegate->setRange(0, 65535 * 100);
  ui->tableViewVerify->setItemDelegateForColumn(
      1, delegate = new DoubleSpinBoxDelegate(6, this));
  delegate->setRange(0, 65535 * 100);
  ui->tableViewVerify->setModel(m_verifyModel);
  ui->tableViewVerify->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);
  on_btnClear_clicked();
  on_btnClearFP_clicked();

  m_solubilityModel = new QStandardItemModel(16, 4, this);
  m_solubilityModel->setHeaderData(0, Qt::Horizontal, tr("反应度"));
  m_solubilityModel->setHeaderData(1, Qt::Horizontal, tr("浓度"));
  m_solubilityModel->setHeaderData(2, Qt::Horizontal, tr("计算浓度"));
  m_solubilityModel->setHeaderData(3, Qt::Horizontal, tr("偏差%"));
  ui->tableViewSolubility->setModel(m_solubilityModel);
  ui->tableViewSolubility->setEditTriggers(QAbstractItemView::NoEditTriggers);
  ui->tableViewSolubility->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);
  ui->tableViewSolubility->setItemDelegateForColumn(
      0, delegate = new DoubleSpinBoxDelegate(6, this));
  delegate->setRange(-1e9, 1e9);
  ui->tableViewSolubility->setItemDelegateForColumn(
      1, delegate = new DoubleSpinBoxDelegate(6, this));
  delegate->setRange(-1e9, 1e9);
  ui->tableViewSolubility->setItemDelegateForColumn(
      2, delegate = new DoubleSpinBoxDelegate(6, this));
  delegate->setRange(-1e9, 1e9);

  m_reactivityModel = new QStandardItemModel(16, 4, this);
  m_reactivityModel->setHeaderData(0, Qt::Horizontal, tr("浓度"));
  m_reactivityModel->setHeaderData(1, Qt::Horizontal, tr("反应度"));
  m_reactivityModel->setHeaderData(2, Qt::Horizontal, tr("计算反应度"));
  m_reactivityModel->setHeaderData(3, Qt::Horizontal, tr("偏差%"));
  ui->tableViewReactivity->setModel(m_reactivityModel);
  ui->tableViewReactivity->setEditTriggers(QAbstractItemView::NoEditTriggers);
  ui->tableViewReactivity->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);
  ui->tableViewReactivity->setItemDelegateForColumn(
      0, delegate = new DoubleSpinBoxDelegate(6, this));
  delegate->setRange(-1e9, 1e9);
  ui->tableViewReactivity->setItemDelegateForColumn(
      1, delegate = new DoubleSpinBoxDelegate(6, this));
  delegate->setRange(-1e9, 1e9);
  ui->tableViewReactivity->setItemDelegateForColumn(
      2, delegate = new DoubleSpinBoxDelegate(6, this));
  delegate->setRange(-1e9, 1e9);

  connect(
      ui->sbxLineMin, qOverload<double>(&QDoubleSpinBox::valueChanged), this,
      [this](double) { handleLineRangeEdit(true); }, Qt::UniqueConnection);
  connect(
      ui->sbxLineMax, qOverload<double>(&QDoubleSpinBox::valueChanged), this,
      [this](double) { handleLineRangeEdit(false); }, Qt::UniqueConnection);
}

void CalibPageWgt::initAlgo(DeviceType dev) {
  ui->cbbFittingAlgo->blockSignals(true);
  ui->cbbFittingAlgo->clear();
  m_algoOptions.clear();

  const bool isFluor = (dev == DeviceType::DT_Fluor);
  for (const auto &meta : kAlgoMeta) {
    if (meta.requireFluor && !isFluor)
      continue;
    ui->cbbFittingAlgo->addItem(tr(meta.label));
    m_algoOptions.append(AlgoOption{meta.algo, QString::fromLatin1(meta.icon)});
  }
  ui->cbbFittingAlgo->blockSignals(false);

  if (!m_algoOptions.isEmpty()) {
    ui->cbbFittingAlgo->setCurrentIndex(0);
    on_cbbFittingAlgo_currentIndexChanged(0);
  }
}

void CalibPageWgt::displayFittingPointData(const FittingPo *fitPtr) {
  const QSignalBlocker tableBlocker(m_calibModel);
  const calibfit::FittingAlgo targetAlgo =
      fitPtr ? calibfit::FittingAlgo(fitPtr->method)
             : calibfit::FittingAlgo::Linear;
  const int algoIndex = findAlgoIndex(targetAlgo);
  if (algoIndex >= 0 && algoIndex < m_algoOptions.size()) {
    QSignalBlocker block(ui->cbbFittingAlgo);
    ui->cbbFittingAlgo->setCurrentIndex(algoIndex);
    updateFormulaPixmap(m_algoOptions[algoIndex].iconName);
  } else if (!m_algoOptions.isEmpty()) {
    QSignalBlocker block(ui->cbbFittingAlgo);
    ui->cbbFittingAlgo->setCurrentIndex(0);
    updateFormulaPixmap(m_algoOptions[0].iconName);
  }

  syncLineRangeControls(fitPtr);

  std::vector<double> xVect;
  std::vector<double> yVect;
  if (fitPtr) {
    curveData(fitPtr, xVect, yVect);
  }

  m_calibModel->setRowCount(std::max(16, fitPtr ? fitPtr->points.size() : 0));
  const int rowCount = m_calibModel->rowCount();
  const std::size_t limit = static_cast<std::size_t>(rowCount);
  const std::size_t pointCount = std::min({xVect.size(), yVect.size(), limit});
  for (int row = 0; row < rowCount; ++row) {
    if (static_cast<std::size_t>(row) < pointCount) {
      m_calibModel->setData(m_calibModel->index(row, 0), xVect[row]);
      m_calibModel->setData(m_calibModel->index(row, 1), yVect[row]);
      m_calibModel->setData(m_calibModel->index(row, 0),
                            QVariant::fromValue(fitPtr->points[row].id),
                            Qt::UserRole);
    } else {
      m_calibModel->setData(m_calibModel->index(row, 0), QVariant());
      m_calibModel->setData(m_calibModel->index(row, 1), QVariant());
      m_calibModel->setData(m_calibModel->index(row, 0),
                            QVariant::fromValue(qint64(0)), Qt::UserRole);
    }
  }
}

void CalibPageWgt::resetDeviationTables() {
  if (!m_solubilityModel || !m_reactivityModel)
    return;

  for (int row = 0; row < m_solubilityModel->rowCount(); ++row) {
    for (int col = 0; col < m_solubilityModel->columnCount(); ++col) {
      m_solubilityModel->setData(m_solubilityModel->index(row, col), 0);
    }
  }
  for (int row = 0; row < m_reactivityModel->rowCount(); ++row) {
    for (int col = 0; col < m_reactivityModel->columnCount(); ++col) {
      m_reactivityModel->setData(m_reactivityModel->index(row, col), 0);
    }
  }
}

void CalibPageWgt::displayFittingResult(const FittingPo *fitPtr) {
  if (!fitPtr || !fitPtr->coefficients) {
    ui->textBrowser->clear();
    ui->ledBiasR->setText(QStringLiteral("N/A"));
    resetDeviationTables();
    ui->wgtGraphics->clearAll();
    return;
  }

  auto model = modelForCurve(fitPtr);
  if (!model) {
    ui->textBrowser->clear();
    ui->ledBiasR->setText(QStringLiteral("N/A"));
    resetDeviationTables();
    ui->wgtGraphics->clearAll();
    return;
  }

  std::vector<double> xVect;
  std::vector<double> yVect;
  curveData(fitPtr, xVect, yVect);
  if (!xVect.empty() && xVect.size() == yVect.size())
    model->setPoint(xVect, yVect);

  const std::string doc = model->toString();
  if (doc.empty()) {
    ui->textBrowser->clear();
  } else {
    ui->textBrowser->setPlainText(
        QString::fromUtf8(doc.c_str(), static_cast<int>(doc.size())));
  }

  double deviation = model->calculate_deviation_r();
  ui->ledBiasR->setText(std::isfinite(deviation)
                            ? QString::number(deviation, 'f', 6)
                            : QStringLiteral("N/A"));

  resetDeviationTables();

  const int rowCount =
      std::min(m_solubilityModel->rowCount(), m_reactivityModel->rowCount());
  for (int row = 0; row < rowCount; ++row) {
    if (static_cast<std::size_t>(row) >= xVect.size() ||
        static_cast<std::size_t>(row) >= yVect.size())
      break;

    const double x = xVect[static_cast<std::size_t>(row)];
    const double y = yVect[static_cast<std::size_t>(row)];
    if (qFuzzyIsNull(x) && qFuzzyIsNull(y))
      continue;

    const double cx = model->inverse(y);
    const double cy = model->forward(x);

    auto deviationPercent = [](double actual, double calc) -> QString {
      if (!std::isfinite(actual) || !std::isfinite(calc))
        return QStringLiteral("N/A");
      if (qFuzzyIsNull(actual) || qFuzzyIsNull(calc))
        return qFuzzyIsNull(actual) && qFuzzyIsNull(calc)
                   ? QStringLiteral("0%")
                   : QStringLiteral("N/A");
      const double higher = actual > calc ? actual : calc;
      const double lower = actual > calc ? calc : actual;
      if (qFuzzyIsNull(lower))
        return QStringLiteral("N/A");
      const double percent = (higher / lower) * 100.0 - 100.0;
      return QString::number(percent, 'f', 2) + '%';
    };

    const QString dxStr = deviationPercent(x, cx);
    const QString dyStr = deviationPercent(y, cy);

    m_solubilityModel->setData(m_solubilityModel->index(row, 0), y);
    m_solubilityModel->setData(m_solubilityModel->index(row, 1), x);
    m_solubilityModel->setData(m_solubilityModel->index(row, 2), cx);
    m_solubilityModel->setData(m_solubilityModel->index(row, 3), dxStr);

    m_reactivityModel->setData(m_reactivityModel->index(row, 0), x);
    m_reactivityModel->setData(m_reactivityModel->index(row, 1), y);
    m_reactivityModel->setData(m_reactivityModel->index(row, 2), cy);
    m_reactivityModel->setData(m_reactivityModel->index(row, 3), dyStr);
  }

  ui->wgtGraphics->setCurve(*fitPtr);
}

void CalibPageWgt::refreshFittingResultForAlgo(calibfit::FittingAlgo algo) {
  const auto *curve = currentCurve();
  displayFittingResult(curve && curve->method == qint64(algo) ? curve
                                                              : nullptr);
}

std::shared_ptr<calibfit::PcModelAdapter> CalibPageWgt::currentFitModel() {
  auto model = modelForCurve(currentCurve());
  if (!model)
    QMessageBox::warning(this, tr("提示"), tr("请先对数据进行拟合！"));
  return model;
}

const FittingPo *CalibPageWgt::currentCurve() const {
  const auto &session = ItemEditSession::instance();
  return session.hasItem()
             ? findEntityById(session.current().curves, m_currentCurveId)
             : nullptr;
}

int CalibPageWgt::findAlgoIndex(calibfit::FittingAlgo algo) const {
  for (int i = 0; i < m_algoOptions.size(); ++i) {
    if (m_algoOptions[i].algo == algo)
      return i;
  }
  return -1;
}

bool CalibPageWgt::syncCalibrationPoints(bool showError, QString *error,
                                         QModelIndex *invalidCell) {
  if (m_updating || !currentCurve())
    return true;
  std::vector<double> x, y;
  std::vector<int> sourceRows;
  QModelIndex cell;
  if (!readCalibrationPoints(m_calibModel, x, y, &sourceRows, &cell)) {
    const QString message =
        (cell.data().toString().trimmed().isEmpty() ? tr("第%1行%2未填写完整。")
                                                    : tr("第%1行%2无效。"))
            .arg(cell.row() + 1)
            .arg(cell.column() == 0 ? tr("浓度") : tr("反应度"));
    if (error)
      *error = message;
    if (invalidCell)
      *invalidCell = cell;
    if (showError) {
      QMessageBox::warning(this, tr("校准数据"), message);
      focusValidationError({}, cell);
    }
    return false;
  }
  ItemPo next = ItemEditSession::instance().current();
  auto *curve = findEntityById(next.curves, m_currentCurveId);
  QVector<FittPointPo> points;
  for (std::size_t i = 0; i < x.size(); ++i) {
    const QModelIndex xCell = m_calibModel->index(sourceRows[i], 0);
    FittPointPo point;
    point.id = m_calibModel->data(xCell, Qt::UserRole).toLongLong();
    point.concentration = x[i];
    point.response = y[i];
    points.append(point);
  }
  if (curve->points == points) {
    setItemDirty(ItemEditSession::instance().isDirty());
    return true;
  }
  curve->points = points;
  return publish(std::move(next), error);
}

void CalibPageWgt::focusValidationError(const QString &path,
                                        const QModelIndex &invalidCell) {
  QModelIndex cell = invalidCell;
  QWidget *editor = ui->tableViewCalib;
  if (!cell.isValid()) {
    if (path.isEmpty())
      return;
    const auto match =
        QRegularExpression(
            QStringLiteral("^curves\\[(\\d+)\\](?:\\.points\\[(\\d+)\\])?"))
            .match(path);
    if (!match.hasMatch()) {
      ui->btnCalibrationConfig->setFocus();
      return;
    }
    const auto &curves = ItemEditSession::instance().current().curves;
    const int row = match.captured(1).toInt();
    if (row >= curves.size())
      return;
    if (curves[row].id != m_currentCurveId) {
      m_currentCurveId = curves[row].id;
      refreshItem();
    }
    editor = ui->listSubItem;
    if (!match.captured(2).isEmpty()) {
      std::vector<double> x, y;
      std::vector<int> sourceRows;
      const int point = match.captured(2).toInt();
      readCalibrationPoints(m_calibModel, x, y, &sourceRows);
      cell = m_calibModel->index(
          point < int(sourceRows.size()) ? sourceRows[point] : point,
          path.endsWith(".response") ? 1 : 0);
      editor = ui->tableViewCalib;
    } else if (path.endsWith(".lineMin")) {
      editor = ui->sbxLineMin;
    } else if (path.endsWith(".lineMax")) {
      editor = ui->sbxLineMax;
    }
  }
  if (cell.isValid()) {
    ui->tableViewCalib->setCurrentIndex(cell);
    ui->tableViewCalib->scrollTo(cell);
  }
  editor->setFocus();
}

void CalibPageWgt::on_btnClear_clicked() {
  for (int i = 0; i < m_verifyModel->rowCount(); i++) {
    for (int j = 0; j < m_verifyModel->columnCount(); j++) {
      m_verifyModel->setData(m_verifyModel->index(i, j), QVariant());
    }
  }
}

void CalibPageWgt::on_btnClearFP_clicked() {
  {
    const QSignalBlocker blocker(m_calibModel);
    for (int row = 0; row < m_calibModel->rowCount(); ++row)
      for (int col = 0; col < 2; ++col)
        m_calibModel->setData(m_calibModel->index(row, col), QVariant());
  }
  syncCalibrationPoints();
  updateSegmentControls();
}

void CalibPageWgt::on_btnFitting_clicked() {
  const int index = ui->cbbFittingAlgo->currentIndex();
  if (index < 0 || index >= m_algoOptions.size() || !currentCurve())
    return;
  if (!syncCalibrationPoints(true))
    return;
  std::vector<double> x, y;
  readCalibrationPoints(m_calibModel, x, y);
  const auto algo = m_algoOptions[index].algo;
  const bool segmented = algo == calibfit::FittingAlgo::MultiLine ||
                         algo == calibfit::FittingAlgo::Poly ||
                         algo == calibfit::FittingAlgo::SplineCubic;
  const auto knots =
      segmented ? currentSegmentBreakpoints(x) : std::vector<double>{};
  if (algo == calibfit::FittingAlgo::MultiLine && knots.empty()) {
    QMessageBox::warning(this, tr("分段设置"),
                         tr("至少需要 2 段及足够的校准点，请先配置分段。"));
    return;
  }
  calibfit::PcModelAdapter model;
  calibfit::FitDiagnostics diagnostics;
  model.setDomain(ui->sbxLineMin->value(), ui->sbxLineMax->value());
  if (!model.fit(algo, x, y, knots,
                 algo == calibfit::FittingAlgo::Poly
                     ? unsigned(currentCurve()->degree)
                     : 2,
                 &diagnostics)) {
    qWarning() << "Calibration fit failed, algorithm:" << int(algo)
               << "status:" << int(diagnostics.status) << "points:" << x.size();
    QString message;
    switch (diagnostics.status) {
    case calibfit::FitStatus::IterationLimit:
      message = tr(
          "达到迭代次数上限，拟合尚未收敛。请检查校准数据或尝试其他拟合方法。");
      break;
    case calibfit::FitStatus::Stalled:
      message =
          tr("拟合过程停滞，尚未收敛。请检查校准数据或尝试其他拟合方法。");
      break;
    case calibfit::FitStatus::NumericalFailure:
      message = tr("拟合计算出现数值异常。请检查校准数据或尝试其他拟合方法。");
      break;
    case calibfit::FitStatus::InvalidInput:
      message = tr("校准数据或拟合设置无效，请检查后重试。");
      break;
    case calibfit::FitStatus::NonInvertible:
      message = tr("拟合曲线在校准区间内不能唯一反算。请检查校准数据或尝试其他"
                   "拟合方法。");
      break;
    default:
      message = tr("拟合失败！");
      break;
    }
    QMessageBox::warning(this, tr("提示"), message);
    return;
  }
  ItemPo next = ItemEditSession::instance().current();
  auto *curve = findEntityById(next.curves, m_currentCurveId);
  curve->method = qint64(algo);
  curve->coefficients = model.coefficients();
  curve->breakpoints = QVector<double>(knots.cbegin(), knots.cend());
  if (publish(std::move(next))) {
    qInfo() << "Calibration fit completed, algorithm:" << int(algo)
            << "points:" << x.size();
    displayFittingResult(currentCurve());
    updateSegmentControls();
  }
}

void CalibPageWgt::on_btnCalcX_clicked() { calculateVerification(true); }

void CalibPageWgt::on_btnCalcY_clicked() { calculateVerification(false); }

void CalibPageWgt::resetVerificationFactor() {
  ui->dsbxYCoefficient->setValue(1.0);
  on_btnClear_clicked();
}

void CalibPageWgt::calculateVerification(bool inverse) {
  finishActiveEditor(this);
  auto model = currentFitModel();
  if (!model) return;
  const double factor = ui->dsbxYCoefficient->value();
  const int source = inverse ? 0 : 1;
  const int destination = inverse ? 1 : 0;
  for (int row = 0; row < m_verifyModel->rowCount(); ++row) {
    const auto input = m_verifyModel->data(m_verifyModel->index(row, source));
    const auto target = m_verifyModel->index(row, destination);
    if (!input.isValid() || input.toString().trimmed().isEmpty()) {
      m_verifyModel->setData(target, QVariant());
      continue;
    }
    bool ok = false;
    const double value = input.toDouble(&ok);
    double result = std::numeric_limits<double>::quiet_NaN();
    if (ok && std::isfinite(value)) {
      // Verification concentration is the final concentration, after the
      // same multiplicative correction used by the instrument binding.
      result = inverse ? model->inverse(value) * factor
                       : model->forward(value / factor);
    }
    m_verifyModel->setData(target, std::isfinite(result) ? QVariant(result)
                                     : QVariant(QStringLiteral("N/A")));
  }
}

void CalibPageWgt::on_btnAutoSort_clicked() {
  std::vector<std::pair<double, double>> xy;
  // 预分配内存以提高性能
  xy.reserve(m_calibModel->rowCount());

  std::vector<double> validX, validY;
  if (!readCalibrationPoints(m_calibModel, validX, validY)) {
    QMessageBox::warning(this, tr("校准数据"),
                         tr("校准点不完整或包含无效数值，无法排序。"));
    return;
  }
  for (size_t i = 0; i < validX.size(); ++i)
    xy.emplace_back(validX[i], validY[i]);

  std::sort(xy.begin(), xy.end(),
            [](auto &a, auto &b) { return a.first < b.first; });

  QSignalBlocker blocker(m_calibModel);
  for (int i = 0; i < m_calibModel->rowCount(); i++) {
    if (static_cast<size_t>(i) < xy.size()) {
      m_calibModel->setData(m_calibModel->index(i, 0), xy[i].first);
      m_calibModel->setData(m_calibModel->index(i, 1), xy[i].second);
    } else {
      m_calibModel->setData(m_calibModel->index(i, 0), QVariant());
      m_calibModel->setData(m_calibModel->index(i, 1), QVariant());
    }
  }
  blocker.unblock();
  syncCalibrationPoints();
  updateSegmentControls();
}

void CalibPageWgt::populateProfileList(EntityId selected) {
  const QSignalBlocker blocker(ui->listSubItem);
  ui->listSubItem->clear();
  if (!ItemEditSession::instance().hasItem())
    return;
  int selectedRow = 0;
  for (const auto &curve : ItemEditSession::instance().current().curves) {
    auto *entry = new QListWidgetItem(curve.name, ui->listSubItem);
    entry->setData(Qt::UserRole, QVariant::fromValue(curve.id));
    if (curve.id == selected)
      selectedRow = ui->listSubItem->count() - 1;
  }
  if (ui->listSubItem->count())
    ui->listSubItem->setCurrentRow(selectedRow,
                                   QItemSelectionModel::ClearAndSelect);
  updateFittingRowActions();
}

void CalibPageWgt::updateFittingRowActions() {
  const auto selected = ui->listSubItem->selectedItems();
  const int row =
      selected.isEmpty() ? -1 : ui->listSubItem->row(selected.first());
  ui->btnRenameFitting->setEnabled(row >= 0);
  ui->btnRemoveFitting->setEnabled(row >= 0);
}

void CalibPageWgt::on_btnCalibrationConfig_clicked() {
  if (!ItemEditSession::instance().hasItem() || !syncCalibrationPoints(true))
    return;
  CalibrationConfigDlg dialog(ItemEditSession::instance().current(), this);
  if (dialog.exec() == QDialog::Accepted)
    publish(dialog.document());
}

void CalibPageWgt::on_btnNewFitting_clicked() {
  auto &session = ItemEditSession::instance();
  if (!session.hasItem() || !syncCalibrationPoints(true))
    return;
  bool ok = false;
  const QString name =
      QInputDialog::getText(
          this, tr("新增曲线"), tr("曲线名称"), QLineEdit::Normal,
          tr("曲线 %1").arg(session.current().curves.size() + 1), &ok)
          .trimmed();
  if (!ok || name.isEmpty())
    return;
  auto next = session.current();
  FittingPo curve;
  curve.id = TemporaryIdAllocator(next).next();
  curve.name = name;
  next.curves.append(curve);
  if (publish(std::move(next))) {
    m_currentCurveId = curve.id;
    refreshItem();
  }
}

void CalibPageWgt::on_btnRenameFitting_clicked() {
  const auto *curve = currentCurve();
  if (!curve)
    return;
  bool ok = false;
  const QString name =
      QInputDialog::getText(this, tr("重命名曲线"), tr("曲线名称"),
                            QLineEdit::Normal, curve->name, &ok)
          .trimmed();
  if (!ok || name.isEmpty())
    return;
  auto next = ItemEditSession::instance().current();
  findEntityById(next.curves, m_currentCurveId)->name = name;
  if (publish(std::move(next)))
    populateProfileList(m_currentCurveId);
}

void CalibPageWgt::on_btnRemoveFitting_clicked() {
  if (!currentCurve())
    return;
  auto next = ItemEditSession::instance().current();
  for (const auto &binding : next.bindings)
    if (binding.curveId == m_currentCurveId) {
      QMessageBox::warning(this, tr("提示"),
                           tr("该曲线已被项目和样本类型引用，请先解除绑定。"));
      return;
    }
  for (int row = 0; row < next.curves.size(); ++row)
    if (next.curves[row].id == m_currentCurveId) {
      next.curves.removeAt(row);
      break;
    }
  if (publish(std::move(next))) {
    m_currentCurveId = 0;
    refreshItem();
  }
}

void CalibPageWgt::syncLineRangeControls(const FittingPo *fitPtr) {
  QSignalBlocker blockMin(ui->sbxLineMin);
  QSignalBlocker blockMax(ui->sbxLineMax);
  const double minValue = !fitPtr ? kDefaultLineMin : fitPtr->lineMin;
  const double rawMax =
      !fitPtr ? kDefaultLineMax : static_cast<double>(fitPtr->lineMax);
  const double maxValue = std::max(minValue, rawMax);
  const double minRounded = static_cast<double>((minValue));
  const double maxRounded = static_cast<double>((maxValue));
  ui->sbxLineMin->setValue(minRounded);
  ui->sbxLineMax->setValue(maxRounded);
}

void CalibPageWgt::handleLineRangeEdit(bool fromMin) {
  if (m_lineRangeGuard || m_updating || !currentCurve())
    return;
  m_lineRangeGuard = true;
  if (ui->sbxLineMin->value() > ui->sbxLineMax->value()) {
    if (fromMin)
      ui->sbxLineMax->setValue(ui->sbxLineMin->value());
    else
      ui->sbxLineMin->setValue(ui->sbxLineMax->value());
  }
  m_lineRangeGuard = false;
  auto next = ItemEditSession::instance().current();
  auto *curve = findEntityById(next.curves, m_currentCurveId);
  curve->lineMin = ui->sbxLineMin->value();
  curve->lineMax = ui->sbxLineMax->value();
  if (publish(std::move(next)))
    displayFittingResult(currentCurve());
}

std::vector<double>
CalibPageWgt::currentSegmentBreakpoints(const std::vector<double> &x) const {
  const auto *curve = currentCurve();
  if (!curve)
    return {};
  auto knots = curve->breakpoints;
  const auto algo = m_algoOptions[ui->cbbFittingAlgo->currentIndex()].algo;
  if (knots.isEmpty() && !curve->coefficients &&
      algo == calibfit::FittingAlgo::MultiLine && x.size() >= 3u) {
    auto sorted = x;
    std::sort(sorted.begin(), sorted.end());
    knots.append(sorted[sorted.size() / 2]);
  }
  return {knots.cbegin(), knots.cend()};
}

void CalibPageWgt::updateSegmentControls() {
  const int index = ui->cbbFittingAlgo->currentIndex();
  const auto algo = index >= 0 && index < m_algoOptions.size()
                        ? m_algoOptions[index].algo
                        : calibfit::FittingAlgo::Linear;
  const bool poly = algo == calibfit::FittingAlgo::Poly;
  const bool segmented = poly || algo == calibfit::FittingAlgo::MultiLine ||
                         algo == calibfit::FittingAlgo::SplineCubic;
  ui->wgtSegmentConfig->setVisible(segmented);
  if (!segmented)
    return;
  const auto *curve = currentCurve();
  if (!curve) {
    ui->lblSegmentSummary->setText(tr("未配置"));
    return;
  }
  QString summary = poly ? tr("%1 段 · %2 次")
                               .arg(curve->breakpoints.size() + 1)
                               .arg(curve->degree)
                         : tr("%1 段").arg(curve->breakpoints.size() + 1);
  if (!curve->coefficients) {
    const QString state =
        curve->breakpoints.isEmpty() && !poly ? tr("未配置") : tr("已配置");
    summary = tr("%1 · %2").arg(state, summary);
  }
  ui->lblSegmentSummary->setText(summary);
}

void CalibPageWgt::on_btnSegmentConfig_clicked() {
  const int index = ui->cbbFittingAlgo->currentIndex();
  if (index < 0 || index >= m_algoOptions.size() || !currentCurve())
    return;
  const auto algo = m_algoOptions[index].algo;
  if (algo != calibfit::FittingAlgo::MultiLine &&
      algo != calibfit::FittingAlgo::Poly &&
      algo != calibfit::FittingAlgo::SplineCubic)
    return;
  if (!syncCalibrationPoints(true))
    return;
  std::vector<double> x, y;
  readCalibrationPoints(m_calibModel, x, y);
  const size_t required = algo == calibfit::FittingAlgo::SplineCubic ? 4 : 3;
  if (x.size() < required) {
    QMessageBox::warning(
        this, tr("分段设置"),
        tr("请至少输入 %1 个有效校准点（最多 16 个）。").arg(required));
    return;
  }
  auto sorted = x;
  std::sort(sorted.begin(), sorted.end());
  if (std::adjacent_find(sorted.begin(), sorted.end()) != sorted.end()) {
    QMessageBox::warning(this, tr("分段设置"), tr("校准浓度不能重复。"));
    return;
  }
  const auto *curve = currentCurve();
  SegmentConfigDlg dialog(algo, x, y, currentSegmentBreakpoints(x),
                          !curve->breakpoints.isEmpty() ||
                              bool(curve->coefficients),
                          m_themeMode, this, unsigned(curve->degree));
  if (dialog.exec() != QDialog::Accepted)
    return;
  auto next = ItemEditSession::instance().current();
  auto *edited = findEntityById(next.curves, m_currentCurveId);
  const auto knots = dialog.breakpoints();
  edited->breakpoints = QVector<double>(knots.begin(), knots.end());
  edited->degree = int(dialog.degree());
  if (publish(std::move(next))) {
    updateSegmentControls();
    on_btnFitting_clicked();
  }
}

bool CalibPageWgt::publish(ItemPo next, QString *error) {
  const bool previous = m_updating;
  m_updating = true;
  QString publishError;
  const bool accepted = ItemEditSession::instance().replaceWorking(
      std::move(next), &publishError);
  m_updating = previous;
  if (error)
    *error = publishError;
  if (!accepted) {
    if (!error)
      QMessageBox::warning(this, tr("配置无效"), publishError);
  } else {
    emit valueChange();
  }
  return accepted;
}
void CalibPageWgt::refreshItem() {
  m_updating = true;
  auto &session = ItemEditSession::instance();
  const EntityId itemId = session.hasItem() ? session.current().id : 0;
  const auto previousCurve = m_currentCurveId;
  if (session.hasItem())
    initAlgo(DeviceType(session.current().deviceType));
  populateProfileList(m_currentCurveId);
  auto *entry = ui->listSubItem->currentItem();
  m_currentCurveId = entry ? entry->data(Qt::UserRole).toLongLong() : 0;
  if (itemId != m_verificationItemId || previousCurve != m_currentCurveId) {
    resetVerificationFactor();
    m_verificationItemId = itemId;
  }
  displayFittingPointData(currentCurve());
  displayFittingResult(currentCurve());
  ui->groupBox_2->setEnabled(currentCurve());
  m_updating = false;
  updateSegmentControls();
}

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
#include <QComboBox>
#include <QCheckBox>
#include <QHeaderView>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QAction>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QMenu>
#include <QToolButton>
#include <QTableWidget>
#include <QTimer>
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

CalibPageWgt::~CalibPageWgt() {
  closeSegmentEditor();
  delete ui;
}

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
  resetSegmentContext();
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

bool CalibPageWgt::onLeave(EPageModel) {
  if (!finishEditing(true)) return false;
  closeSegmentEditor();
  return true;
}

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
  if (error.isEmpty() && m_segmentPending)
    error = tr("分段参数尚未成功拟合。请完成拟合或恢复上次拟合。");
  const bool finished =
      finishModuleEditing(this, error, session.isDirty() || isChangeData() ||
                          m_segmentPending,
                          leaving, tr("继续拟合"));
  if (finished) {
    resetSegmentContext();
    refreshItem();
  }
  else if (!error.isEmpty() && session.hasItem())
    focusValidationError(path, invalidCell);
  return finished;
}

void CalibPageWgt::giveUp() {
  resetSegmentContext();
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
  if (m_currentCurveId != next && m_segmentPending &&
      QMessageBox::question(this, tr("分段设置"),
          tr("放弃尚未应用的分段参数并切换曲线？"),
          QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
    populateProfileList(m_currentCurveId);
    return;
  }
  if (m_currentCurveId != next) {
    resetSegmentContext();
    resetVerificationFactor();
  }
  m_currentCurveId = next;
  const auto *curve = currentCurve();
  ui->groupBox_2->setEnabled(curve);
  displayFittingPointData(curve);
  displayFittingResult(curve);
  updateSegmentControls();
}

void CalibPageWgt::on_cbbFittingAlgo_currentIndexChanged(int index) {
  if (m_updating || index < 0 || index >= m_algoOptions.size())
    return;

  resetSegmentContext();
  const auto &opt = m_algoOptions[index];
  refreshFittingResultForAlgo(opt.algo);
  updateFormulaPixmap(opt.iconName);
  updateSegmentControls();
  if (currentCurve() && currentCurve()->method != qint64(opt.algo)) {
    clearVerificationOutputs();
    if (isSegmented())
      segmentParametersChanged();
  }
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
  for (int degree = 2; degree <= 5; ++degree)
    ui->comboDegree->addItem(QString::number(degree), degree);
  ui->tableSegmentQuality->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  connect(ui->comboSegmentCount, qOverload<int>(&QComboBox::currentIndexChanged),
          this, [this](int index) {
            if (!m_segmentUpdating && index >= 0)
              editSegmentCount(ui->comboSegmentCount->itemData(index).toInt());
          });
  connect(ui->comboDegree, qOverload<int>(&QComboBox::currentIndexChanged),
          this, [this](int index) {
            if (m_segmentUpdating || index < 0) return;
            const int degree = ui->comboDegree->itemData(index).toInt();
            if (degree == m_segmentDegree) return;
            rememberSegmentEdit();
            m_segmentDegree = degree;
            m_segmentPending = true;
            updateSegmentControls();
            segmentParametersChanged();
          });
  connect(ui->chkLiveFit, &QCheckBox::toggled, this, [this](bool enabled) {
    if (enabled && m_segmentPending) fitCurrentCurve(false);
  });
  connect(ui->chkAutoVerify, &QCheckBox::toggled, this, [this](bool enabled) {
    if (enabled) refreshVerification();
  });
  connect(ui->dsbxYCoefficient, qOverload<double>(&QDoubleSpinBox::valueChanged),
          this, [this](double) { refreshVerification(); });
  connect(ui->wgtGraphics, &CurveChartView::segmentGuideMoved,
          this, &CalibPageWgt::moveSegmentGuide);
  connect(ui->wgtGraphics, &CurveChartView::segmentDragStarted, this, [this] {
    m_segmentDragging = true;
    m_segmentDragRecorded = false;
  });
  connect(ui->wgtGraphics, &CurveChartView::segmentDragFinished, this, [this] {
    m_segmentDragging = false;
    m_segmentDragRecorded = false;
  });
  connect(ui->wgtGraphics, &CurveChartView::segmentGuideMenuRequested,
          this, &CalibPageWgt::showGuideMenu);
  connect(ui->comboPreviewRange, qOverload<int>(&QComboBox::activated),
          ui->wgtGraphics, &CurveChartView::setPreviewRangeMode);
  connect(ui->wgtGraphics, &CurveChartView::previewRangeModeChanged,
          this, [this](int mode) {
    const QSignalBlocker block(ui->comboPreviewRange);
    ui->comboPreviewRange->setCurrentIndex(mode);
  });
}

void CalibPageWgt::initModel() {
  m_calibModel = new QStandardItemModel(16, 2, this);
  connect(
      m_calibModel, &QAbstractItemModel::dataChanged, this,
      [this](const QModelIndex &, const QModelIndex &, const QVector<int> &) {
        if (m_updating) return;
        if (!syncCalibrationPoints())
          setValueChange();
        updateSegmentControls();
        const auto *curve = currentCurve();
        if (isSegmented() && curve &&
            (m_segmentPending || (curve->coefficients &&
             curve->method == qint64(selectedAlgorithm())))) {
          m_segmentPending = true;
          if (ui->chkLiveFit->isChecked() && m_segmentReady)
            fitCurrentCurve(false);
          else
            showPendingSegmentResult(tr("分段参数尚未拟合"));
        }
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
  updateSegmentQuality(fitPtr);
  if (!fitPtr || !fitPtr->coefficients) {
    ui->textBrowser->clear();
    ui->ledBiasR->setText(QStringLiteral("N/A"));
    resetDeviationTables();
    if (fitPtr) ui->wgtGraphics->setCurve(*fitPtr);
    else ui->wgtGraphics->clearAll();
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
    // Zero concentration and response are valid calibration data.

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
  if (curve && curve->method != qint64(algo)) {
    auto preview = *curve;
    preview.coefficients.reset();
    displayFittingResult(&preview);
  } else {
    displayFittingResult(curve);
  }
}

std::shared_ptr<calibfit::PcModelAdapter> CalibPageWgt::currentFitModel() {
  const auto *curve = currentCurve();
  auto model = !m_segmentPending && curve &&
               curve->method == qint64(selectedAlgorithm())
                   ? modelForCurve(curve) : nullptr;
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
  m_verificationDirection = -1;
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
  if (isSegmented() && currentCurve() && currentCurve()->coefficients)
    showPendingSegmentResult(tr("校准点不足或浓度重复，无法分段拟合。"));
}

void CalibPageWgt::on_btnFitting_clicked() {
  finishActiveEditor(this);
  fitCurrentCurve(true);
}

void CalibPageWgt::fitCurrentCurve(bool interactive) {
  const int index = ui->cbbFittingAlgo->currentIndex();
  if (index < 0 || index >= m_algoOptions.size() || !currentCurve())
    return;
  QString inputError;
  if (!syncCalibrationPoints(interactive, &inputError)) {
    if (isSegmented()) showPendingSegmentResult(inputError);
    return;
  }
  std::vector<double> x, y;
  if (!readCalibrationPoints(m_calibModel, x, y)) return;
  const auto algo = m_algoOptions[index].algo;
  const bool segmented = algo == calibfit::FittingAlgo::MultiLine ||
                         algo == calibfit::FittingAlgo::Poly ||
                         algo == calibfit::FittingAlgo::SplineCubic;
  if (segmented && !m_segmentReady) {
    showPendingSegmentResult(tr("校准点不足或浓度重复，无法分段拟合。"));
    return;
  }
  const auto knots = segmented
      ? std::vector<double>(m_segmentKnots.cbegin(), m_segmentKnots.cend())
      : std::vector<double>{};
  calibfit::PcModelAdapter model;
  calibfit::FitDiagnostics diagnostics;
  model.setDomain(ui->sbxLineMin->value(), ui->sbxLineMax->value());
  if (!model.fit(algo, x, y, knots,
                 algo == calibfit::FittingAlgo::Poly
                     ? unsigned(m_segmentDegree)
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
    if (segmented) showPendingSegmentResult(message);
    else QMessageBox::warning(this, tr("提示"), message);
    return;
  }
  ItemPo next = ItemEditSession::instance().current();
  auto *curve = findEntityById(next.curves, m_currentCurveId);
  curve->method = qint64(algo);
  curve->coefficients = model.coefficients();
  curve->breakpoints = QVector<double>(knots.cbegin(), knots.cend());
  curve->degree = algo == calibfit::FittingAlgo::Poly ? m_segmentDegree : 2;
  QString publishError;
  if (publish(std::move(next), &publishError)) {
    m_segmentPending = false;
    m_segmentMessage.clear();
    qInfo() << "Calibration fit completed, algorithm:" << int(algo)
            << "points:" << x.size();
    displayFittingResult(currentCurve());
    updateSegmentControls();
    if (ui->chkAutoVerify->isChecked()) refreshVerification();
    else clearVerificationOutputs();
  } else if (segmented) {
    showPendingSegmentResult(publishError);
  } else {
    QMessageBox::warning(this, tr("配置无效"), publishError);
  }
}

void CalibPageWgt::on_btnCalcX_clicked() { calculateVerification(true); }

void CalibPageWgt::on_btnCalcY_clicked() { calculateVerification(false); }

void CalibPageWgt::resetVerificationFactor() {
  m_verificationDirection = -1;
  ui->dsbxYCoefficient->setValue(1.0);
  on_btnClear_clicked();
}

void CalibPageWgt::clearVerificationOutputs() {
  if (!m_verifyModel || m_verificationDirection < 0) return;
  const int column = m_verificationDirection == 1 ? 1 : 0;
  for (int row = 0; row < m_verifyModel->rowCount(); ++row)
    m_verifyModel->setData(m_verifyModel->index(row, column), QVariant());
}

void CalibPageWgt::refreshVerification() {
  if (m_verifyModel && ui->chkAutoVerify->isChecked() &&
      m_verificationDirection >= 0)
    calculateVerification(m_verificationDirection == 1, false);
}

void CalibPageWgt::calculateVerification(bool inverse, bool interactive) {
  if (!m_verifyModel) return;
  if (interactive) finishActiveEditor(this);
  const auto *curve = currentCurve();
  auto model = interactive ? currentFitModel() :
      (!m_segmentPending && curve && curve->method == qint64(selectedAlgorithm())
           ? modelForCurve(curve) : nullptr);
  if (!model) {
    clearVerificationOutputs();
    return;
  }
  if (interactive) m_verificationDirection = inverse ? 1 : 0;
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
  if (publish(std::move(next))) {
    if (m_segmentPending) {
      if (ui->chkLiveFit->isChecked()) fitCurrentCurve(false);
      else showPendingSegmentResult(tr("分段参数尚未拟合"));
    } else {
      refreshFittingResultForAlgo(selectedAlgorithm());
      refreshVerification();
    }
  }
}

calibfit::FittingAlgo CalibPageWgt::selectedAlgorithm() const {
  const int index = ui->cbbFittingAlgo->currentIndex();
  return index >= 0 && index < m_algoOptions.size()
      ? m_algoOptions[index].algo : calibfit::FittingAlgo::Linear;
}

bool CalibPageWgt::isSegmented() const {
  const auto algo = selectedAlgorithm();
  return algo == calibfit::FittingAlgo::MultiLine ||
         algo == calibfit::FittingAlgo::SplineCubic ||
         algo == calibfit::FittingAlgo::Poly;
}

void CalibPageWgt::resetSegmentContext() {
  closeSegmentEditor();
  m_segmentUndo.clear();
  m_segmentRedo.clear();
  m_segmentDragging = false;
  m_segmentDragRecorded = false;
  m_segmentCurveId = 0;
  m_segmentAlgorithm = calibfit::FittingAlgo::Linear;
  m_segmentXs.clear();
  m_segmentKnots.clear();
  m_segmentPending = false;
  m_segmentReady = false;
  m_segmentMessage.clear();
}

void CalibPageWgt::updateSegmentControls() {
  if (m_segmentUpdating || !m_calibModel) return;
  const auto algo = selectedAlgorithm();
  const bool segmented = isSegmented();
  const bool poly = algo == calibfit::FittingAlgo::Poly;
  ui->wgtSegmentConfig->setVisible(segmented);
  ui->wgtGraphics->setToolTip(segmented
      ? tr("点击分段标签选择浓度，拖动标签或虚线调整分段点，右键增删。") : QString());
  ui->wgtSegmentConfig->setEnabled(currentCurve() != nullptr);
  ui->tabWidget->setTabEnabled(ui->tabWidget->indexOf(ui->tabSegmentQuality), segmented);
  if (!segmented || !currentCurve()) {
    closeSegmentEditor();
    ui->wgtGraphics->setSegmentGuides({}, false);
    if (m_segmentRangeActive) {
      m_segmentRangeActive = false;
      ui->wgtGraphics->setPreviewRangeMode(1);
    }
    return;
  }

  const bool changed = m_segmentCurveId != m_currentCurveId ||
                       m_segmentAlgorithm != algo;
  if (changed) {
    resetSegmentContext();
    m_segmentCurveId = m_currentCurveId;
    m_segmentAlgorithm = algo;
    m_segmentRangeActive = true;
    ui->wgtGraphics->setPreviewRangeMode(0);
    const auto *curve = currentCurve();
    if (curve->method == qint64(algo)) {
      m_segmentKnots = curve->breakpoints;
      m_segmentDegree = int(curve->degree);
    } else {
      m_segmentDegree = 2;
    }
  }

  m_segmentUpdating = true;
  const QSignalBlocker countBlock(ui->comboSegmentCount);
  const QSignalBlocker degreeBlock(ui->comboDegree);
  std::vector<double> xs, ys;
  const bool validPoints = readCalibrationPoints(m_calibModel, xs, ys);
  std::sort(xs.begin(), xs.end());
  const bool distinct = std::adjacent_find(xs.begin(), xs.end()) == xs.end();
  const int minimum = algo == calibfit::FittingAlgo::MultiLine ? 2 : 1;
  const int offset = poly ? m_segmentDegree :
      (algo == calibfit::FittingAlgo::SplineCubic ? 3 : 1);
  const int maximum = std::min(int(calibfit::Limits::max_multiline_segments),
                               int(xs.size()) - offset);
  m_segmentReady = validPoints && distinct && maximum >= minimum;
  if (validPoints && distinct && m_segmentXs != xs) {
    m_segmentUndo.clear();
    m_segmentRedo.clear();
    m_segmentXs = xs;
  }
  ui->comboDegree->setVisible(poly);
  ui->lblDegree->setVisible(poly);
  ui->comboDegree->setCurrentIndex(ui->comboDegree->findData(m_segmentDegree));
  ui->comboSegmentCount->clear();
  if (m_segmentReady) {
    m_segmentXs = xs;
    const int desired = std::max(minimum, std::min(maximum, m_segmentKnots.size() + 1));
    bool restore = m_segmentKnots.size() == desired - 1;
    int previous = 0;
    if (restore) {
      for (int k = 0; k < m_segmentKnots.size(); ++k) {
        const double value = m_segmentKnots[k];
        const auto it = std::find_if(xs.begin() + 1, xs.end() - 1,
            [value](double x) {
              return std::abs(x - value) <= 1e-5 * std::max(1.0, std::abs(value));
            });
        if (it == xs.end() - 1 || int(it - xs.begin()) <= previous) {
          restore = false;
          break;
        }
        previous = int(it - xs.begin());
        m_segmentKnots[k] = *it;
      }
    }
    if (!restore) {
      m_segmentKnots.clear();
      for (int k = 1; k < desired; ++k)
        m_segmentKnots.append(xs[k * (int(xs.size()) - 1) / desired]);
    }
    for (int count = minimum; count <= maximum; ++count)
      ui->comboSegmentCount->addItem(QString::number(count), count);
    ui->comboSegmentCount->setCurrentIndex(ui->comboSegmentCount->findData(desired));
  }
  ui->comboSegmentCount->setEnabled(m_segmentReady);
  ui->btnResetSegments->setVisible(m_segmentPending);
  ui->btnResetSegments->setEnabled(m_segmentPending);
  ui->btnEditBreakpoints->setEnabled(m_segmentReady && !m_segmentKnots.isEmpty());
  updateSegmentHistoryActions();
  m_segmentUpdating = false;
  rebuildSegmentSelectors();
  ui->wgtGraphics->setSegmentGuides(m_segmentReady ? m_segmentKnots : QVector<double>{},
                                    m_segmentReady);
  ui->lblSegmentSummary->setVisible(!m_segmentReady || m_segmentPending);
  if (!m_segmentReady)
    ui->lblSegmentSummary->setText(tr("校准点不足或浓度重复，无法分段拟合。"));
  else if (m_segmentPending)
    ui->lblSegmentSummary->setText(m_segmentMessage.isEmpty()
        ? tr("分段参数尚未拟合") : m_segmentMessage);
  else
    ui->lblSegmentSummary->clear();
}

void CalibPageWgt::closeSegmentEditor() {
  if (m_segmentEditor) {
    auto *editor = m_segmentEditor.data();
    m_segmentEditor = nullptr;
    m_segmentEditorLayout = nullptr;
    editor->close();
  }
}

void CalibPageWgt::on_btnEditBreakpoints_clicked() {
  if (!m_segmentReady || m_segmentKnots.isEmpty()) return;
  if (m_segmentEditor) {
    m_segmentEditor->raise();
    m_segmentEditor->activateWindow();
    return;
  }
  auto *editor = new QDialog(this, Qt::Tool);
  editor->setAttribute(Qt::WA_DeleteOnClose);
  editor->setWindowTitle(tr("分段点设置"));
  editor->setModal(false);
  auto *outer = new QVBoxLayout(editor);
  auto *contents = new QWidget(editor);
  m_segmentEditorLayout = new QFormLayout(contents);
  auto *scroll = new QScrollArea(editor);
  scroll->setWidgetResizable(true);
  scroll->setWidget(contents);
  scroll->setMinimumWidth(220);
  outer->addWidget(scroll);
  auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, editor);
  outer->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::rejected, editor, &QDialog::close);
  m_segmentEditor = editor;
  rebuildSegmentSelectors();
  editor->resize(290, std::min(460, 100 + m_segmentKnots.size() * 36));
  editor->move(ui->btnEditBreakpoints->mapToGlobal(QPoint(0, ui->btnEditBreakpoints->height())));
  editor->show();
}

void CalibPageWgt::rebuildSegmentSelectors() {
  if (!m_segmentEditor || !m_segmentEditorLayout) return;
  auto *layout = m_segmentEditorLayout;
  // Remove old widgets after the current combobox signal has returned.
  while (layout->rowCount() > 0) {
    const auto row = layout->takeRow(0);
    for (auto *item : {row.labelItem, row.fieldItem}) {
      if (!item) continue;
      if (auto *widget = item->widget()) {
        widget->disconnect(this);
        widget->setObjectName(QString());
        widget->hide();
        widget->deleteLater();
      }
      delete item;
    }
  }
  if (!m_segmentReady || m_segmentKnots.isEmpty()) return;
  for (int i = 0; i < m_segmentKnots.size(); ++i) {
    auto *combo = new QComboBox(m_segmentEditor.data());
    combo->setObjectName(QStringLiteral("comboBreakpoint%1").arg(i + 1));
    const double lower = i ? m_segmentKnots[i - 1] : m_segmentXs.front();
    const double upper = i + 1 < m_segmentKnots.size()
        ? m_segmentKnots[i + 1] : m_segmentXs.back();
    for (double value : m_segmentXs)
      if (value > lower && value < upper)
        combo->addItem(QString::number(value, 'g', 12), value);
    combo->setCurrentIndex(combo->findData(m_segmentKnots[i]));
    layout->addRow(tr("分段点 %1").arg(i + 1), combo);
    connect(combo, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this, combo, i](int index) {
      if (m_segmentUpdating || index < 0 || i >= m_segmentKnots.size()) return;
      moveSegmentGuide(i, combo->itemData(index).toDouble());
    });
  }
}

void CalibPageWgt::showGuideMenu(int index, double value, QPoint globalPos, bool editOnly) {
  if (!m_segmentReady || !isSegmented()) return;
  QMenu menu(this);
  QMenu *choices = &menu;
  if (index >= 0 && index < m_segmentKnots.size()) {
    if (!editOnly) choices = menu.addMenu(tr("修改分段点"));
    const double lower = index ? m_segmentKnots[index - 1] : m_segmentXs.front();
    const double upper = index + 1 < m_segmentKnots.size()
        ? m_segmentKnots[index + 1] : m_segmentXs.back();
    for (double candidate : m_segmentXs) {
      if (candidate <= lower || candidate >= upper) continue;
      auto *action = choices->addAction(QString::number(candidate, 'g', 12));
      action->setCheckable(true);
      action->setChecked(candidate == m_segmentKnots[index]);
      connect(action, &QAction::triggered, this, [this, index, candidate] {
        moveSegmentGuide(index, candidate);
      });
    }
    if (!editOnly) {
      auto *remove = menu.addAction(tr("删除分段点"));
      const int minimum = selectedAlgorithm() == calibfit::FittingAlgo::MultiLine ? 2 : 1;
      remove->setEnabled(m_segmentKnots.size() + 1 > minimum);
      connect(remove, &QAction::triggered, this, [this, index] { removeSegmentGuide(index); });
    }
  } else if (!editOnly) {
    auto *add = menu.addAction(tr("添加分段点"));
    add->setEnabled(ui->comboSegmentCount->findData(m_segmentKnots.size() + 2) >= 0);
    connect(add, &QAction::triggered, this, [this, value] { addSegmentGuide(value); });
  }
  if (!editOnly) {
    menu.addSeparator();
    auto *all = menu.addAction(tr("分段点设置"));
    all->setEnabled(!m_segmentKnots.isEmpty());
    connect(all, &QAction::triggered, this, &CalibPageWgt::on_btnEditBreakpoints_clicked);
  }
  if (!menu.actions().isEmpty()) menu.exec(globalPos);
}

void CalibPageWgt::addSegmentGuide(double value) {
  if (!m_segmentReady ||
      ui->comboSegmentCount->findData(m_segmentKnots.size() + 2) < 0) return;
  bool found = false;
  double nearest = 0.0;
  for (size_t i = 1; i + 1 < m_segmentXs.size(); ++i) {
    const double candidate = m_segmentXs[i];
    if (m_segmentKnots.contains(candidate)) continue;
    if (!found || std::abs(candidate - value) < std::abs(nearest - value)) {
      nearest = candidate;
      found = true;
    }
  }
  if (!found) return;
  rememberSegmentEdit();
  m_segmentKnots.append(nearest);
  std::sort(m_segmentKnots.begin(), m_segmentKnots.end());
  segmentParametersChanged();
}

void CalibPageWgt::removeSegmentGuide(int index) {
  const int minimum = selectedAlgorithm() == calibfit::FittingAlgo::MultiLine ? 2 : 1;
  if (!m_segmentReady || index < 0 || index >= m_segmentKnots.size() ||
      m_segmentKnots.size() + 1 <= minimum) return;
  rememberSegmentEdit();
  m_segmentKnots.removeAt(index);
  segmentParametersChanged();
}

void CalibPageWgt::rememberSegmentEdit() {
  if (m_segmentDragging && m_segmentDragRecorded) return;
  m_segmentUndo.append(SegmentEdit{m_segmentKnots, m_segmentDegree});
  if (m_segmentUndo.size() > 100) m_segmentUndo.removeFirst();
  m_segmentRedo.clear();
  if (m_segmentDragging) m_segmentDragRecorded = true;
  updateSegmentHistoryActions();
}

void CalibPageWgt::updateSegmentHistoryActions() {
  ui->btnUndoSegments->setEnabled(!m_segmentUndo.isEmpty());
  ui->btnRedoSegments->setEnabled(!m_segmentRedo.isEmpty());
}

void CalibPageWgt::applySegmentHistory(QVector<SegmentEdit> &from,
                                       QVector<SegmentEdit> &to) {
  if (from.isEmpty() || !isSegmented()) return;
  to.append(SegmentEdit{m_segmentKnots, m_segmentDegree});
  const auto state = from.takeLast();
  m_segmentKnots = state.knots;
  m_segmentDegree = state.degree;
  m_segmentPending = true;
  updateSegmentControls();
  const auto *curve = currentCurve();
  if (curve && curve->coefficients && curve->method == qint64(selectedAlgorithm()) &&
      curve->breakpoints == m_segmentKnots && curve->degree == m_segmentDegree) {
    m_segmentPending = false;
    m_segmentMessage.clear();
    displayFittingResult(curve);
    updateSegmentControls();
    refreshVerification();
  } else {
    segmentParametersChanged();
  }
}

void CalibPageWgt::on_btnUndoSegments_clicked() {
  applySegmentHistory(m_segmentUndo, m_segmentRedo);
}

void CalibPageWgt::on_btnRedoSegments_clicked() {
  applySegmentHistory(m_segmentRedo, m_segmentUndo);
}

void CalibPageWgt::editSegmentCount(int count) {
  if (!m_segmentReady || count < 1 || count == m_segmentKnots.size() + 1) return;
  rememberSegmentEdit();
  m_segmentKnots.clear();
  for (int k = 1; k < count; ++k)
    m_segmentKnots.append(m_segmentXs[k * (int(m_segmentXs.size()) - 1) / count]);
  segmentParametersChanged();
}

void CalibPageWgt::moveSegmentGuide(int index, double value) {
  if (!m_segmentReady || index < 0 || index >= m_segmentKnots.size()) return;
  const double lower = index ? m_segmentKnots[index - 1] : m_segmentXs.front();
  const double upper = index + 1 < m_segmentKnots.size()
      ? m_segmentKnots[index + 1] : m_segmentXs.back();
  double nearest = m_segmentKnots[index];
  for (double candidate : m_segmentXs)
    if (candidate > lower && candidate < upper &&
        std::abs(candidate - value) < std::abs(nearest - value))
      nearest = candidate;
  if (nearest == m_segmentKnots[index]) return;
  rememberSegmentEdit();
  m_segmentKnots[index] = nearest;
  segmentParametersChanged();
}

void CalibPageWgt::segmentParametersChanged() {
  if (!isSegmented() || m_updating) return;
  m_segmentPending = true;
  m_segmentMessage.clear();
  if (ui->chkLiveFit->isChecked() && m_segmentReady)
    fitCurrentCurve(false);
  else
    showPendingSegmentResult(tr("分段参数尚未拟合"));
}

void CalibPageWgt::showPendingSegmentResult(const QString &message) {
  m_segmentPending = true;
  m_segmentMessage = currentCurve() && currentCurve()->coefficients
      ? tr("%1（上次有效曲线未被覆盖）").arg(message)
      : message;
  if (const auto *curve = currentCurve()) {
    auto preview = *curve;
    preview.coefficients.reset();
    displayFittingResult(&preview);
  } else {
    displayFittingResult(nullptr);
  }
  clearVerificationOutputs();
  updateSegmentControls();
}

void CalibPageWgt::on_btnResetSegments_clicked() {
  const auto *curve = currentCurve();
  if (!curve) return;
  resetSegmentContext();
  const int index = findAlgoIndex(calibfit::FittingAlgo(curve->method));
  if (index >= 0) {
    const QSignalBlocker block(ui->cbbFittingAlgo);
    ui->cbbFittingAlgo->setCurrentIndex(index);
    updateFormulaPixmap(m_algoOptions[index].iconName);
  }
  displayFittingResult(curve);
  updateSegmentControls();
  refreshVerification();
}

void CalibPageWgt::updateSegmentQuality(const FittingPo *curve) {
  auto *table = ui->tableSegmentQuality;
  table->setRowCount(0);
  if (!curve || !curve->coefficients) return;
  const auto algo = calibfit::FittingAlgo(curve->method);
  if (algo != calibfit::FittingAlgo::MultiLine &&
      algo != calibfit::FittingAlgo::SplineCubic && algo != calibfit::FittingAlgo::Poly)
    return;
  auto model = modelForCurve(curve);
  if (!model || curve->points.isEmpty()) return;
  std::vector<std::pair<double, double>> sorted;
  for (const auto &point : curve->points)
    sorted.emplace_back(point.concentration, point.response);
  std::sort(sorted.begin(), sorted.end());
  std::vector<double> x, y;
  for (const auto &point : sorted) {
    x.push_back(point.first);
    y.push_back(point.second);
  }
  model->setPoint(x, y);
  const auto cuts = model->breakpoints();
  table->setRowCount(int(cuts.size()) + 1);
  auto first = x.cbegin();
  double low = x.front();
  for (int i = 0; i < table->rowCount(); ++i) {
    const bool final = i == table->rowCount() - 1;
    const double high = final ? x.back() : cuts[size_t(i)];
    const auto last = final ? x.cend() : std::lower_bound(first, x.cend(), high);
    const auto count = size_t(last - first);
    const double r = model->calculate_deviation_r(size_t(first - x.cbegin()), count);
    table->setItem(i, 0, new QTableWidgetItem(QString::number(i + 1)));
    table->setItem(i, 1, new QTableWidgetItem(
        QStringLiteral("%1 ~ %2").arg(low, 0, 'g', 8).arg(high, 0, 'g', 8)));
    table->setItem(i, 2, new QTableWidgetItem(QString::number(qulonglong(count))));
    table->setItem(i, 3, new QTableWidgetItem(std::isfinite(r)
        ? QString::number(r, 'f', 6) : QStringLiteral("N/A")));
    first = last;
    low = high;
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
    resetSegmentContext();
    resetVerificationFactor();
    m_verificationItemId = itemId;
  }
  displayFittingPointData(currentCurve());
  if (m_segmentPending && currentCurve()) {
    auto preview = *currentCurve();
    preview.coefficients.reset();
    displayFittingResult(&preview);
    clearVerificationOutputs();
  } else {
    displayFittingResult(currentCurve());
  }
  ui->groupBox_2->setEnabled(currentCurve());
  m_updating = false;
  updateSegmentControls();
}

#include "SegmentConfigDlg.h"
#include "database/calibfit/iface/PcModelAdapter.hpp"
#include "ui_SegmentConfigDlg.h"

#include <QAbstractAxis>
#include <QChart>
#include <QChartView>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFrame>
#include <QHeaderView>
#include <QLegend>
#include <QLineSeries>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScatterSeries>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QStandardItemModel>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTimer>
#include <QValueAxis>

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>

QT_CHARTS_USE_NAMESPACE

class SegmentedChartView final : public QChartView {
public:
  explicit SegmentedChartView(QChart *chart, QWidget *parent)
      : QChartView(chart, parent) {
    setMouseTracking(true);
    viewport()->setMouseTracking(true);
  }

  std::function<void(int, double)> onMove;
  std::function<std::vector<double>()> currentKnots;
  void setCurve(QLineSeries *curve) { m_curve = curve; }

  void setGuides(const QVector<QLineSeries *> &guides) {
    m_guides = guides;
    if (m_guides.isEmpty() && m_active < 0) {
      setHovered(-1);
      return;
    }
    if (m_hovered >= m_guides.size())
      m_hovered = -1;
    updateGuideAppearance();
  }

protected:
  void mousePressEvent(QMouseEvent *event) override {
    const int index = hitTest(event->pos());
    if (event->button() == Qt::LeftButton && index >= 0) {
      m_active = index;
      setHovered(index);
      event->accept();
      return;
    }
    QChartView::mousePressEvent(event);
  }

  void mouseMoveEvent(QMouseEvent *event) override {
    if (m_active >= 0 && m_curve && onMove) {
      const QPointF pos = chart()->mapFromScene(mapToScene(event->pos()));
      onMove(m_active, chart()->mapToValue(pos, m_curve).x());
      setHovered(m_active);
      event->accept();
      return;
    }
    QChartView::mouseMoveEvent(event);
    setHovered(hitTest(event->pos()));
  }

  void mouseReleaseEvent(QMouseEvent *event) override {
    if (m_active >= 0 && event->button() == Qt::LeftButton) {
      m_active = -1;
      setHovered(hitTest(event->pos()));
      event->accept();
      return;
    }
    QChartView::mouseReleaseEvent(event);
  }

  bool viewportEvent(QEvent *event) override {
    if (event->type() == QEvent::Leave && m_active < 0)
      setHovered(-1);
    return QChartView::viewportEvent(event);
  }

private:
  int hitTest(const QPoint &viewPos) const {
    if (!m_curve || !currentKnots || !onMove)
      return -1;
    const QPointF pos = chart()->mapFromScene(mapToScene(viewPos));
    if (!chart()->plotArea().contains(pos))
      return -1;
    const auto knots = currentKnots();
    int nearest = -1;
    double distance = 12.0;
    for (int i = 0; i < int(knots.size()); ++i) {
      const double x =
          chart()->mapToPosition(QPointF(knots[size_t(i)], 0), m_curve).x();
      const double delta = std::abs(x - pos.x());
      if (delta < distance) {
        nearest = i;
        distance = delta;
      }
    }
    return nearest;
  }

  void setHovered(int index) {
    if (m_hovered != index) {
      m_hovered = index;
      updateGuideAppearance();
      if (index >= 0 && currentKnots) {
        const auto knots = currentKnots();
        if (index < int(knots.size()))
          viewport()->setToolTip(
              tr("拖动调整分段点 %1（浓度：%2）")
                  .arg(index + 1)
                  .arg(knots[size_t(index)], 0, 'g', 8));
      } else {
        viewport()->setToolTip(QString());
      }
    }
    if (index >= 0)
      viewport()->setCursor(Qt::SizeHorCursor);
    else
      viewport()->unsetCursor();
  }

  void updateGuideAppearance() {
    for (int i = 0; i < m_guides.size(); ++i) {
      const bool hovered = i == (m_active >= 0 ? m_active : m_hovered);
      QPen pen(hovered ? QColor("#f3b342") : QColor("#d19537"),
               hovered ? 2.7 : 1.3);
      pen.setStyle(Qt::DashLine);
      m_guides[i]->setPen(pen);
    }
  }

  QLineSeries *m_curve = nullptr; // Owned by QChart.
  QVector<QLineSeries *> m_guides;
  int m_active = -1;
  int m_hovered = -1;
};

SegmentConfigDlg::SegmentConfigDlg(calibfit::FittingAlgo algorithm,
                                   const std::vector<double> &x,
                                   const std::vector<double> &y,
                                   const std::vector<double> &saved,
                                   bool hasExisting, ThemeMode theme,
                                   QWidget *parent, unsigned savedDegree)
    : QDialog(parent), ui(new Ui::SegmentConfigDlg), m_algorithm(algorithm),
      m_theme(theme) {
  ui->setupUi(this);

  std::vector<std::pair<double, double>> pts;
  for (size_t i = 0; i < std::min(x.size(), y.size()); ++i)
    if (std::isfinite(x[i]) && std::isfinite(y[i]))
      pts.emplace_back(x[i], y[i]);
  std::sort(pts.begin(), pts.end());
  for (const auto &p : pts) {
    m_x.push_back(p.first);
    m_y.push_back(p.second);
  }

  if (m_algorithm == calibfit::FittingAlgo::SplineCubic)
    ui->lblDescription->setText(
        tr("三次样条（分段三次多项式） · 函数值及一、二阶导数连续"));
  else if (m_algorithm == calibfit::FittingAlgo::MultiLine)
    ui->lblDescription->setText(
        tr("分段线性回归 · 各段连续，所有校准点参与拟合"));
  else
    ui->lblDescription->setText(
        tr("多项式拟合 · 支持 2～5 次，全局或分段拟合"));

  m_chart = new QChart();
  m_chart->legend()->hide();
  m_chart->setMargins(QMargins(8, 4, 12, 4));
  m_view = new SegmentedChartView(m_chart, ui->frameChart);
  m_view->setRenderHint(QPainter::Antialiasing);
  m_view->setFrameShape(QFrame::NoFrame);
  m_view->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  ui->layoutChartHost->addWidget(m_view);
  m_view->currentKnots = [this] { return breakpoints(); };
  m_view->onMove = [this](int i, double x) { moveBreakpoint(i, x); };

  for (QTableWidget *table : {ui->tableBreakpoints, ui->tableRanges}) {
    auto *header = table->horizontalHeader();
    header->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    header->setSectionResizeMode(1, QHeaderView::Stretch);
    table->verticalHeader()->hide();
    table->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  }
  ui->tableBreakpoints->verticalHeader()->setDefaultSectionSize(31);
  ui->tableBreakpoints->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
  ui->tableRanges->verticalHeader()->setDefaultSectionSize(26);
  ui->tableRanges->horizontalHeader()->setSectionResizeMode(
      2, QHeaderView::ResizeToContents);

  const bool isPolynomial = m_algorithm == calibfit::FittingAlgo::Poly;
  ui->wgtDegree->setVisible(isPolynomial);
  {
    const QSignalBlocker blocker(ui->comboDegree);
    const int choice = ui->comboDegree->findText(QString::number(savedDegree));
    ui->comboDegree->setCurrentIndex(choice >= 0 ? choice : 0);
  }
  updateAvailableSegmentCounts();

  ui->buttonBox->button(QDialogButtonBox::Ok)->setText(tr("应用拟合"));
  ui->buttonBox->button(QDialogButtonBox::Cancel)->setText(tr("取消"));
  ui->buttonBox->button(QDialogButtonBox::RestoreDefaults)
      ->setText(tr("恢复默认"));

  connect(ui->buttonBox, &QDialogButtonBox::accepted, this, [this] {
    if (m_ready)
      accept();
  });
  connect(ui->buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
  connect(ui->buttonBox->button(QDialogButtonBox::RestoreDefaults),
          &QPushButton::clicked, this, &SegmentConfigDlg::resetToDefault);
  connect(ui->comboDegree, qOverload<int>(&QComboBox::currentIndexChanged),
          this, [this](int) {
            updateAvailableSegmentCounts();
            resetBreakpoints();
          });
  connect(ui->comboSegmentCount,
          qOverload<int>(&QComboBox::currentIndexChanged), this,
          [this](int index) {
            if (index >= 0)
              resetBreakpoints();
          });

  // Recover saved knot locations only if they still match current samples.
  const int minimum = isPolynomial ? 1 : 2;
  const int desired =
      hasExisting
          ? std::max(minimum, std::min(int(saved.size()) + 1, maxSegments()))
          : minimum;
  {
    const QSignalBlocker block(ui->comboSegmentCount);
    const int choice =
        ui->comboSegmentCount->findText(QString::number(desired));
    ui->comboSegmentCount->setCurrentIndex(choice >= 0 ? choice : 0);
  }
  if (hasExisting && !saved.empty() && m_x.size() > 2) {
    QVector<int> restored;
    for (double value : saved) {
      const auto it =
          std::find_if(m_x.begin() + 1, m_x.end() - 1, [value](double v) {
            return std::abs(v - value) <= 1e-5 * std::max(1.0, std::abs(value));
          });
      if (it == m_x.end() - 1) {
        restored.clear();
        break;
      }
      restored.push_back(int(it - m_x.begin()));
    }
    if (restored.size() == ui->comboSegmentCount->currentText().toInt() - 1 &&
        std::adjacent_find(restored.cbegin(), restored.cend(),
                           std::greater_equal<int>{}) == restored.cend())
      m_indices = restored;
  }
  if (m_indices.size() != ui->comboSegmentCount->currentText().toInt() - 1) {
    setEvenlySpacedBreakpoints(ui->comboSegmentCount->currentText().toInt());
  }
  rebuildSelectors();
  refreshPreview();
}

SegmentConfigDlg::~SegmentConfigDlg() { delete ui; }

unsigned SegmentConfigDlg::degree() const {
  return m_algorithm == calibfit::FittingAlgo::Poly
             ? unsigned(ui->comboDegree->currentText().toInt())
             : 2;
}

int SegmentConfigDlg::maxSegments() const {
  const int n = int(m_x.size());
  const int maxAllowed = int(calibfit::Limits::max_multiline_segments);
  return std::max(
      0, std::min(maxAllowed, n - (m_algorithm == calibfit::FittingAlgo::Poly
                                       ? int(degree())
                                       : 1)));
}

void SegmentConfigDlg::updateAvailableSegmentCounts() {
  const bool isPolynomial = m_algorithm == calibfit::FittingAlgo::Poly;
  auto *countModel =
      qobject_cast<QStandardItemModel *>(ui->comboSegmentCount->model());
  const int available = maxSegments();
  for (int row = 0; row < ui->comboSegmentCount->count(); ++row) {
    const int count = ui->comboSegmentCount->itemText(row).toInt();
    if (countModel && countModel->item(row))
      countModel->item(row)->setEnabled(count >= (isPolynomial ? 1 : 2) &&
                                        count <= available);
  }
  const int current = ui->comboSegmentCount->currentText().toInt();
  if (current > available || (!isPolynomial && current < 2)) {
    const QSignalBlocker blocker(ui->comboSegmentCount);
    const int idx = ui->comboSegmentCount->findText(
        QString::number(std::max(isPolynomial ? 1 : 2, available)));
    if (idx >= 0)
      ui->comboSegmentCount->setCurrentIndex(idx);
  }
  ui->comboSegmentCount->setEnabled(available >= (isPolynomial ? 1 : 2));
}

void SegmentConfigDlg::setEvenlySpacedBreakpoints(int segments) {
  m_indices.clear();
  if (segments <= 1 || m_x.size() < 2)
    return;
  for (int i = 1; i < segments; ++i)
    m_indices.push_back(i * (int(m_x.size()) - 1) / segments);
}

void SegmentConfigDlg::resetBreakpoints() {
  setEvenlySpacedBreakpoints(ui->comboSegmentCount->currentText().toInt());
  rebuildSelectors();
  refreshPreview();
}

void SegmentConfigDlg::resetToDefault() {
  {
    const QSignalBlocker block(ui->comboDegree);
    ui->comboDegree->setCurrentIndex(0);
  }
  updateAvailableSegmentCounts();
  {
    const QSignalBlocker block(ui->comboSegmentCount);
    ui->comboSegmentCount->setCurrentIndex(ui->comboSegmentCount->findText(
        QString::number(m_algorithm == calibfit::FittingAlgo::Poly ? 1 : 2)));
  }
  resetBreakpoints();
}

std::vector<double> SegmentConfigDlg::breakpoints() const {
  std::vector<double> cuts;
  for (int index : m_indices)
    if (index > 0 && index < int(m_x.size()) - 1)
      cuts.push_back(m_x[size_t(index)]);
  return cuts;
}

void SegmentConfigDlg::rebuildSelectors() {
  // The Designer table manages row geometry and vertical scrolling.
  // Replacing its rows also frees old embedded QComboBox instances.
  auto *table = ui->tableBreakpoints;
  table->setRowCount(0);
  table->setVisible(!m_indices.isEmpty());
  ui->lblBreakpointHint->setText(
      m_algorithm == calibfit::FittingAlgo::Poly && m_indices.isEmpty()
          ? tr("1 段即全局多项式，无需设置分段点。")
      : maxSegments() < 2 ? tr("校准点不足，至少需要 2 段拟合的有效点数。")
                          : tr("选择浓度，或将鼠标移到橙色虚线上拖动调整。"));
  if (m_indices.isEmpty())
    return;
  table->setRowCount(m_indices.size());
  // Limit empty table space; extra breakpoint rows remain scrollable.
  table->setMaximumHeight(
      std::min(193, table->horizontalHeader()->sizeHint().height() +
                        table->verticalHeader()->defaultSectionSize() *
                            m_indices.size() +
                        2 * table->frameWidth() + 2));
  for (int i = 0; i < m_indices.size(); ++i) {
    auto *label = new QTableWidgetItem(tr("分段点 %1").arg(i + 1));
    label->setFlags(Qt::ItemIsEnabled);
    table->setItem(i, 0, label);
    auto *combo = new QComboBox(table);
    combo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    const int first = i == 0 ? 1 : m_indices[i - 1] + 1;
    const int last =
        i + 1 == m_indices.size() ? int(m_x.size()) - 2 : m_indices[i + 1] - 1;
    for (int j = first; j <= last; ++j)
      combo->addItem(QString::number(m_x[size_t(j)], 'g', 8), j);
    const int selected = combo->findData(m_indices[i]);
    if (selected >= 0)
      combo->setCurrentIndex(selected);
    table->setCellWidget(i, 1, combo);
    connect(combo, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this, combo, i](int row) {
              if (row < 0)
                return;
              m_indices[i] = combo->itemData(row).toInt();
              refreshPreview();
              // Do not synchronously destroy a combobox from its own signal
              // handler.
              QTimer::singleShot(0, this, [this] { rebuildSelectors(); });
            });
  }
}

void SegmentConfigDlg::moveBreakpoint(int index, double value) {
  if (index < 0 || index >= m_indices.size())
    return;
  const int first = index ? m_indices[index - 1] + 1 : 1;
  const int last = (index + 1 == m_indices.size()) ? int(m_x.size()) - 2
                                                   : m_indices[index + 1] - 1;
  int nearest = first;
  for (int j = first + 1; j <= last; ++j)
    if (std::abs(m_x[size_t(j)] - value) <
        std::abs(m_x[size_t(nearest)] - value))
      nearest = j;
  if (m_indices[index] != nearest) {
    m_indices[index] = nearest;
    rebuildSelectors();
    refreshPreview();
  }
}

void SegmentConfigDlg::applyChartTheme() {
  const bool dark = m_theme == ThemeMode::VsDark;
  const QColor background(dark ? "#1e1e1e" : "#ffffff");
  const QColor plot(dark ? "#252526" : "#ffffff");
  const QColor text(dark ? "#d4d4d4" : "#222222");
  const QColor grid(dark ? "#3f3f46" : "#e4e4e4");
  m_chart->setBackgroundBrush(background);
  m_chart->setBackgroundRoundness(0);
  m_chart->setPlotAreaBackgroundVisible(true);
  m_chart->setPlotAreaBackgroundBrush(plot);
  for (QAbstractAxis *axis : m_chart->axes()) {
    auto *value = qobject_cast<QValueAxis *>(axis);
    if (!value)
      continue;
    value->setLabelsColor(text);
    value->setTitleBrush(text);
    value->setLinePenColor(text);
    value->setGridLineColor(grid);
  }
  m_view->setBackgroundBrush(background);
}

void SegmentConfigDlg::refreshPreview() {
  m_ready = false;
  m_view->setCurve(nullptr);
  m_view->setGuides({});
  m_chart->removeAllSeries();
  for (QAbstractAxis *axis : m_chart->axes()) {
    m_chart->removeAxis(axis);
    delete axis;
  }
  if (m_x.size() < 2 || m_x.front() >= m_x.back()) {
    ui->tableRanges->setRowCount(0);
    ui->lblFitStatus->setText(tr("无法拟合：有效校准点不足"));
    ui->lblFitMetrics->setText(tr("至少需要两个不同浓度的校准点。"));
    ui->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(false);
    applyChartTheme();
    return;
  }

  auto *curve = new QLineSeries(m_chart);
  auto *points = new QScatterSeries(m_chart);
  curve->setPen(QPen(QColor("#25a7e8"), 2.4));
  points->setMarkerSize(9);
  points->setColor(QColor("#7bbd35"));
  points->setBorderColor(QColor("#7bbd35"));

  double low = std::numeric_limits<double>::infinity();
  double high = -std::numeric_limits<double>::infinity();
  for (size_t i = 0; i < m_x.size(); ++i) {
    points->append(m_x[i], m_y[i]);
    low = std::min(low, m_y[i]);
    high = std::max(high, m_y[i]);
  }

  calibfit::PcModelAdapter model;
  model.setDomain(m_x.front(), m_x.back());
  bool valid = model.fit(m_algorithm, m_x, m_y, breakpoints(), degree());
  double sse = 0.0, maxResidual = 0.0;
  if (valid) {
    for (int i = 0; i <= 280; ++i) {
      const double x = m_x.front() + (m_x.back() - m_x.front()) * i / 280.0;
      const double y = model.forward(x);
      if (!std::isfinite(y)) {
        valid = false;
        break;
      }
      curve->append(x, y);
      low = std::min(low, y);
      high = std::max(high, y);
    }
    for (size_t i = 0; i < m_x.size() && valid; ++i) {
      const double predicted = model.forward(m_x[i]);
      const double difference = predicted - m_y[i];
      const double recovered = model.inverse(predicted);
      if (!std::isfinite(recovered) || !std::isfinite(difference) ||
          std::abs(recovered - m_x[i]) > 1e-3 * std::max(1.0, std::abs(m_x[i])))
        valid = false;
      sse += difference * difference;
      maxResidual = std::max(maxResidual, std::abs(difference));
    }
  }
  m_chart->addSeries(curve);
  m_chart->addSeries(points);
  auto *axisX = new QValueAxis(m_chart);
  auto *axisY = new QValueAxis(m_chart);
  m_chart->addAxis(axisX, Qt::AlignBottom);
  m_chart->addAxis(axisY, Qt::AlignLeft);
  axisX->setRange(m_x.front(), m_x.back());
  const double margin = std::max(0.5, (high - low) * 0.1);
  axisY->setRange(low - margin, high + margin);
  axisX->setLabelFormat("%.3g");
  axisY->setLabelFormat("%.3g");
  axisX->setTickCount(6);
  axisY->setTickCount(6);
  axisX->setTitleText(tr("浓度"));
  axisY->setTitleText(tr("反应度"));
  curve->attachAxis(axisX);
  curve->attachAxis(axisY);
  points->attachAxis(axisX);
  points->attachAxis(axisY);
  m_view->setCurve(curve);

  QVector<QLineSeries *> guides;
  for (double knot : breakpoints()) {
    auto *mark = new QLineSeries(m_chart);
    mark->append(knot, low - margin);
    mark->append(knot, high + margin);
    QPen pen(QColor("#d19537"), 1.3);
    pen.setStyle(Qt::DashLine);
    mark->setPen(pen);
    m_chart->addSeries(mark);
    mark->attachAxis(axisX);
    mark->attachAxis(axisY);
    guides.append(mark);
  }
  m_view->setGuides(guides);
  applyChartTheme();

  QVector<int> boundaries{0};
  for (int index : m_indices)
    boundaries.push_back(index);
  boundaries.push_back(int(m_x.size()) - 1);
  ui->tableRanges->setRowCount(boundaries.size() - 1);
  for (int i = 0; i + 1 < boundaries.size(); ++i) {
    const int first = boundaries[i], last = boundaries[i + 1];
    ui->tableRanges->setItem(i, 0,
                             new QTableWidgetItem(QString::number(i + 1)));
    ui->tableRanges->setItem(
        i, 1,
        new QTableWidgetItem(QString("%1 ~ %2")
                                 .arg(m_x[size_t(first)], 0, 'g', 7)
                                 .arg(m_x[size_t(last)], 0, 'g', 7)));
    ui->tableRanges->setItem(
        i, 2, new QTableWidgetItem(QString::number(last - first + 1)));
  }
  if (valid) {
    ui->lblFitStatus->setText(tr("通过：曲线连续且单调"));
    ui->lblFitMetrics->setText(
        tr("反应度 RMSE：%1\n最大残差：%2\n请结合独立质控评估偏差。")
            .arg(std::sqrt(sse / double(m_x.size())), 0, 'g', 6)
            .arg(maxResidual, 0, 'g', 6));
  } else {
    ui->lblFitStatus->setText(tr("无法拟合：请调整段数或分段点"));
    ui->lblFitMetrics->setText(
        tr("要求曲线单调、可反算，并且参数可稳定求解。"));
  }
  m_ready = valid;
  ui->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(valid);
}

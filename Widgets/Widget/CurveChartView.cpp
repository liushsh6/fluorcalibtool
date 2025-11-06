#include "CurveChartView.h"

#include <QAbstractAxis>
#include <QChart>
#include <QChartView>
#include <QColor>
#include <QEvent>
#include <QLegend>
#include <QLineSeries>
#include <QMouseEvent>
#include <QPen>
#include <QValueAxis>
#include <cmath>
#include <cstring>
#include <limits>
#include <memory>
#include <vector>

#include "Database/Po/FittingPo.h"
#include "Database/calibfit/iface/ModelAdapters.hpp"
#include "ui_CurveChartView.h"

QT_CHARTS_USE_NAMESPACE

namespace {

struct ChartPalette {
  QColor viewBg;
  QColor plotArea;
  QColor axisLabel;
  QColor axisLine;
  QColor grid;
  QColor minorGrid;
  QColor tooltipBg;
  QColor tooltipBorder;
  QColor tooltipText;
};

inline QString colorToCss(const QColor &color, bool withAlpha = false) {
  if (withAlpha) {
    return QStringLiteral("rgba(%1,%2,%3,%4)")
        .arg(color.red())
        .arg(color.green())
        .arg(color.blue())
        .arg(QString::number(color.alphaF(), 'f', 3));
  }
  return color.name(QColor::HexRgb);
}

ChartPalette paletteForTheme(ThemeMode theme) {
  const QColor tooltipBorder = QColor(255, 80, 80, 180);
  if (theme == ThemeMode::VsDark) {
    return {QColor("#1e1e1e"),       QColor("#252526"), QColor("#d4d4d4"),
            QColor("#d4d4d4"),       QColor("#3f3f46"), QColor("#2f2f33"),
            QColor(37, 37, 38, 230), tooltipBorder,     QColor("#d4d4d4")};
  }
  return {QColor("#ffffff"),          QColor("#ffffff"), QColor("#1e1e1e"),
          QColor("#6b6b6b"),          QColor("#d0d0d0"), QColor("#e4e4e4"),
          QColor(255, 255, 255, 230), tooltipBorder,     QColor("#222222")};
}

std::shared_ptr<calibfit::PcModelAdapter>
loadModel(calibfit::FittingAlgo algo, const QByteArray &payload) {
  if (payload.isEmpty())
    return {};
  const std::size_t size = static_cast<std::size_t>(payload.size());
  if (size > calibfit::Limits::max_proto_bytes)
    return {};
  auto adapter = std::make_shared<calibfit::PcModelAdapter>();
  std::vector<uint8_t> bytes(size);
  if (size)
    std::memcpy(bytes.data(), payload.constData(), size);
  if (!adapter->create(algo, std::move(bytes)))
    return {};
  return adapter;
}

} // namespace

static inline QString tipHtml(const QPointF &pt) {
  return QString("x = %1<br/>y = %2")
      .arg(pt.x(), 0, 'g', 8)
      .arg(pt.y(), 0, 'g', 8);
}

CurveChartView::CurveChartView(QWidget *parent)
    : QWidget(parent), ui(new Ui::CurveChartView) {
  ui->setupUi(this);

  setMouseTracking(true);
  ui->chartView->setMouseTracking(true);
  ui->chartView->viewport()->setMouseTracking(true);

  // 关键：在 view 和 viewport 都安装过滤器
  ui->chartView->installEventFilter(this);
  ui->chartView->viewport()->installEventFilter(this);

  ui->chartView->setRenderHint(QPainter::Antialiasing);

  // 基础图表
  auto *chart = new QChart();
  chart->legend()->hide();

  auto *axisX = new QValueAxis();
  auto *axisY = new QValueAxis();
  axisX->setTitleText(tr("浓度(X)"));
  axisY->setTitleText(tr("反应度(Y)"));
  chart->addAxis(axisX, Qt::AlignBottom);
  chart->addAxis(axisY, Qt::AlignLeft);
  axisX->setRange(0, 10);
  axisY->setRange(0, 10);
  axisX->setTickCount(9);
  axisY->setTickCount(9);

  ui->chartView->setChart(chart);
  applyChartPalette();

  // 覆盖层标签（挂在 viewport 上）
  m_tipLabel = new QLabel(ui->chartView->viewport());
  m_tipLabel->setVisible(false);
  m_tipLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
  m_tipLabel->setTextFormat(Qt::RichText);
  m_tipLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
  m_tipLabel->setMargin(m_labelPadding);
  updateTooltipStyle();

  ensureHoverHelpers(axisX, axisY);
  hideHover();
}

CurveChartView::~CurveChartView() { delete ui; }

void CurveChartView::applyTheme(ThemeMode theme) {
  m_themeMode = theme;
  applyChartPalette();
  updateTooltipStyle();
}

void CurveChartView::applyChartPalette() {
  if (!ui || !ui->chartView)
    return;
  QChart *chart = ui->chartView->chart();
  if (!chart)
    return;

  const ChartPalette palette = paletteForTheme(m_themeMode);
  ui->chartView->setBackgroundBrush(palette.viewBg);
  chart->setBackgroundBrush(palette.viewBg);
  chart->setBackgroundRoundness(0);
  chart->setPlotAreaBackgroundBrush(palette.plotArea);
  chart->setPlotAreaBackgroundVisible(true);
  chart->setTitleBrush(palette.axisLabel);

  auto applyAxis = [&](const QList<QAbstractAxis *> &axes) {
    for (QAbstractAxis *axis : axes) {
      if (auto *value = qobject_cast<QValueAxis *>(axis)) {
        value->setLinePenColor(palette.axisLine);
        value->setLabelsColor(palette.axisLabel);
        value->setGridLineColor(palette.grid);
        value->setMinorGridLineColor(palette.minorGrid);
        value->setTitleBrush(palette.axisLabel);
      }
    }
  };

  applyAxis(chart->axes(Qt::Horizontal));
  applyAxis(chart->axes(Qt::Vertical));

  if (QLegend *legend = chart->legend()) {
    legend->setBackgroundVisible(false);
    legend->setLabelColor(palette.axisLabel);
    legend->setPen(QPen(palette.grid));
  }
}

void CurveChartView::updateTooltipStyle() {
  if (!m_tipLabel)
    return;
  const ChartPalette palette = paletteForTheme(m_themeMode);
  const QString css =
      QStringLiteral("QLabel { background-color: %1; border: 1px solid %2; "
                     "border-radius: %3px;"
                     " color: %4; font-size: 12px; padding: %5px; }")
          .arg(colorToCss(palette.tooltipBg, true),
               colorToCss(palette.tooltipBorder, true))
          .arg(m_labelRadius)
          .arg(colorToCss(palette.tooltipText))
          .arg(m_labelPadding);
  m_tipLabel->setStyleSheet(css);
}

void CurveChartView::ensureHoverHelpers(QValueAxis *axisX, QValueAxis *axisY) {
  QChart *chart = ui->chartView->chart();
  if (!chart || !axisX || !axisY)
    return;

  if (!m_hoverSeries) {
    m_hoverSeries = new QScatterSeries(chart);
    m_hoverSeries->setMarkerShape(QScatterSeries::MarkerShapeCircle);
    m_hoverSeries->setMarkerSize(10.0);
    m_hoverSeries->setBorderColor(QColor(255, 80, 80));
    m_hoverSeries->setColor(QColor(255, 80, 80, 80));
    m_hoverSeries->setName(QStringLiteral("_hover_point_"));
  }
  if (!chart->series().contains(m_hoverSeries))
    chart->addSeries(m_hoverSeries);
  m_hoverSeries->attachAxis(axisX);
  m_hoverSeries->attachAxis(axisY);
}

void CurveChartView::hideHover() {
  if (m_hoverSeries)
    m_hoverSeries->clear();
  if (m_tipLabel)
    m_tipLabel->hide();
}

bool CurveChartView::eventFilter(QObject *obj, QEvent *ev) {
  if (obj == ui->chartView || obj == ui->chartView->viewport()) {
    switch (ev->type()) {
    case QEvent::Leave:
      hideHover();
      break;

    case QEvent::Resize:
    case QEvent::Move:
      if (m_tipLabel && m_tipLabel->isVisible())
        m_tipLabel->hide();
      break;

    case QEvent::MouseMove: {
      auto *chart = ui->chartView->chart();
      if (!chart || m_pointsData.isEmpty())
        break;

      const QMouseEvent *me = static_cast<QMouseEvent *>(ev);
      QPointF picked;
      const int dpx = pickNearestPoint(me->pos(), picked);
      if (dpx <= m_pickRadiusPx) {
        if (m_hoverSeries) {
          m_hoverSeries->clear();
          m_hoverSeries->append(picked);
        }
        showTipAt(picked);
      } else {
        hideHover();
      }
      break;
    }

    default:
      break;
    }
  }
  return QWidget::eventFilter(obj, ev);
}

void CurveChartView::setFitting(FittingPtr ptr) {
  auto *chart = ui->chartView->chart();
  if (!chart)
    return;

  // 清空旧 series
  chart->removeAllSeries();
  m_pointsSeries = nullptr;
  m_hoverSeries = nullptr;
  m_pointsData.clear();
  hideHover();

  // 轴
  auto axisX = qobject_cast<QValueAxis *>(chart->axes(Qt::Horizontal).value(0));
  auto axisY = qobject_cast<QValueAxis *>(chart->axes(Qt::Vertical).value(0));
  if (!axisX) {
    axisX = new QValueAxis();
    chart->addAxis(axisX, Qt::AlignBottom);
  }
  if (!axisY) {
    axisY = new QValueAxis();
    chart->addAxis(axisY, Qt::AlignLeft);
  }

  applyChartPalette();

  if (!ptr) {
    ensureHoverHelpers(axisX, axisY);
    hideHover();
    return;
  }

  // 模型
  auto model = loadModel(ptr->m_calibMethon, ptr->m_calibPara);
  if (!model) {
    ensureHoverHelpers(axisX, axisY);
    hideHover();
    return;
  }
  model->setDomain(ptr->m_subItemPtr->m_lineMin, ptr->m_subItemPtr->m_lineMax);

  std::vector<double> xs, ys;
  ptr->getCalibData(xs, ys);
  if (xs.empty() || ys.empty() || xs.size() != ys.size()) {
    ensureHoverHelpers(axisX, axisY);
    hideHover();
    return;
  }

  const double xMin = *std::min_element(xs.begin(), xs.end());
  const double xMax = *std::max_element(xs.begin(), xs.end());
  const double yMin = *std::min_element(ys.begin(), ys.end());
  const double yMax = *std::max_element(ys.begin(), ys.end());
  const uint pointCount = 50;

  const double ix = (xMax - xMin) / std::max<uint>(1, pointCount);
  const double iy = (yMax - yMin) / std::max<uint>(1, pointCount);
  axisX->setRange(xMin - 2 * ix, xMax + 2 * ix);
  axisY->setRange(yMin - 5 * iy, yMax + 5 * iy);

  // 曲线
  auto *line = new QLineSeries(chart);
  for (uint i = 0; i <= pointCount; ++i) {
    const double xx = xMin + i * ix;
    const double yy = model->forward(xx);
    if (std::isfinite(yy))
      line->append(xx, yy);
  }
  chart->addSeries(line);
  line->attachAxis(axisX);
  line->attachAxis(axisY);

  // 原始散点
  m_pointsSeries = new QScatterSeries(chart);
  for (int i = 0; i < static_cast<int>(xs.size()); ++i) {
    const double xx = xs[i], yy = ys[i];
    if (std::isfinite(xx) && std::isfinite(yy)) {
      m_pointsSeries->append(xx, yy);
      m_pointsData.append(QPointF(xx, yy));
    }
  }
  chart->addSeries(m_pointsSeries);
  m_pointsSeries->attachAxis(axisX);
  m_pointsSeries->attachAxis(axisY);

  // 悬停层
  ensureHoverHelpers(axisX, axisY);
  hideHover();
}

void CurveChartView::clearAll() {
  auto *chart = ui->chartView->chart();
  if (!chart)
    return;

  chart->removeAllSeries();
  m_pointsSeries = nullptr;
  m_hoverSeries = nullptr;
  m_pointsData.clear();
  hideHover();
}

// ─────────────────────────────── 坐标转换 helpers
// ───────────────────────────────
QPointF CurveChartView::dataToView(const QPointF &data) const {
  QChart *chart = ui->chartView->chart();
  if (!chart)
    return {};
  // 数据 -> chart 坐标
  const QPointF chartPt = chart->mapToPosition(data);
  // chart 坐标 -> scene 坐标
  const QPointF scenePt = chart->mapToScene(chartPt);
  // scene 坐标 -> view 坐标
  return ui->chartView->mapFromScene(scenePt);
}

QPointF CurveChartView::viewToChart(const QPoint &viewPos) const {
  QChart *chart = ui->chartView->chart();
  if (!chart)
    return {};
  // view -> scene
  const QPointF scenePt = ui->chartView->mapToScene(viewPos);
  // scene -> chart
  return chart->mapFromScene(scenePt);
}

// ─────────────────────────────── 拾取与提示 ───────────────────────────────
int CurveChartView::pickNearestPoint(const QPoint &viewPos,
                                     QPointF &pickedDataPt) {
  QChart *chart = ui->chartView->chart();
  if (!chart || m_pointsData.isEmpty())
    return std::numeric_limits<int>::max();

  // 仅当鼠标位于 plotArea 内部（以 chart 坐标判断）
  const QPointF chartPos = viewToChart(viewPos);
  if (!chart->plotArea().contains(chartPos))
    return std::numeric_limits<int>::max();

  int bestDist = std::numeric_limits<int>::max();
  QPointF bestPt;

  // 遍历散点，比较在 view 坐标系中的像素距离
  for (const QPointF &p : m_pointsData) {
    if (!std::isfinite(p.x()) || !std::isfinite(p.y()))
      continue;
    const QPointF pv = dataToView(p);
    const int dx = int(std::round(pv.x() - viewPos.x()));
    const int dy = int(std::round(pv.y() - viewPos.y()));
    const int dist = int(std::lround(std::sqrt(double(dx * dx + dy * dy))));
    if (dist < bestDist) {
      bestDist = dist;
      bestPt = p;
    }
  }

  if (bestDist <= m_pickRadiusPx)
    pickedDataPt = bestPt;
  return bestDist;
}

void CurveChartView::showTipAt(const QPointF &dataPt) {
  if (!m_tipLabel)
    return;
  QChart *chart = ui->chartView->chart();
  if (!chart)
    return;

  const QPointF viewPos = dataToView(dataPt);
  // 再次确认在 plotArea 内（以 chart 坐标）
  if (!chart->plotArea().contains(viewToChart(viewPos.toPoint()))) {
    hideHover();
    return;
  }

  m_tipLabel->setText(tipHtml(dataPt));
  m_tipLabel->adjustSize();

  // 右上角偏移
  QPoint target = viewPos.toPoint() + QPoint(12, -m_tipLabel->height() - 12);

  // 限制在 viewport 内
  QRect vp = ui->chartView->viewport()->rect();
  if (target.x() + m_tipLabel->width() > vp.right() - 2)
    target.setX(vp.right() - 2 - m_tipLabel->width());
  if (target.x() < vp.left() + 2)
    target.setX(vp.left() + 2);
  if (target.y() < vp.top() + 2)
    target.setY(vp.top() + 2);
  if (target.y() + m_tipLabel->height() > vp.bottom() - 2)
    target.setY(vp.bottom() - 2 - m_tipLabel->height());

  m_tipLabel->move(target);
  m_tipLabel->show();
}

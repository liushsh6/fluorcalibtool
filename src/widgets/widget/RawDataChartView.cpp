#include "RawDataChartView.h"

#include <QAbstractAxis>
#include <QAreaSeries>
#include <QChart>
#include <QColor>
#include <QCursor>
#include <QHBoxLayout>
#include <QGraphicsSimpleTextItem>
#include "database/show/PoEnumMappings.h"
#include <QLegend>
#include <QLegendMarker>
#include <QPen>
#include <QScatterSeries>
#include <QToolTip>
#include <QValueAxis>
#include <QXYSeries>
#include <algorithm>
#include <limits>

#include "MacrosLog.h"
#include "database/po/PeakPo.h"

namespace {
struct ChartPalette {
  QColor viewBg;
  QColor plotArea;
  QColor axisLabel;
  QColor axisLine;
  QColor grid;
  QColor minorGrid;
  QColor legendText;
};

ChartPalette paletteForTheme(ThemeMode theme) {
  if (theme == ThemeMode::VsDark) {
    return {QColor("#1e1e1e"), QColor("#252526"), QColor("#d4d4d4"),
            QColor("#d4d4d4"), QColor("#3f3f46"), QColor("#2f2f33"),
            QColor("#d4d4d4")};
  }
  return {QColor("#f5f5f5"), QColor("#ffffff"), QColor("#1e1e1e"),
          QColor("#6b6b6b"), QColor("#d0d0d0"), QColor("#e4e4e4"),
          QColor("#1e1e1e")};
}

} // namespace

RawDataChartView::RawDataChartView(QWidget *parent) : QWidget{parent} {
  m_chartView = new QChartView();
  m_chartView->setRenderHint(QPainter::Antialiasing);
  m_chartView->setMouseTracking(true);

  QHBoxLayout *layout = new QHBoxLayout(this);
  layout->setSpacing(0);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->addWidget(m_chartView);

  QChart *chart = new QChart();

  m_axisX = new QValueAxis();
  m_axisY = new QValueAxis();
  m_axisX->setTitleText(tr("位置"));
  m_axisY->setTitleText(tr("信号强度"));
  chart->addAxis(m_axisX, Qt::AlignBottom);
  chart->addAxis(m_axisY, Qt::AlignLeft);

  m_axisX->setRange(0, 600);
  m_axisY->setRange(0, 65535);
  m_axisX->setTickCount(9);
  m_axisY->setTickCount(9);

  m_chartView->setChart(chart);
  connect(chart, &QChart::plotAreaChanged, this, [this]() { refreshPeakLabels(); });
  connect(m_axisX, &QValueAxis::rangeChanged, this, [this]() { refreshPeakLabels(); });
  applyChartPalette();

  setShowOnlySelectedArea(true);
}

void RawDataChartView::applyTheme(ThemeMode theme) {
  m_themeMode = theme;
  applyChartPalette();
  refreshSeriesStyles(); // 主题变更后重刷线条 / 填充颜色
  refreshPeakLabels();
}

void RawDataChartView::setPeakVect(PeakPtrVect peakVect) {
  m_peakMap = {{PeakType::PT_C, nullptr},
               {PeakType::PT_T1, nullptr},
               {PeakType::PT_T2, nullptr},
               {PeakType::PT_T3, nullptr}};
  for (auto peak : peakVect) {
    if (peak) m_peakMap[peak->m_peakType] = peak;
  }
  drawPeakRanges();
}

void RawDataChartView::setPointCount(int pointCount) {
  m_axisX->setRange(0, std::max(1, pointCount));
}

void RawDataChartView::appendRawData(const SignalAnalysis &analysis) {
  const auto &rawSignal = analysis.raw;
  QChart *chart = m_chartView->chart();
  if (!chart)
    return;

  // 在添加新系列之前：判断是否已经有“参与最大值计算”的系列
  bool hadDataForMax = false;
  const auto seriesNow = chart->series();
  for (QAbstractSeries *s : seriesNow) {
    if (!s || !s->isVisible())
      continue;
    if (qobject_cast<QScatterSeries *>(s)) {
      hadDataForMax = true;
      break;
    }
    if (qobject_cast<QXYSeries *>(s) && !s->property("ignoreForMax").toBool()) {
      hadDataForMax = true;
      break;
    }
  }

  // —— 主波形：一次性构建并提交 —— //
  auto *series = new QLineSeries(chart);
  const int N = static_cast<int>(rawSignal.size());
  QVector<QPointF> pts;
  pts.reserve(N);
  qreal rawMax = 0.0;
  for (int i = 0; i < N; ++i) {
    const qreal y = rawSignal[static_cast<size_t>(i)];
    if (y > rawMax)
      rawMax = y;
    pts.append(QPointF(i, y));
  }
  series->replace(pts);
  series->setPointsVisible(true); // 允许点被 hover
  chart->addSeries(series);
  series->attachAxis(m_axisX);
  series->attachAxis(m_axisY);
  series->setProperty("yMax", rawMax);

  // 原始数据用蓝色显示（选中状态后面 refreshSeriesStyles 里统一调整）
  QPen wavePen;
  wavePen.setWidth(1);
  wavePen.setColor(waveColor(false));
  series->setPen(wavePen);

  connect(series, &QLineSeries::hovered, this,
          &RawDataChartView::handleSeriesHovered);

  SerialDat dat;
  dat.analysis = analysis;
  dat.wave = series;

  rebuildPeakFills(dat);

  // —— 图例：只挂在主波形上，用编号区分 —— //
  QLegendMarker *marker = nullptr;
  if (auto *legend = chart->legend()) {
    const auto markers = legend->markers(series);
    if (!markers.isEmpty())
      marker = markers.back();
  }

  const int rowIndex = m_seriesDatVect.size();
  dat.marker = marker;
  m_seriesDatVect.append(dat);

  if (marker) {
    m_markerToRow[marker] = rowIndex;

    marker->setLabel(QString::number(rowIndex + 1));

    const ChartPalette palette = paletteForTheme(m_themeMode);
    QBrush labelBrush = marker->labelBrush();
    QColor labelColor = palette.legendText;
    labelColor.setAlphaF(labelBrush.color().alphaF());
    labelBrush.setColor(labelColor);
    marker->setLabelBrush(labelBrush);

    connect(marker, &QLegendMarker::clicked, this,
            &RawDataChartView::handleMarkerClicked);
  }

  // Y 轴自适应：若已经有数据，则不缩小上限
  recalcYAxis(/*keepPrevUpperBound=*/hadDataForMax);

  // 统一更新样式（例如选中行的高亮）
  refreshSeriesStyles();

  // 清理多余 legend（防止隐藏/显示后出现多余条目）
  cleanupLegend();
}

void RawDataChartView::setPeakAlgor(int algor) {
  if (algor < 0)
    algor = 0;
  if (algor > 2)
    algor = 2;
  if (m_peakAlgor == algor)
    return;
  m_peakAlgor = algor;

  for (int i = 0; i < m_seriesDatVect.size(); ++i) {
    rebuildPeakFills(m_seriesDatVect[i]);
  }

  refreshSeriesStyles();
  cleanupLegend();
}

void RawDataChartView::setCurrentRow(int row) {
  if (row < 0 || row >= m_seriesDatVect.size())
    row = -1;
  if (m_currentRow == row)
    return;
  m_currentRow = row;
  refreshSeriesStyles(); // 5) 选中行改变 -> 重新高亮

  // 清理多余 legend（防止隐藏/显示后出现多余条目）
  cleanupLegend();
}

void RawDataChartView::applyChartPalette() {
  if (!m_chartView)
    return;
  QChart *chart = m_chartView->chart();
  if (!chart)
    return;

  const ChartPalette palette = paletteForTheme(m_themeMode);
  m_chartView->setBackgroundBrush(palette.viewBg);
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
    legend->setLabelColor(palette.legendText);
    legend->setPen(QPen(palette.grid));
    for (QLegendMarker *marker : legend->markers()) {
      if (!marker)
        continue;
      QBrush labelBrush = marker->labelBrush();
      QColor labelColor = palette.legendText;
      labelColor.setAlphaF(labelBrush.color().alphaF());
      labelBrush.setColor(labelColor);
      marker->setLabelBrush(labelBrush);
    }
  }
}

void RawDataChartView::removeAllRawData() {
  QChart *chart = m_chartView->chart();
  if (!chart)
    return;

  for (auto &sData : m_seriesDatVect) {
    auto removeSeries = [chart](QAbstractSeries *s) {
      if (!s)
        return;
      chart->removeSeries(s);
      delete s;
    };
    removeSeries(sData.wave);
    for (QAreaSeries *area : sData.fills) {
      removeSeries(area);
    }
  }
  m_seriesDatVect.clear();
  m_markerToRow.clear();
  m_currentRow = -1;

  // 重算轴，避免残留范围
  recalcYAxis(/*keepPrevUpperBound=*/false);
  cleanupLegend();
}

void RawDataChartView::removeOneRawData(int row) {
  if (row < 0 || row >= m_seriesDatVect.size())
    return;

  QChart *chart = m_chartView->chart();
  if (!chart)
    return;

  SerialDat dat = m_seriesDatVect[row];

  auto removeSeries = [chart](QAbstractSeries *s) {
    if (!s)
      return;
    chart->removeSeries(s);
    delete s;
  };
  removeSeries(dat.wave);
  for (QAreaSeries *area : dat.fills) {
    removeSeries(area);
  }

  if (dat.marker)
    m_markerToRow.remove(dat.marker);

  m_seriesDatVect.remove(row);

  // 重新整理 marker -> 行号 映射，以及 marker 上的标签序号
  m_markerToRow.clear();
  for (int i = 0; i < m_seriesDatVect.size(); ++i) {
    auto &sd = m_seriesDatVect[i];
    if (sd.marker) {
      m_markerToRow[sd.marker] = i;
      sd.marker->setLabel(QString::number(i + 1));
    }
  }

  if (m_currentRow == row)
    m_currentRow = -1;
  else if (m_currentRow > row)
    m_currentRow -= 1;

  refreshSeriesStyles();
  recalcYAxis(/*keepPrevUpperBound=*/false);
  cleanupLegend();
}

void RawDataChartView::handleMarkerClicked() {
  auto *marker = qobject_cast<QLegendMarker *>(sender());
  if (!marker)
    return;

  const int row = m_markerToRow.value(marker, -1);
  if (row < 0 || row >= m_seriesDatVect.size())
    return;

  SerialDat &dat = m_seriesDatVect[row];
  bool currentVisible = dat.wave ? dat.wave->isVisible() : true;
  const bool willBeVisible = !currentVisible;

  auto setVisible = [willBeVisible](QAbstractSeries *s) {
    if (s)
      s->setVisible(willBeVisible);
  };
  setVisible(dat.wave);
  for (QAreaSeries *area : dat.fills) {
    setVisible(area);
  }

  marker->setVisible(true);

  // 半透明效果保持
  qreal alpha = willBeVisible ? 1.0 : 0.4;
  auto setAlpha = [alpha](auto &&obj) {
    QColor c = obj.color();
    c.setAlphaF(alpha);
    obj.setColor(c);
  };

  {
    QBrush labelBrush = marker->labelBrush();
    setAlpha(labelBrush);
    marker->setLabelBrush(labelBrush);

    QBrush brush = marker->brush();
    setAlpha(brush);
    marker->setBrush(brush);

    QPen pen = marker->pen();
    setAlpha(pen);
    marker->setPen(pen);
  }

  // 显隐变化后重新适配 Y 轴
  recalcYAxis(/*keepPrevUpperBound=*/false);
  cleanupLegend();

  refreshSeriesStyles(); // 图例显隐变化后，重新套用“只显示选中面积”的规则
}

void RawDataChartView::handleSeriesHovered(const QPointF &point, bool state) {
  if (!state)
    return;
  if (!m_chartView || !m_chartView->chart())
    return;

  // 只在进入点时弹出一次提示
  const QString text =
      tr("x = %1\ny = %2").arg(point.x(), 0, 'f', 0).arg(point.y(), 0, 'f', 0);

  QToolTip::showText(QCursor::pos(), text, m_chartView);
}

void RawDataChartView::drawPeakRanges() {
  auto chart = m_chartView->chart();
  auto axisX = m_axisX;
  auto axisY = m_axisY;

  for (auto s : std::as_const(m_rangeSeries)) {
    chart->removeSeries(s);
    delete s;
  }
  m_rangeSeries.clear();
  for (const auto &entry : m_rangeLabels) delete entry.second;
  m_rangeLabels.clear();

  if (!axisX || !axisY)
    return;

  const qreal yMin = 0.0;
  const qreal yMax = 65535.0;

  for (const auto &pair : qAsConst(m_peakMap)) {
    const PeakPtr &peak = pair;
    if (!peak)
      continue;

    auto makeLine = [&](int xPos) {
      auto *line = new QLineSeries();
      QPen pen(QColor("#cc0000"));
      pen.setWidth(1);
      pen.setStyle(Qt::DashLine); // 红色虚线分隔
      line->setPen(pen);
      line->append(QPointF(xPos, yMin));
      line->append(QPointF(xPos, yMax));
      chart->addSeries(line);
      line->attachAxis(axisX);
      line->attachAxis(axisY);
      line->setProperty("ignoreForMax", true);
      if (!chart->legend()->markers(line).isEmpty())
        chart->legend()->markers(line).last()->setVisible(false);
      m_rangeSeries << line;
    };

    makeLine(peak->m_startPos);
    makeLine(peak->m_endPos);
    auto *label = new QGraphicsSimpleTextItem(EnumMappings::toText(peak->m_peakType), chart);
    label->setZValue(10);
    m_rangeLabels.append(qMakePair(peak->m_peakType, label));
  }

  refreshPeakLabels();
  cleanupLegend();
}

// —— 统一 Y 轴自适应 —— //
void RawDataChartView::recalcYAxis(bool keepPrevUpperBound) {
  if (!m_chartView || !m_chartView->chart() || !m_axisY)
    return;

  qreal maxY = 0.0;
  bool hasScatter = false;
  // 1) 优先：只看散点
  for (QAbstractSeries *s : m_chartView->chart()->series()) {
    if (!s || !s->isVisible())
      continue;
    if (auto *sc = qobject_cast<QScatterSeries *>(s)) {
      hasScatter = true;
      qreal m = 0.0;
      QVariant v = s->property("yMax"); // 若外部已维护
      if (v.isValid()) {
        m = v.toDouble();
      } else {
        const auto pts = sc->pointsVector(); // 数量一般较少，可接受拷贝
        for (const QPointF &p : pts)
          if (p.y() > m)
            m = p.y();
      }
      if (m > maxY)
        maxY = m;
    }
  }
  // 2) 没有散点 → 回落到折线，但忽略标注线（ignoreForMax=true）
  if (!hasScatter) {
    for (QAbstractSeries *s : m_chartView->chart()->series()) {
      if (!s || !s->isVisible())
        continue;
      if (s->property("ignoreForMax").toBool())
        continue;
      if (auto *xy = qobject_cast<QXYSeries *>(s)) {
        qreal m = 0.0;
        QVariant v = s->property("yMax");
        if (v.isValid()) {
          m = v.toDouble();
        } else {
          const auto pts = xy->pointsVector();
          for (const QPointF &p : pts)
            if (p.y() > m)
              m = p.y();
        }
        if (m > maxY)
          maxY = m;
      }
    }
  }

  qreal yMax = std::max<qreal>(1.0, maxY * 1.05);
  if (keepPrevUpperBound)
    yMax = std::max(yMax, m_axisY->max());
  m_axisY->setRange(0.0, yMax);
}

// —— 统一更新样式（主题 / 选中 / 算法） —— //
QColor RawDataChartView::waveColor(bool selected) const {
  // 原始数据：始终为蓝色，不同透明度+线宽区分是否选中
  QColor c = (m_themeMode == ThemeMode::VsDark) ? QColor("#3399ff")
                                                : QColor("#0057d8");
  c.setAlphaF(selected ? 1.0 : 0.6);
  return c;
}

QBrush RawDataChartView::fillBrush(bool selected) const {
  QColor base = (m_themeMode == ThemeMode::VsDark) ? QColor(255, 80, 80)
                                                   : QColor(220, 0, 0);
  base.setAlphaF(selected ? 0.40 : 0.25);

  Qt::BrushStyle style = Qt::SolidPattern;
  if (m_peakAlgor == 0) {
    // 0.峰值法：红色间隔斜线方式填充
    style = Qt::BDiagPattern;
  } else {
    // 1/2 面积法：纯红色填充
    style = Qt::SolidPattern;
  }

  return QBrush(base, style);
}

QPen RawDataChartView::borderPen(bool selected) const {
  QColor base = (m_themeMode == ThemeMode::VsDark) ? QColor(255, 80, 80)
                                                   : QColor(220, 0, 0);
  base.setAlphaF(selected ? 0.9 : 0.6);
  QPen pen(base);
  pen.setStyle(Qt::SolidLine);
  return pen;
}

void RawDataChartView::refreshSeriesStyles() {
  const ChartPalette palette = paletteForTheme(m_themeMode);

  for (int i = 0; i < m_seriesDatVect.size(); ++i) {
    SerialDat &dat = m_seriesDatVect[i];
    const bool selected = (i == m_currentRow);
    const bool waveVisible = dat.wave ? dat.wave->isVisible() : false;

    // 1. 原始蓝色波形样式（线宽+透明度区分选中）
    if (dat.wave) {
      QPen pen = dat.wave->pen();
      pen.setColor(waveColor(selected));
      pen.setWidth(selected ? 2 : 1);
      dat.wave->setPen(pen);
    }

    // 2. 峰值面积区域：根据开关决定哪些面积可见
    for (QAreaSeries *area : dat.fills) {
      if (!area)
        continue;

      // 基础前提：对应波形必须是可见的
      bool visible = waveVisible;

      // 开关打开时，只让“选中行”的面积可见
      if (m_showOnlySelectedArea) {
        visible = waveVisible && selected;
      }

      area->setVisible(visible);

      area->setBrush(fillBrush(selected));
      area->setPen(borderPen(selected));
    }

    // 3. 图例文字：选中行更亮一点
    if (dat.marker) {
      QBrush labelBrush = dat.marker->labelBrush();
      QColor labelColor = palette.legendText;
      labelColor.setAlphaF(selected ? 1.0 : 0.7);
      labelBrush.setColor(labelColor);
      dat.marker->setLabelBrush(labelBrush);
    }
  }
}

void RawDataChartView::cleanupLegend() {
  if (!m_chartView || !m_chartView->chart())
    return;
  QLegend *legend = m_chartView->chart()->legend();
  if (!legend)
    return;

  // 只保留我们自己管理的 marker，其它全部隐藏
  QList<QLegendMarker *> keep;
  keep.reserve(m_markerToRow.size());
  for (auto it = m_markerToRow.constBegin(); it != m_markerToRow.constEnd();
       ++it) {
    if (it.key())
      keep.append(it.key());
  }

  for (QLegendMarker *m : legend->markers()) {
    if (!m)
      continue;
    if (!keep.contains(m))
      m->setVisible(false);
  }
}

void RawDataChartView::setShowOnlySelectedArea(bool on) {
  if (m_showOnlySelectedArea == on)
    return;
  m_showOnlySelectedArea = on;
  // 按新策略重新刷新所有面积显隐/样式
  refreshSeriesStyles();
}

void RawDataChartView::rebuildPeakFills(SerialDat &dat) {
  QChart *chart = m_chartView ? m_chartView->chart() : nullptr;
  if (!chart)
    return;
  for (auto *area : dat.fills) {
    chart->removeSeries(area);
    delete area;
  }
  dat.fills.clear();
  for (const auto &peak : dat.analysis.peaks) {
    if (!peak.calculated)
      continue;
    const auto &calculation =
        dat.analysis.removeBaseline ? peak.corrected : peak.raw;
    const bool half = dat.analysis.algorithm == PeakAlgor::PCM_HalfArea;
    if (half && !calculation.hasHalfSegment)
      continue;
    const auto left = half ? calculation.segmentLeft : calculation.left;
    const auto right = half ? calculation.segmentRight : calculation.right;
    auto *upper = new QLineSeries(chart);
    auto *lower = new QLineSeries(chart);
    QVector<QPointF> upperPoints, lowerPoints;
    for (auto i = left; i <= right; ++i) {
      const double coordinateOffset = dat.analysis.removeBaseline && !calculation.usesRawFallback ? dat.analysis.appliedBaselines[i] : 0;
      const double lowerValue = coordinateOffset + (half ? calculation.halfThreshold : 0);
      const double value = calculation.samples[i-calculation.left] + coordinateOffset;
      upperPoints.append(QPointF(i, std::max(value, lowerValue)));
      lowerPoints.append(QPointF(i, lowerValue));
    }
    upper->replace(upperPoints);
    lower->replace(lowerPoints);
    auto *area = new QAreaSeries(upper, lower);
    area->setPen(borderPen(false));
    area->setBrush(fillBrush(false));
    area->setProperty("ignoreForMax", true);
    chart->addSeries(area);
    area->attachAxis(m_axisX);
    area->attachAxis(m_axisY);
    for (auto *marker : chart->legend()->markers(area))
      marker->setVisible(false);
    dat.fills.append(area);
  }
}

void RawDataChartView::refreshPeakLabels() {
  const auto area = m_chartView->chart()->plotArea();
  const qreal span = m_axisX->max() - m_axisX->min();
  for (const auto &entry : m_rangeLabels) {
    const auto peak = m_peakMap.value(entry.first);
    auto *label = entry.second;
    if (!peak || span <= 0 || area.isEmpty()) { label->hide(); continue; }
    const qreal center = (qreal(peak->m_startPos) + peak->m_endPos) / 2;
    if (center < m_axisX->min() || center > m_axisX->max()) { label->hide(); continue; }
    label->show();
    label->setBrush(paletteForTheme(m_themeMode).axisLabel);
    const qreal x = area.left() + (center - m_axisX->min()) / span * area.width();
    label->setPos(x - label->boundingRect().width() / 2, area.top() + 4);
  }
}

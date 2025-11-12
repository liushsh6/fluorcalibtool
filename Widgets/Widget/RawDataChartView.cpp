#include "RawDataChartView.h"

#include <QAbstractAxis>
#include <QChart>
#include <QColor>
#include <QHBoxLayout>
#include <QLegend>
#include <QLegendMarker>
#include <QLineSeries>
#include <QPen>
#include <QScatterSeries>
#include <QValueAxis>
#include <QXYSeries>
#include <QtCore/QtGlobal> // qQNaN
#include <algorithm>
#include <limits>

#include "Database/Po/PeakPo.h"
#include "MacrosLog.h"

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

  QHBoxLayout *layout = new QHBoxLayout(this);
  layout->setSpacing(0);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->addWidget(m_chartView);

  QChart *chart = new QChart();

  // —— 轴统一缓存为成员 —— //
  m_axisX = new QValueAxis();
  m_axisY = new QValueAxis();
  m_axisX->setTitleText("位置");
  m_axisY->setTitleText("信号强度");
  chart->addAxis(m_axisX, Qt::AlignBottom);
  chart->addAxis(m_axisY, Qt::AlignLeft);

  m_axisX->setRange(0, 600);
  m_axisY->setRange(0, 65535);
  m_axisX->setTickCount(9);
  m_axisY->setTickCount(9);

  m_chartView->setChart(chart);
  applyChartPalette();
}

void RawDataChartView::applyTheme(ThemeMode theme) {
  m_themeMode = theme;
  applyChartPalette();
}

void RawDataChartView::setPeakVect(PeakPtrVect peakVect) {
  m_peakMap = {{PeakType::PT_X1, nullptr},
               {PeakType::PT_X2, nullptr},
               {PeakType::PT_X3, nullptr},
               {PeakType::PT_X4, nullptr}};
  for (auto peak : peakVect) {
    m_peakMap[peak->m_peakType] = peak;
  }
  drawPeakRanges();
}

void RawDataChartView::appendRawData(const std::vector<uint16_t> &rawSignal,
                                     const std::vector<uint16_t> &peakPos) {
  if (peakPos.empty() || rawSignal.empty())
    return;

  QChart *chart = m_chartView->chart();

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
  QVector<QPointF> pts;
  pts.reserve(static_cast<int>(rawSignal.size()));
  qreal rawMax = 0.0;
  for (int i = 0; i < static_cast<int>(rawSignal.size()); ++i) {
    const qreal y = rawSignal[static_cast<size_t>(i)];
    if (y > rawMax)
      rawMax = y;
    pts.append(QPointF(i, y));
  }
  series->replace(pts);
  // 如数据量很大可打开 OpenGL（可按需开启）
  // series->setUseOpenGL(true);

  chart->addSeries(series);
  series->attachAxis(m_axisX);
  series->attachAxis(m_axisY);
  series->setProperty("yMax", rawMax);

  QList<QAbstractSeries *> attached;
  attached << series;

  // —— 峰值竖线：合并为一条 series，用 NaN 断开 —— //
  auto *peakStems = new QLineSeries(chart);
  QVector<QPointF> stems;
  stems.reserve(static_cast<int>(peakPos.size()) * 3);
  qreal peaksMax = 0.0;

  for (int i = 0; i < static_cast<int>(peakPos.size()); ++i) {
    const int x = static_cast<int>(peakPos[static_cast<size_t>(i)]);
    if (x < 0 || x >= static_cast<int>(rawSignal.size()))
      continue;
    const qreal y = rawSignal[static_cast<size_t>(x)];
    if (y > peaksMax)
      peaksMax = y;
    stems.append(QPointF(x, 0.0));
    stems.append(QPointF(x, y));
    stems.append(QPointF(qQNaN(), qQNaN())); // 断开，不与下一根连线
  }

  peakStems->replace(stems);
  QPen pen(QColor("#00cc00"));
  pen.setStyle(Qt::SolidLine);
  pen.setWidth(1);
  peakStems->setPen(pen);

  chart->addSeries(peakStems);
  peakStems->attachAxis(m_axisX);
  peakStems->attachAxis(m_axisY);

  // 竖线只是标注，不参与 Y 轴最大值计算
  peakStems->setProperty("ignoreForMax", true);

  // 隐藏峰线图例项，只保留主曲线对应的图例 Marker
  if (!chart->legend()->markers(peakStems).isEmpty())
    chart->legend()->markers(peakStems).back()->setVisible(false);

  attached << peakStems;

  // —— 图例分组（保持你的交互逻辑） —— //
  const auto marker = chart->legend()->markers(series).back();
  m_seriesGroup[marker] = attached;
  m_seriesDatVect.append({attached});
  connect(marker, &QLegendMarker::clicked, this,
          &RawDataChartView::handleMarkerClicked);

  QString showText = QString::number(m_seriesGroup.size());
  marker->setLabel(showText);

  const ChartPalette palette = paletteForTheme(m_themeMode);
  {
    QBrush labelBrush = marker->labelBrush();
    QColor labelColor = palette.legendText;
    labelColor.setAlphaF(labelBrush.color().alphaF());
    labelBrush.setColor(labelColor);
    marker->setLabelBrush(labelBrush);
  }

  // 若之前没有数据系列 -> 允许收缩；已有旧数据 -> 保持不缩小上限
  recalcYAxis(/*keepPrevUpperBound=*/hadDataForMax);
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
  for (auto sData : m_seriesDatVect) {
    for (auto series : sData.m_allSeries) {
      m_chartView->chart()->removeSeries(series);
      delete series;
    }
  }
  m_seriesDatVect.clear();
  m_seriesGroup.clear();
  // 重算轴，避免残留范围
  recalcYAxis(/*keepPrevUpperBound=*/false);
}

void RawDataChartView::removeOneRawData(int row) {
  if (row < m_seriesDatVect.size()) {
    QChart *chart = m_chartView->chart();
    auto seriesList = m_seriesDatVect[row].m_allSeries;
    for (auto series : seriesList) {
      chart->removeSeries(series);
      delete series; // 确保释放内存
    }
    m_seriesDatVect.erase(m_seriesDatVect.begin() + row);
    recalcYAxis(/*keepPrevUpperBound=*/false);
  }
}

void RawDataChartView::handleMarkerClicked() {
  auto *marker = qobject_cast<QLegendMarker *>(sender());
  if (!marker)
    return;

  const QList<QAbstractSeries *> group = m_seriesGroup.value(marker);
  const bool willBeVisible = !marker->series()->isVisible();
  auto chart = m_chartView->chart();

  if (!group.isEmpty()) {
    for (auto *s : group) {
      s->setVisible(willBeVisible);
      if (!chart->legend()->markers(s).isEmpty())
        chart->legend()->markers(s).back()->setVisible(false);
    }
  } else {
    marker->series()->setVisible(willBeVisible);
  }

  marker->setVisible(true);

  // 半透明效果保持
  qreal alpha = willBeVisible ? 1.0 : 0.5;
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

  // 显隐变化后重新适配 Y 轴（这里允许缩小）
  recalcYAxis(/*keepPrevUpperBound=*/false);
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

  if (!axisX || !axisY)
    return;

  const qreal yMin = 0.0;
  const qreal yMax = 65535.0;

  for (const auto &pair : qAsConst(m_peakMap)) {
    const PeakPtr &peak = pair;
    if (!peak)
      continue;

    // startPos 一根
    {
      auto *line = new QLineSeries();
      QPen pen(QColor("#cc0000"));
      pen.setWidth(1);
      pen.setStyle(Qt::DashLine);
      line->setPen(pen);
      line->append(QPointF(peak->m_startPos, yMin));
      line->append(QPointF(peak->m_startPos, yMax));
      chart->addSeries(line);
      line->attachAxis(axisX);
      line->attachAxis(axisY);
      // 分隔线只用于显示，不参与最大值计算
      line->setProperty("ignoreForMax", true);
      if (!chart->legend()->markers(line).isEmpty())
        chart->legend()->markers(line).last()->setVisible(false);
      m_rangeSeries << line;
    }
    // endPos 一根
    {
      auto *line = new QLineSeries();
      QPen pen(QColor("#cc0000"));
      pen.setWidth(1);
      pen.setStyle(Qt::DashLine);
      line->setPen(pen);
      line->append(QPointF(peak->m_endPos, yMin));
      line->append(QPointF(peak->m_endPos, yMax));
      chart->addSeries(line);
      line->attachAxis(axisX);
      line->attachAxis(axisY);
      line->setProperty("ignoreForMax", true);
      if (!chart->legend()->markers(line).isEmpty())
        chart->legend()->markers(line).last()->setVisible(false);
      m_rangeSeries << line;
    }
  }
}

// —— 新增：统一 Y 轴自适应 —— //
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

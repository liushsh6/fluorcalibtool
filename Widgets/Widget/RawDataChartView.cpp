#include "RawDataChartView.h"

#include <QAbstractAxis>
#include <QChart>
#include <QColor>
#include <QHBoxLayout>
#include <QLegend>
#include <QLegendMarker>
#include <QLineSeries>
#include <QPen>
#include <QValueAxis>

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
  // chart->setTitle(tr("原始数据"));

  auto axisX = new QValueAxis();
  auto axisY = new QValueAxis();
  axisX->setTitleText("位置");
  axisY->setTitleText("信号强度");
  chart->addAxis(axisX, Qt::AlignBottom);
  chart->addAxis(axisY, Qt::AlignLeft);

  axisX->setRange(0, 600);
  axisY->setRange(0, 65535);
  axisX->setTickCount(9);
  axisY->setTickCount(9);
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
                                     const std::vector<uint16_t> &peakPos,
                                     int maxVal) {
  if (peakPos.size() == 0)
    return;

  auto chart = m_chartView->chart();
  auto axisX = qobject_cast<QValueAxis *>(chart->axes(Qt::Horizontal).first());
  auto axisY = qobject_cast<QValueAxis *>(chart->axes(Qt::Vertical).first());
  // chart->removeAllSeries();

  QList<QAbstractSeries *> attached;
  QLineSeries *series = new QLineSeries(chart);
  for (int i = 0; i < rawSignal.size(); i++) {
    series->append(i, rawSignal[i]);
  }

  if (axisY->max() == 65535 || (maxVal * 1.05) > axisY->max()) {
    axisY->setRange(0, maxVal * 1.05);
  }

  chart->addSeries(series);
  series->attachAxis(axisX);
  series->attachAxis(axisY);

  attached << series;

  int i = 0;
  for (const auto &peak : m_peakMap) {
    if (i >= peakPos.size())
      break;

    QLineSeries *peakLine = new QLineSeries(chart);
    peakLine->append(peakPos[i], 0);                     // 底部
    peakLine->append(peakPos[i], rawSignal[peakPos[i]]); // 顶部
    i++;

    QPen pen(QColor("#00cc00"));
    pen.setStyle(Qt::SolidLine);
    pen.setWidth(1);
    peakLine->setPen(pen);

    chart->addSeries(peakLine);
    peakLine->attachAxis(axisX);
    peakLine->attachAxis(axisY);

    chart->legend()->markers(peakLine).back()->setVisible(false);
    attached << peakLine;
  }

  const auto marker = chart->legend()->markers(series).back();
  m_seriesGroup[marker] = attached;
  m_seriesDatVect.append({attached});
  connect(marker, &QLegendMarker::clicked, this,
          &RawDataChartView::handleMarkerClicked);

  QString showText = QString("%1").arg(m_seriesGroup.size());
  marker->setLabel(showText);

  const ChartPalette palette = paletteForTheme(m_themeMode);
  QBrush labelBrush = marker->labelBrush();
  QColor labelColor = palette.legendText;
  labelColor.setAlphaF(labelBrush.color().alphaF());
  labelBrush.setColor(labelColor);
  marker->setLabelBrush(labelBrush);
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
      chart->legend()->markers(s).back()->setVisible(false);
    }
  } else {
    marker->series()->setVisible(willBeVisible);
  }

  marker->setVisible(true);

  // 2. 根据新状态把图例调半透明
  qreal alpha = willBeVisible ? 1.0 : 0.5;

  auto setAlpha = [alpha](auto &&obj) {
    QColor c = obj.color();
    c.setAlphaF(alpha);
    obj.setColor(c);
  };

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

void RawDataChartView::drawPeakRanges() {
  auto chart = m_chartView->chart();
  auto axisX = chart->axes(Qt::Horizontal).first();
  auto axisY = chart->axes(Qt::Vertical).first();

  for (auto s : std::as_const(m_rangeSeries)) {
    m_chartView->chart()->removeSeries(s);
    delete s;
  }
  m_rangeSeries.clear();

  if (!axisX || !axisY)
    return;

  const qreal yMin = 0;
  const qreal yMax = 65535;

  QPen pen(QColor("#cc0000"));
  pen.setWidth(1);
  pen.setStyle(Qt::DashLine);

  // 2) 为每个 peak 画起止垂直线
  for (const auto &pair : std::as_const(m_peakMap)) {
    const PeakPtr &peak = pair;
    if (!peak)
      continue;

    // 起点
    auto *left = new QLineSeries();
    left->append(peak->m_startPos, yMin);
    left->append(peak->m_startPos, yMax);
    left->setPen(pen);
    m_chartView->chart()->addSeries(left);
    left->attachAxis(axisX);
    left->attachAxis(axisY);
    m_rangeSeries << left;

    // 终点
    auto *right = new QLineSeries();
    right->append(peak->m_endPos, yMin);
    right->append(peak->m_endPos, yMax);
    right->setPen(pen);
    m_chartView->chart()->addSeries(right);
    right->attachAxis(axisX);
    right->attachAxis(axisY);
    m_rangeSeries << right;

    chart->legend()->markers(left).back()->setVisible(false);
    chart->legend()->markers(right).back()->setVisible(false);
  }
}

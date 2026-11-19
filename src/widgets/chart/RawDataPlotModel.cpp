#include "RawDataPlotModel.h"
#include <algorithm>
#include <cmath>

namespace {
Qt::BrushStyle patternFor(PeakAlgor algorithm) {
  // Original executable 0x45f17e..0x45f1cb and its three branch targets.
  switch (algorithm) {
  case PeakAlgor::PCM_FluorAverage:
  case PeakAlgor::PCM_MaxAverage:
  case PeakAlgor::PCM_HighestPeakAverage:
    return Qt::BDiagPattern;
  case PeakAlgor::PCM_FluorSum:
  case PeakAlgor::PCM_MaxSum:
  case PeakAlgor::PCM_HighestPeakSum:
    return Qt::DiagCrossPattern;
  case PeakAlgor::PCM_FluorArea:
    return Qt::SolidPattern;
  default:
    return Qt::CrossPattern;
  }
}
bool usesLineBaseline(PeakAlgor algorithm) {
  // Bitmask 0x164c at 0x45f320: these methods display the original k/b.
  switch (algorithm) {
  case PeakAlgor::PCM_FluorArea:
  case PeakAlgor::PCM_GoldAverage:
  case PeakAlgor::PCM_MaxArea:
  case PeakAlgor::PCM_HighestPeakArea:
  case PeakAlgor::PCM_RegularArea:
  case PeakAlgor::PCM_ReferenceRegularArea:
    return true;
  default:
    return false;
  }
}
} // namespace

RawDataPlot buildRawDataPlot(const SignalAnalysis &analysis) {
  RawDataPlot result;
  result.waveform.reserve(int(analysis.raw.size()));
  for (std::size_t i = 0; i < analysis.raw.size(); ++i) {
    const auto value = analysis.raw[i];
    result.waveform.append(QPointF(qreal(i), value));
    result.maximum = std::max(result.maximum, uint32_t(value));
  }
  if (!analysis.complete ||
      !validPeakAlgorithm(static_cast<uint32_t>(analysis.algorithm)))
    return result;

  for (const auto &peak : analysis.peaks) {
    const auto &geometry = peak.geometry;
    const std::size_t left = geometry.from, right = geometry.to;
    if (!peak.calculated || left > right || right >= analysis.raw.size())
      continue;
    const double slope =
        usesLineBaseline(analysis.algorithm) ? geometry.slope : 0;
    const double intercept =
        usesLineBaseline(analysis.algorithm) ? geometry.intercept : 0;
    if (!std::isfinite(slope) || !std::isfinite(intercept))
      continue;

    PeakPlot plot;
    plot.type = peak.config.type;
    plot.pattern = patternFor(analysis.algorithm);
    plot.waveform.reserve(int(right - left + 1));
    for (std::size_t i = left; i <= right; ++i)
      plot.waveform.append(QPointF(qreal(i), analysis.raw[i]));
    const QPointF first(qreal(left), analysis.raw[left]);
    const QPointF last(qreal(right), analysis.raw[right]);
    plot.baseline = {first, QPointF(qreal(left), slope * left + intercept),
                     QPointF(qreal(right), slope * right + intercept), last};
    plot.hasEndpointMarkers = analysis.algorithm == PeakAlgor::PCM_FluorArea;
    plot.leftMarkerCenter = first;
    // The original right marker deliberately uses raw[L] too (0x45f93b).
    plot.rightMarkerCenter = QPointF(qreal(right), first.y());
    result.peaks.append(std::move(plot));
  }
  return result;
}

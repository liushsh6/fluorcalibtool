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
struct PlotSample {
  QPointF raw;
  double contribution;
};

QPainterPath fillArea(const QVector<PlotSample> &samples, double slope,
                      double intercept, bool negative) {
  QPainterPath area;
  const auto onBaseline = [=](qreal x) {
    return QPointF(x, slope * x + intercept);
  };
  const auto included = [=](const PlotSample &sample) {
    return negative ? sample.contribution < 0 : sample.contribution > 0;
  };
  const auto adjacent = [](const PlotSample &a, const PlotSample &b) {
    return b.raw.x() - a.raw.x() == 1;
  };
  const auto crossing = [&](const PlotSample &a, const PlotSample &b) {
    const double fraction = a.contribution / (a.contribution - b.contribution);
    return onBaseline(a.raw.x() + fraction * (b.raw.x() - a.raw.x()));
  };

  for (int i = 0; i < samples.size();) {
    if (!included(samples[i])) {
      ++i;
      continue;
    }
    const int first = i++;
    while (i < samples.size() && adjacent(samples[i - 1], samples[i]) &&
           included(samples[i]))
      ++i;
    const int last = i - 1;
    const QPointF start =
        first > 0 && adjacent(samples[first - 1], samples[first])
            ? crossing(samples[first - 1], samples[first])
            : samples[first].raw;
    const QPointF end =
        i < samples.size() && adjacent(samples[last], samples[i])
            ? crossing(samples[last], samples[i])
            : samples[last].raw;
    area.moveTo(start);
    for (int index = first; index <= last; ++index)
      area.lineTo(samples[index].raw);
    area.lineTo(end);
    area.lineTo(onBaseline(end.x()));
    area.lineTo(onBaseline(start.x()));
    area.closeSubpath();
  }
  return area;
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
    const auto &trace = peak.trace;
    if (!peak.calculated || !std::isfinite(peak.result) ||
        trace.sampleIndices.empty() ||
        trace.sampleIndices.size() != trace.samples.size() ||
        !std::isfinite(trace.divisor) || trace.divisor == 0)
      continue;
    const double slope = peak.hasBaseline ? peak.baselineSlope : 0;
    const double intercept = peak.hasBaseline ? peak.baselineIntercept : 0;
    if (!std::isfinite(slope) || !std::isfinite(intercept))
      continue;
    QVector<PlotSample> samples;
    samples.reserve(int(trace.samples.size()));
    for (std::size_t i = 0; i < trace.samples.size(); ++i) {
      const auto index = trace.sampleIndices[i];
      if (index >= analysis.raw.size() || !std::isfinite(trace.samples[i]))
        break;
      samples.append(
          {QPointF(qreal(index), analysis.raw[index]), trace.samples[i]});
    }
    if (samples.size() != int(trace.samples.size()))
      continue;
    std::sort(samples.begin(), samples.end(),
              [](const PlotSample &a, const PlotSample &b) {
                return a.raw.x() < b.raw.x();
              });
    samples.erase(std::unique(samples.begin(), samples.end(),
                              [](const PlotSample &a, const PlotSample &b) {
                                return a.raw.x() == b.raw.x();
                              }),
                  samples.end());

    PeakPlot plot;
    plot.type = peak.config.type;
    plot.pattern = patternFor(analysis.algorithm);
    plot.sampleCount = int(trace.samples.size());
    plot.divisor = trace.divisor;
    plot.result = peak.result;
    plot.hasBaseline = peak.hasBaseline;
    plot.waveform.reserve(samples.size());
    for (const auto &sample : samples)
      plot.waveform.append(sample.raw);
    const qreal left = plot.waveform.first().x();
    const qreal right = plot.waveform.last().x();
    plot.baseline = QLineF(left, slope * left + intercept, right,
                           slope * right + intercept);
    plot.positiveArea = fillArea(samples, slope, intercept, false);
    if (analysis.algorithm == PeakAlgor::PCM_HighestSumMinusBaseline)
      plot.negativeArea = fillArea(samples, slope, intercept, true);
    if (analysis.algorithm == PeakAlgor::PCM_FluorArea &&
        !plot.positiveArea.isEmpty()) {
      const auto positive = [](const PlotSample &sample) {
        return sample.contribution > 0;
      };
      plot.hasEndpointMarkers = true;
      plot.leftMarkerCenter =
          std::find_if(samples.cbegin(), samples.cend(), positive)->raw;
      const auto last =
          std::find_if(samples.crbegin(), samples.crend(), positive);
      // The original right marker uses the left marker's raw height.
      plot.rightMarkerCenter =
          QPointF(last->raw.x(), plot.leftMarkerCenter.y());
    }
    result.peaks.append(std::move(plot));
  }
  return result;
}

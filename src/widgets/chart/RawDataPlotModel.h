#pragma once

#include "database/calibfit/fluor/SignalAnalyzer.h"
#include <QLineF>
#include <QPainterPath>
#include <QPointF>
#include <QVector>
#include <Qt>

struct PeakPlot {
  PeakType type;
  QVector<QPointF> waveform;
  QPainterPath positiveArea, negativeArea;
  QLineF baseline;
  Qt::BrushStyle pattern = Qt::NoBrush;
  int sampleCount = 0;
  double divisor = 1, result = 0;
  bool hasBaseline = false;
  bool hasEndpointMarkers = false;
  QPointF leftMarkerCenter, rightMarkerCenter;
};

struct RawDataPlot {
  QVector<QPointF> waveform;
  QVector<PeakPlot> peaks;
  uint32_t maximum = 0;
};

RawDataPlot buildRawDataPlot(const SignalAnalysis &analysis);

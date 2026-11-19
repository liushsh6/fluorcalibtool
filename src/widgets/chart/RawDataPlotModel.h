#pragma once

#include "database/calibfit/fluor/SignalAnalyzer.h"
#include <QPointF>
#include <QVector>
#include <Qt>

// Absolute ADC-space channels recovered from LABExTool0.exe 0x45eaf0.
// Calculation contributions remain in PeakAnalysis::trace for diagnostics;
// they never define a display curve or its fill boundaries.
struct PeakPlot {
  PeakType type;
  QVector<QPointF> waveform;
  QVector<QPointF> baseline;
  Qt::BrushStyle pattern = Qt::NoBrush;
  bool hasEndpointMarkers = false;
  QPointF leftMarkerCenter, rightMarkerCenter;
};

struct RawDataPlot {
  QVector<QPointF> waveform;
  QVector<PeakPlot> peaks;
  uint32_t maximum = 0;
};

RawDataPlot buildRawDataPlot(const SignalAnalysis &analysis);

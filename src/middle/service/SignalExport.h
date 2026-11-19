#pragma once

#include "database/calibfit/fluor/SignalAnalyzer.h"
#include <QStringList>
#include <QTextStream>
#include <QVector>
#include <functional>

namespace SignalExport {
struct Statistics {
  double mean = kInvalidSignalResult;
  double standardDeviation = kInvalidSignalResult;
  double cv = kInvalidSignalResult;
};
using Rows = QVector<QVector<double>>;
Statistics statistics(const std::vector<double> &values);
QString number(double value);
void row(QTextStream &stream, const QStringList &cells);
void signalTable(QTextStream &stream, const QString &title,
                 const QVector<SignalAnalysis> &records);
void peakTraceTable(QTextStream &stream, const QVector<SignalAnalysis> &records);
void algorithmTable(QTextStream &stream, const QVector<SignalAnalysis> &records);
void results(QTextStream &stream, const QString &title,
             const QStringList &labels, const Rows &values);
void statisticsTable(QTextStream &stream, const QStringList &labels,
                     const Rows &values, int columnOffset = 0);
bool save(const QString &path, const std::function<void(QTextStream &)> &write,
          QString *error = nullptr);
} // namespace SignalExport

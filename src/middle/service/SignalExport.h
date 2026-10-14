#pragma once
#include "database/calibfit/fluor/SignalAnalyzer.h"
#include <QByteArray>
#include <QIODevice>
#include <QMap>
#include <QString>
#include <QVector>

namespace SignalExport {
struct Statistics {
  std::size_t valid = 0, invalid = 0;
  double mean = kInvalidSignalResult, squaredDeviations = kInvalidSignalResult;
  double standardDeviation = kInvalidSignalResult, cv = kInvalidSignalResult;
};
struct Formula {
  QString name;
  FormulaCalculation calculation;
};
struct Record {
  QString id, group;
  QMap<QString, QString> metadata;
  QByteArray inputBytes;
  SignalAnalysis signal;
  QVector<Formula> formulas;
};
Statistics statistics(const std::vector<double> &values);
QString number(double value);
bool write(QIODevice &summary, QIODevice &process,
           const QVector<Record> &records, QString *error = nullptr);
bool save(const QString &summaryPath, const QVector<Record> &records,
          QString *error = nullptr);
} // namespace SignalExport

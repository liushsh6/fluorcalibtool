#include "SignalExport.h"
#include "database/show/EnumMappings.h"

#include <QCoreApplication>
#include <QSaveFile>
#include <algorithm>
#include <cmath>

namespace SignalExport {
Statistics statistics(const std::vector<double> &values) {
  Statistics result;
  std::size_t count = 0;
  double mean = 0, m2 = 0;
  for (double value : values) {
    if (!std::isfinite(value))
      continue;
    const double delta = value - mean;
    mean += delta / double(++count);
    m2 += delta * (value - mean);
  }
  if (count)
    result.mean = mean;
  if (count > 1) {
    result.standardDeviation = std::sqrt(std::max(0.0, m2) / double(count - 1));
    if (mean != 0.0)
      result.cv = result.standardDeviation / std::abs(mean);
  }
  return result;
}

QString number(double value) {
  return std::isfinite(value) ? QString::number(value, 'g', 17)
                              : QStringLiteral("N/A");
}

namespace {
QString decimal(double value) {
  return std::isfinite(value) ? QString::number(value, 'f', 5)
                              : QStringLiteral("N/A");
}
} // namespace

void row(QTextStream &stream, const QStringList &cells) {
  for (int i = 0; i < cells.size(); ++i) {
    QString cell = cells[i];
    cell.replace('"', "\"\"");
    if (i)
      stream << ',';
    stream << '"' << cell << '"';
  }
  stream << '\n';
}

void signalTable(QTextStream &stream, const QString &title,
                 const QVector<SignalAnalysis> &records) {
  row(stream, {title});
  int points = 0;
  for (const auto &record : records)
    points = std::max(points, int(record.raw.size()));
  QStringList header{QCoreApplication::translate("SignalExport", "测次\\点位")};
  for (int i = 0; i < points; ++i)
    header << QString::number(i);
  row(stream, header);
  for (int i = 0; i < records.size(); ++i) {
    QStringList cells{QString::number(i + 1)};
    const auto &record=records[i];
    for (int point = 0; point < points; ++point)
      cells << (point < int(record.raw.size())
                    ? QString::number(record.raw[size_t(point)])
                    : QString());
    row(stream, cells);
  }
  row(stream, {});
}

void peakTraceTable(QTextStream &stream, const QVector<SignalAnalysis> &records) {
  const auto hasTrace = [](const SignalAnalysis &record) {
    return std::any_of(record.peaks.cbegin(), record.peaks.cend(),
                       [](const PeakAnalysis &peak) {
                         return peak.calculated && !peak.trace.samples.empty();
                       });
  };
  if (std::none_of(records.cbegin(), records.cend(), hasTrace))
    return;

  row(stream, {QCoreApplication::translate("SignalExport", "各峰计算轨迹")});
  row(stream, {QCoreApplication::translate("SignalExport", "测次"),
               QCoreApplication::translate("SignalExport", "算法编号"),
               QCoreApplication::translate("SignalExport", "峰"),
               QCoreApplication::translate("SignalExport", "计算顺序"),
               QCoreApplication::translate("SignalExport", "采样位置"),
               QCoreApplication::translate("SignalExport", "计算采样值")});
  for (int recordIndex = 0; recordIndex < records.size(); ++recordIndex) {
    const auto &record = records[recordIndex];
    const auto method = QString::number(uint32_t(record.algorithm));
    for (const auto &peak : record.peaks) {
      if (!peak.calculated)
        continue;
      const auto type = EnumMappings::toText(peak.config.type);
      for (std::size_t i = 0; i < peak.trace.samples.size() && i < peak.trace.sampleIndices.size(); ++i)
        row(stream, {QString::number(recordIndex + 1), method, type,
                     QString::number(qulonglong(i + 1)),
                     QString::number(qulonglong(peak.trace.sampleIndices[i])),
                     number(peak.trace.samples[i])});
    }
  }
  row(stream, {});
}

void results(QTextStream &stream, const QString &title,
             const QStringList &labels, const Rows &values) {
  row(stream, {title});
  row(stream, QStringList{QCoreApplication::translate("SignalExport", "测次")} + labels);
  for (int i = 0; i < values.size(); ++i) {
    QStringList cells{QString::number(i + 1)};
    for (double value : values[i])
      cells << number(value);
    row(stream, cells);
  }
  row(stream, {});
}

void algorithmTable(QTextStream &stream,const QVector<SignalAnalysis> &records) {
  row(stream,{QCoreApplication::translate("SignalExport", "算法信息")});
  row(stream, {QCoreApplication::translate("SignalExport", "测次"),
               QCoreApplication::translate("SignalExport", "算法编号"),
               QCoreApplication::translate("SignalExport", "峰值算法"),
               QCoreApplication::translate("SignalExport", "状态")});
  for (int i=0;i<records.size();++i) {
    const auto &record=records[i];
    row(stream,{QString::number(i+1),QString::number(uint32_t(record.algorithm)),
                EnumMappings::toText(record.algorithm),
                record.complete ? QStringLiteral("ok") : QString::fromStdString(record.error)});
  }
  row(stream,{});
}

void statisticsTable(QTextStream &stream, const QStringList &labels,
                     const Rows &values, int columnOffset) {
  row(stream, {QCoreApplication::translate("SignalExport", "统计结果")});
  row(stream, {QCoreApplication::translate("SignalExport", "项目"),
               QCoreApplication::translate("SignalExport", "平均值"),
               QCoreApplication::translate("SignalExport", "标准差"),
               QCoreApplication::translate("SignalExport", "变异系数")});
  for (int column = 0; column < labels.size(); ++column) {
    std::vector<double> samples;
    for (const auto &valuesRow : values)
      samples.push_back(
          valuesRow.value(column + columnOffset, kInvalidSignalResult));
    const auto stats = statistics(samples);
    row(stream, {labels[column], decimal(stats.mean),
                 decimal(stats.standardDeviation), decimal(stats.cv)});
  }
  row(stream, {});
}

bool save(const QString &path, const std::function<void(QTextStream &)> &write,
          QString *error) {
  QSaveFile file(path);
  if (!file.open(QIODevice::WriteOnly)) {
    if (error)
      *error = file.errorString();
    return false;
  }
  QTextStream stream(&file);
  stream.setCodec("UTF-8");
  stream.setGenerateByteOrderMark(true);
  write(stream);
  stream.flush();
  if (stream.status() != QTextStream::Ok) {
    if (error)
      *error = QCoreApplication::translate("SignalExport", "写入 CSV 失败");
    return false;
  }
  if (!file.commit()) {
    if (error)
      *error = file.errorString();
    return false;
  }
  return true;
}
} // namespace SignalExport

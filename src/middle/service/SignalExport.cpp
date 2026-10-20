#include "SignalExport.h"
#include <QCoreApplication>
#include <QFileInfo>
#include <QSaveFile>
#include <QSet>
#include <QTextStream>
#include <cmath>

namespace SignalExport {
Statistics statistics(const std::vector<double> &values) {
  Statistics s;
  double mean = 0, m2 = 0;
  for (const auto value : values) {
    if (!std::isfinite(value)) {
      ++s.invalid;
      continue;
    }
    ++s.valid;
    const double delta = value - mean;
    mean += delta / double(s.valid);
    m2 += delta * (value - mean);
  }
  if (s.valid) {
    s.mean = mean;
    s.squaredDeviations = std::max(0.0, m2);
  }
  if (s.valid > 1) {
    s.standardDeviation = std::sqrt(s.squaredDeviations / double(s.valid - 1));
    if (mean != 0.0)
      s.cv = s.standardDeviation / std::abs(mean);
  }
  return s;
}
QString number(double value) {
  return std::isfinite(value) ? QString::number(value, 'g', 17)
                              : QStringLiteral("N/A");
}
namespace {
QString peakName(PeakType type) {
  const auto i = static_cast<unsigned>(type);
  return i == 0  ? QStringLiteral("C")
         : i < kMaxPeaks ? QStringLiteral("T%1").arg(i)
                 : QStringLiteral("invalid");
}
QString algorithmName(PeakAlgor algorithm) {
  switch (algorithm) {
  case PeakAlgor::PCM_Peak:
    return QStringLiteral("峰值平均");
  case PeakAlgor::PCM_Area:
    return QStringLiteral("采样值求和");
  case PeakAlgor::PCM_HalfArea:
    return QStringLiteral("半高线以上离散面积");
  default:
    return QStringLiteral("invalid");
  }
}
using Fields = QMap<QString, QString>;
void row(QTextStream &stream, const QStringList &header, const Fields &fields) {
  for (int i = 0; i < header.size(); ++i) {
    QString cell = fields.value(header[i]);
    cell.replace('"', "\"\"");
    stream << '"' << cell << '"' << (i + 1 == header.size() ? '\n' : ',');
  }
}
void headerRow(QTextStream &stream, const QStringList &header) {
  Fields fields;
  for (const auto &name : header)
    fields.insert(name, name);
  row(stream, header, fields);
}
struct Group {
  QString group, name, mode, calculationId;
  std::vector<double> values;
  QStringList ids;
  QSet<int> present;
};
} // namespace

bool write(QIODevice &summary, QIODevice &process,
           const QVector<Record> &records, QString *error) {
  if (!summary.isWritable() || !process.isWritable()) {
    if (error)
      *error = QStringLiteral("输出设备不可写入");
    return false;
  }
  const QStringList sh = {
      "类型",       "测次ID",     "分组",         "名称",        "计算ID",
      "模式",       "算法",       "去本底开关",   "状态",        "错误原因",
      "值",         "输入点数",   "配置起点",     "配置终点",    "实际起点",
      "实际终点",   "配置取值数", "实际奇数宽度", "计算起点",    "计算终点",
      "计算点数",   "峰位",       "原始峰高",     "本底",        "使用本底",
      "去本底峰高", "求和",       "分子",         "分母",        "半高基线",
      "半高阈值",   "半高起点",   "半高终点",     "结果",        "P1峰",
      "P2峰",       "P3峰",       "P1值",         "P2值",        "P3值",
      "第二除数",   "中间商",     "有效数量",     "无效数量",    "平方偏差和",
      "标准差",     "CV比例",     "测次列表",     "原始缓冲回退"};
  const QStringList ph = {
      "测次ID",   "分组",        "峰",           "环节",           "模式",
      "点位",     "原始值",      "本底",         "使用本底",       "有符号差",
      "归零后值", "排序名次",    "本底候选",     "中位数参与",     "参与取值",
      "半高区间", "半高阈值",    "逐点贡献",     "计算ID",         "统计均值",
      "平方偏差", "缓冲来源峰",  "区间外缓存零", "在自身搜索区间", "状态",
      "错误原因", "原始缓冲回退"};
  QTextStream out(&summary), detail(&process);
  out.setCodec("UTF-8");
  detail.setCodec("UTF-8");
  out.setGenerateByteOrderMark(true);
  detail.setGenerateByteOrderMark(true);
  headerRow(out, sh);
  headerRow(detail, ph);
  QMap<QString, Group> groups;
  int recordIndex = 0;
  auto collect = [&](const Record &r, const QString &kind, const QString &name,
                     const QString &mode, const QString &calculationId,
                     double value) {
    // 长度前缀避免用户配置名称中的分隔符造成分组碰撞。
    QString key;
    for (const auto &part : {r.group, kind, calculationId, mode})
      key += QString::number(part.size()) + ":" + part;
    auto &g = groups[key];
    if (g.present.contains(recordIndex))
      return;
    g.group = r.group;
    g.name = kind + ":" + name;
    g.mode = mode;
    g.calculationId = calculationId;
    g.present.insert(recordIndex);
    g.values.push_back(value);
    g.ids << r.id;
  };
  for (const auto &r : records) {
    Fields base = {{"测次ID", r.id},
                   {"分组", r.group},
                   {"算法", algorithmName(r.signal.algorithm)},
                   {"去本底开关", r.signal.removeBaseline ? "1" : "0"},
                   {"输入点数", QString::number(r.signal.raw.size())},
                   {"状态", r.signal.complete ? "有效" : "失败"},
                   {"错误原因", QString::fromStdString(r.signal.error)}};
    auto metadata = r.metadata;
    metadata.insert("导出格式版本", "2");
    metadata.insert("算法版本", "original-81ce5a9-traced");
    metadata.insert("应用版本", QCoreApplication::applicationVersion());
    metadata.insert("计算来源", "按导出时配置重算");
    metadata.insert("点位索引起点", "0");
    metadata.insert(
        "本底规则",
        "原算法：n<=20取整体中位数；n>20取5%~25%候选带中位数，整数向下取整");
    metadata.insert("采样字节序", "big-endian");
    if (!r.inputBytes.isEmpty())
      metadata.insert("输入字节hex", QString::fromLatin1(r.inputBytes.toHex()));
    row(out, sh, Fields(base).unite({{"类型", "测次"}}));
    for (auto it = metadata.cbegin(); it != metadata.cend(); ++it)
      row(out, sh,
          Fields(base).unite(
              {{"类型", "配置"}, {"名称", it.key()}, {"值", it.value()}}));
    for (std::size_t i = 0; i < r.signal.raw.size(); ++i)
      row(detail, ph,
          {{"测次ID", r.id},
           {"分组", r.group},
           {"环节", "原始信号"},
           {"点位", QString::number(i)},
           {"原始值", QString::number(r.signal.raw[i])},
           {"状态", r.signal.complete ? "有效" : "失败"},
           {"错误原因", QString::fromStdString(r.signal.error)}});
    for (const auto &p : r.signal.peaks) {
      const QString name = peakName(p.config.type);
      const QString calculationId =
          QStringLiteral("peak/%1").arg(static_cast<unsigned>(p.config.type));
      Fields pf = base;
      pf.unite({{"类型", "峰"},
                {"名称", name},
                {"计算ID", calculationId},
                {"配置起点", QString::number(p.config.startPos)},
                {"配置终点", QString::number(p.config.endPos)},
                {"配置取值数", QString::number(p.config.number)},
                {"状态", p.calculated ? "有效" : "失败"},
                {"错误原因", QString::fromStdString(
                                 p.error.empty() ? r.signal.error : p.error)}});
      if (p.calculated)
        pf.unite({{"实际起点", QString::number(p.searchLeft)},
                  {"实际终点", QString::number(p.searchRight)},
                  {"实际奇数宽度", QString::number(p.effectiveWidth)},
                  {"峰位", QString::number(p.peakIndex)},
                  {"原始峰高", QString::number(p.peakRaw)},
                  {"本底", QString::number(p.baseline)},
                  {"去本底峰高", r.signal.removeBaseline
                                     ? QString::number(p.peakCorrected)
                                     : QStringLiteral("未执行")}});
      for (bool corrected : {false, true}) {
        const auto &c = corrected ? p.corrected : p.raw;
        Fields cf = pf;
        const QString mode = corrected ? "去本底" : "未去本底";
        cf.unite({{"模式", mode},
                  {"结果", number(c.result)},
                  {"原始缓冲回退", c.usesRawFallback ? "1" : "0"}});
        if (p.calculated && !c.executed) {
          cf.insert("状态", "未执行");
          cf.insert("错误原因", "baseline_removal_disabled");
          row(out, sh, cf);
          continue;
        }
        if (p.calculated) {
          cf.unite({{"使用本底", corrected && !c.usesRawFallback
                                     ? QStringLiteral("逐点见过程文件")
                                     : QStringLiteral("0")},
                    {"计算起点", QString::number(c.left)},
                    {"计算终点", QString::number(c.right)},
                    {"计算点数", QString::number(c.contributions.size())},
                    {"求和", number(c.sum)},
                    {"分母", number(c.divisor)}});
          if (r.signal.algorithm == PeakAlgor::PCM_HalfArea) {
            cf.insert("半高基线", number(c.baselineLevel));
            cf.insert("半高阈值", number(c.halfThreshold));
            if (c.hasHalfSegment) {
              cf.insert("半高起点", QString::number(c.segmentLeft));
              cf.insert("半高终点", QString::number(c.segmentRight));
            }
          }
        }
        row(out, sh, cf);
        collect(r, "峰", name, mode, calculationId, c.result);
        if (!p.calculated)
          continue;
        const auto first = std::min(p.searchLeft, c.left);
        const auto last = std::max(p.searchRight, c.right);
        for (auto i = first; i <= last; ++i) {
          const bool readsCorrected = corrected && !c.usesRawFallback;
          const int owner = readsCorrected ? r.signal.baselineOwners[i] : -1;
          const uint16_t applied =
              readsCorrected ? r.signal.appliedBaselines[i] : 0;
          const int signedValue = int(r.signal.raw[i]) - int(applied);
          const bool used = i >= c.left && i <= c.right;
          const double actual =
              readsCorrected ? r.signal.correctedSignal[i] : r.signal.raw[i];
          const bool half =
              c.hasHalfSegment && i >= c.segmentLeft && i <= c.segmentRight;
          row(detail, ph,
              {{"测次ID", r.id},
               {"分组", r.group},
               {"峰", name},
               {"环节", "峰计算"},
               {"模式", mode},
               {"点位", QString::number(i)},
               {"原始值", QString::number(r.signal.raw[i])},
               {"本底", QString::number(p.baseline)},
               {"使用本底", QString::number(applied)},
               {"有符号差", QString::number(signedValue)},
               {"归零后值", number(actual)},
               {"缓冲来源峰", owner >= 0
                                  ? peakName(static_cast<PeakType>(owner))
                                  : QString()},
               {"区间外缓存零", readsCorrected && owner < 0 ? "1" : "0"},
               {"原始缓冲回退", c.usesRawFallback ? "1" : "0"},
               {"在自身搜索区间",
                i >= p.searchLeft && i <= p.searchRight ? "1" : "0"},
               {"参与取值", used ? "1" : "0"},
               {"半高区间", half ? "1" : "0"},
               {"半高阈值", r.signal.algorithm == PeakAlgor::PCM_HalfArea
                                ? number(c.halfThreshold)
                                : QString()},
               {"逐点贡献", number(used ? c.contributions[i - c.left] : 0)},
               {"状态", "有效"}});
        }
      }
      for (std::size_t rank = 0; rank < p.sortedIndices.size(); ++rank) {
        const auto i = p.sortedIndices[rank];
        row(detail, ph,
            {{"测次ID", r.id},
             {"分组", r.group},
             {"峰", name},
             {"环节", "本底估计"},
             {"点位", QString::number(i)},
             {"原始值", QString::number(r.signal.raw[i])},
             {"本底", QString::number(p.baseline)},
             {"排序名次", QString::number(rank)},
             {"本底候选",
              rank >= p.candidateBegin && rank < p.candidateEnd ? "1" : "0"},
             {"中位数参与",
              rank == p.medianLow || rank == p.medianHigh ? "1" : "0"},
             {"状态", "有效"}});
      }
    }
    for (int formulaIndex = 0; formulaIndex < r.formulas.size();
         ++formulaIndex) {
      const auto &entry = r.formulas[formulaIndex];
      const auto &f = entry.calculation;
      const QString calculationId = QStringLiteral("formula/%1/%2/%3/%4/%5")
                                        .arg(formulaIndex)
                                        .arg(static_cast<unsigned>(f.type))
                                        .arg(static_cast<unsigned>(f.peaks[0]))
                                        .arg(static_cast<unsigned>(f.peaks[1]))
                                        .arg(static_cast<unsigned>(f.peaks[2]));
      Fields ff = base;
      ff.unite({{"类型", "公式"},
                {"名称", entry.name},
                {"计算ID", calculationId},
                {"模式", r.signal.removeBaseline ? "去本底" : "未去本底"},
                {"值", QString::number(static_cast<unsigned>(f.type))},
                {"状态", f.error.empty()           ? "有效"
                         : std::isfinite(f.result) ? "原算法默认结果"
                                                   : "失败"},
                {"错误原因", QString::fromStdString(f.error)},
                {"分子", number(f.numerator)},
                {"分母", number(f.denominator)},
                {"第二除数", number(f.secondDenominator)},
                {"中间商", number(f.intermediate)},
                {"结果", number(f.result)}});
      for (int i = 0; i < 3; ++i) {
        const QString prefix = QStringLiteral("P%1").arg(i + 1);
        ff.insert(prefix + "峰", peakName(f.peaks[i]));
        ff.insert(prefix + "值",
                  f.used[i] ? number(f.inputs[i]) : QStringLiteral("未使用"));
      }
      row(out, sh, ff);
      collect(r, "公式", entry.name, ff.value("模式"), calculationId, f.result);
    }
    ++recordIndex;
  }
  for (auto &g : groups) {
    // 即使解码/计算失败导致没有峰输出，也计入同分组预期输出的无效测次。
    for (int i = 0; i < records.size(); ++i)
      if (records[i].group == g.group && !g.present.contains(i)) {
        g.values.push_back(kInvalidSignalResult);
        g.ids << records[i].id;
      }
    const auto s = statistics(g.values);
    row(out, sh,
        {{"类型", "统计"},
         {"分组", g.group},
         {"名称", g.name},
         {"计算ID", g.calculationId},
         {"模式", g.mode},
         {"结果", number(s.mean)},
         {"有效数量", QString::number(s.valid)},
         {"无效数量", QString::number(s.invalid)},
         {"平方偏差和", number(s.squaredDeviations)},
         {"标准差", number(s.standardDeviation)},
         {"CV比例", number(s.cv)},
         {"测次列表", g.ids.join(";")},
         {"状态", s.valid ? "有效" : "无有效结果"},
         {"错误原因", s.valid < 2     ? "insufficient_valid_samples"
                      : s.mean == 0.0 ? "zero_mean_cv"
                                      : QString()}});
    for (std::size_t i = 0; i < g.values.size(); ++i) {
      const bool valid = std::isfinite(g.values[i]);
      const double difference = g.values[i] - s.mean;
      row(detail, ph,
          {{"测次ID", g.ids[int(i)]},
           {"分组", g.group},
           {"峰", g.name},
           {"环节", "统计"},
           {"模式", g.mode},
           {"计算ID", g.calculationId},
           {"逐点贡献", number(g.values[i])},
           {"统计均值", number(s.mean)},
           {"平方偏差",
            number(valid ? difference * difference : kInvalidSignalResult)},
           {"状态", valid ? "有效" : "失败"},
           {"错误原因", valid ? QString() : QStringLiteral("invalid_result")}});
    }
  }
  out.flush();
  detail.flush();
  if (out.status() != QTextStream::Ok || detail.status() != QTextStream::Ok) {
    if (error)
      *error = QStringLiteral("写入 CSV 失败");
    return false;
  }
  return true;
}

bool save(const QString &summaryPath, const QVector<Record> &records,
          QString *error) {
  const QFileInfo info(summaryPath);
  const QString processPath =
      info.path() + "/" + info.completeBaseName() + "_process.csv";
  QSaveFile summary(summaryPath), process(processPath);
  if (!summary.open(QIODevice::WriteOnly) ||
      !process.open(QIODevice::WriteOnly)) {
    if (error)
      *error = summary.isOpen() ? process.errorString() : summary.errorString();
    return false;
  }
  if (!write(summary, process, records, error))
    return false;
  if (!process.commit()) {
    if (error)
      *error = process.errorString();
    return false;
  }
  if (!summary.commit()) {
    if (error)
      *error = QStringLiteral("过程文件已保存，但汇总文件保存失败：%1")
                   .arg(summary.errorString());
    return false;
  }
  return true;
}
} // namespace SignalExport

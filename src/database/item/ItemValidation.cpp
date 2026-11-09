#include "ItemValidation.h"

#include <QSet>
#include <QStringList>
#include <algorithm>
#include <cmath>
#include <limits>
#include <type_traits>

#include "database/calibfit/core/ItemLimits.hpp"
#include "database/calibfit/iface/ModelFactory.hpp"
#include "database/calibfit/solvers/Piecewise.hpp"

namespace {
using Limits = calibfit::ItemLimits;
QString indexed(const char *field, int index) {
  return QStringLiteral("%1[%2]").arg(QLatin1String(field)).arg(index);
}
bool validPeak(qint64 value) {
  return value >= qint64(PeakType::PT_C) && value <= qint64(PeakType::PT_T5);
}
bool validSample(qint64 value) {
  return (value >= qint64(SampType::WholeBlood) &&
          value <= qint64(SampType::ConjunctivalSecretions)) ||
         value == qint64(SampType::Other);
}
// Validate the entire declared interval, including extrapolation beyond the
// outer knots. The shared Piecewise routines check derivative extrema exactly.
bool monotoneOnDomain(const FittingPo &curve) {
  using namespace calibfit;
  const Coefficients &c = *curve.coefficients;
  if (!c.segment_count)
    return true;
  if (!(curve.lineMin < curve.lineMax))
    return false;
  const bool linear = curve.method == qint64(FittingAlgo::MultiLine);
  const bool cubic = curve.method == qint64(FittingAlgo::SplineCubic);
  if (!linear && !cubic && curve.method != qint64(FittingAlgo::Poly))
    return false;
  double direction = 0;
  for (int i = 0; i < c.segment_count; ++i) {
    const double left = i == 0
                            ? curve.lineMin
                            : std::max(curve.lineMin, double(c.segments[i].x0));
    const double right =
        i + 1 == c.segment_count
            ? curve.lineMax
            : std::min(curve.lineMax, double(c.segments[i + 1].x0));
    const Segment &segment = c.segments[i];
    // Segment boundaries must describe one continuous calibration curve.
    // At the upper endpoint, forward() still selects the following segment.
    if (i && left == double(segment.x0) && left > curve.lineMin &&
        left <= curve.lineMax) {
      const Segment &previous = c.segments[i - 1];
      double before = 0, after = 0;
      if (linear) {
        before = previous.coeffs[0] * left + previous.coeffs[1];
        after = segment.coeffs[0] * left + segment.coeffs[1];
      } else {
        const unsigned degree = cubic ? 3 : c.degree;
        for (int power = int(degree); power >= 0; --power)
          before = before * (left - previous.x0) + previous.coeffs[power];
        after = segment.coeffs[0];
      }
      if (!std::isfinite(before) || !std::isfinite(after) ||
          std::abs(before - after) >
              1e-4 * std::max(1.0, std::max(std::abs(before), std::abs(after))))
        return false;
    }
    if (left >= right)
      continue;
    if (linear) {
      solvers::PowerCoefficients local{};
      local[0] = segment.coeffs[1] + segment.coeffs[0] * left;
      local[1] = segment.coeffs[0];
      if (!solvers::monotone_power_polynomial(local, 1, right - left,
                                              direction))
        return false;
    } else {
      const unsigned degree = cubic ? 3 : c.degree;
      solvers::PowerCoefficients shifted{};
      const double offset = left - segment.x0;
      for (unsigned power = 0; power <= degree; ++power)
        for (unsigned j = power; j <= degree; ++j)
          shifted[power] += segment.coeffs[j] * solvers::binomial(j, power) *
                            std::pow(offset, int(j - power));
      if (cubic) {
        if (!solvers::monotone_polynomial(shifted[1], shifted[2], shifted[3],
                                          right - left, direction))
          return false;
      } else if (!solvers::monotone_power_polynomial(shifted, degree,
                                                     right - left, direction))
        return false;
    }
  }
  return direction != 0;
}
} // namespace

QString ItemValidationResult::message() const {
  QStringList lines;
  for (const auto &error : errors)
    lines.append(error.path + ": " + error.message);
  return lines.join(QLatin1Char('\n'));
}

ItemValidationResult validateItem(const ItemPo &d, ValidationMode mode) {
  ItemValidationResult result;
  const bool exporting = mode == ValidationMode::Export;
  const auto error = [&](const QString &path, const QString &message) {
    result.errors.append({path, message});
  };
  const auto require = [&](bool condition, const QString &path,
                           const char *message) {
    if (!condition)
      error(path, QString::fromUtf8(message));
  };
  const auto text = [&](const QString &value, std::size_t maxBytes,
                        const QString &path) {
    if (exporting)
      require(std::size_t(value.toUtf8().size()) <= maxBytes, path,
              "UTF-8文本超出协议容量。");
  };
  const auto wireFloat = [&](double value, const QString &path) {
    if (exporting)
      require(std::isfinite(value) &&
                  std::abs(value) <= std::numeric_limits<float>::max(),
              path, "数值超出协议float范围。");
  };
  const auto uint32 = [&](qint64 value, const QString &path) {
    require(value >= 0 && quint64(value) <= std::numeric_limits<quint32>::max(),
            path, "数值必须处于uint32范围。");
  };
  QSet<EntityId> temporaryIds;
  const auto identity = [&](EntityId id, QSet<EntityId> &categoryIds,
                            const QString &path) {
    require(id != 0, path, "实体身份不能为0。");
    require(!categoryIds.contains(id), path, "同类实体身份重复。");
    categoryIds.insert(id);
    if (id < 0) {
      require(!temporaryIds.contains(id), path,
              "临时实体身份必须在整个文档内唯一。");
      temporaryIds.insert(id);
    }
  };
  const auto ordered = [&](const auto &entities, const char *field) {
    EntityId previous = 0;
    bool fresh = false;
    for (int i = 0; i < entities.size(); ++i) {
      const auto id = entities[i].id;
      if (id < 0)
        fresh = true;
      else {
        require(!fresh && id > previous, indexed(field, i) + ".id",
                "已有实体必须按ID递增排列，并位于新实体之前。");
        previous = id;
      }
    }
  };
  ordered(d.subItems, "subItems");
  ordered(d.sampleTypes, "sampleTypes");
  ordered(d.curves, "curves");
  ordered(d.rangeProfiles, "rangeProfiles");
  ordered(d.measurements, "measurements");
  QSet<EntityId> itemIds;
  identity(d.id, itemIds, "id");
  QSet<EntityId> subIds, sampleIds, curveIds, rangeIds, measurementIds;
  for (int i = 0; i < d.subItems.size(); ++i)
    identity(d.subItems[i].id, subIds, indexed("subItems", i) + ".id");
  for (int i = 0; i < d.sampleTypes.size(); ++i)
    identity(d.sampleTypes[i].id, sampleIds, indexed("sampleTypes", i) + ".id");
  for (int i = 0; i < d.curves.size(); ++i)
    identity(d.curves[i].id, curveIds, indexed("curves", i) + ".id");
  for (int i = 0; i < d.rangeProfiles.size(); ++i)
    identity(d.rangeProfiles[i].id, rangeIds,
             indexed("rangeProfiles", i) + ".id");
  for (int i = 0; i < d.measurements.size(); ++i)
    identity(d.measurements[i].id, measurementIds,
             indexed("measurements", i) + ".id");

  require(d.deviceType >= qint64(DeviceType::DT_Fluor) &&
              d.deviceType <= qint64(DeviceType::DT_Animal),
          "deviceType", "设备类型无效。");
  require(d.peakAlgor >= qint64(PeakAlgor::PCM_Peak) &&
              d.peakAlgor <= qint64(PeakAlgor::PCM_HalfArea),
          "peakAlgor", "峰值算法无效。");
  require(validPeak(d.topPeakType), "topPeakType", "峰值类型无效。");
  require(validPeak(d.bottomPeakType), "bottomPeakType", "峰值类型无效。");
  require(d.expiration.isValid(), "expiration", "有效期无效。");
  require(d.collectingPoints >= int(Limits::min_collecting_points) &&
              d.collectingPoints <= int(Limits::max_collecting_points),
          "collectingPoints", "采样点数必须为600至1000。");
  require(d.serialNumber >= 0 &&
              d.serialNumber <= std::numeric_limits<qint32>::max(),
          "serialNumber", "试剂序列必须处于int32非负范围。");
  uint32(d.incubationTime, "incubationTime");
  uint32(d.topThreshold, "topThreshold");
  uint32(d.bottomThreshold, "bottomThreshold");
  text(d.name, Limits::max_name_bytes, "name");
  text(d.code, Limits::max_code_bytes, "code");
  text(d.batchNumber, Limits::max_batch_number_bytes, "batchNumber");
  if (exporting) {
    require(!d.subItems.isEmpty(), "subItems", "导出至少需要一个检测项目。");
    require(!d.sampleTypes.isEmpty(), "sampleTypes",
            "导出至少需要一种样本类型。");
    require(d.subItems.size() <= int(Limits::max_sub_items), "subItems",
            "检测项目超出协议容量。");
    require(d.sampleTypes.size() <= int(Limits::max_sample_types),
            "sampleTypes", "样本类型超出协议容量。");
    require(d.peaks.size() <= int(Limits::max_peaks), "peaks",
            "峰配置超出协议容量。");
    require(d.curves.size() <= int(Limits::max_fittings), "curves",
            "曲线超出协议容量。");
    require(d.rangeProfiles.size() <= int(Limits::max_range_profiles),
            "rangeProfiles", "参考范围配置超出协议容量。");
  }

  for (int i = 0; i < d.subItems.size(); ++i) {
    const auto &sub = d.subItems[i];
    const auto path = indexed("subItems", i);
    if (exporting)
      require(!sub.name.trimmed().isEmpty(), path + ".name",
              "导出检测项目名称不能为空。");
    require(sub.decimal >= 0, path + ".decimal", "小数位数不能为负数。");
    require(validPeak(sub.p1), path + ".p1", "峰值类型无效。");
    require(validPeak(sub.p2), path + ".p2", "峰值类型无效。");
    require(validPeak(sub.p3), path + ".p3", "峰值类型无效。");
    require(sub.formulaType >= qint64(FormulaType::P1OverP2) &&
                sub.formulaType < qint64(FormulaType::Count),
            path + ".formulaType", "响应公式无效。");
    text(sub.name, Limits::max_sub_item_name_bytes, path + ".name");
    text(sub.unit, Limits::max_unit_bytes, path + ".unit");
  }
  QSet<qint64> sampleKinds;
  for (int i = 0; i < d.sampleTypes.size(); ++i) {
    const auto kind = d.sampleTypes[i].sampleType;
    const auto path = indexed("sampleTypes", i) + ".sampleType";
    require(validSample(kind), path, "样本类型无效。");
    require(!sampleKinds.contains(kind), path, "样本类型重复。");
    sampleKinds.insert(kind);
  }
  QSet<qint64> peakKinds;
  for (int i = 0; i < d.peaks.size(); ++i) {
    const auto &peak = d.peaks[i];
    const auto path = indexed("peaks", i);
    const auto kind = peak.peakType;
    require(validPeak(kind), path + ".peakType", "峰值类型无效。");
    require(!peakKinds.contains(kind), path + ".peakType", "峰值类型重复。");
    peakKinds.insert(kind);
    require(peak.startPos >= 0, path + ".startPos", "峰起点不能为负数。");
    require(peak.startPos < peak.endPos && peak.endPos <= d.collectingPoints,
            path + ".endPos", "峰区间必须递增且处于采样点范围内。");
    require(peak.number > 0 &&
                peak.number <= qint64(peak.endPos) - peak.startPos,
            path + ".number", "取值数量必须处于峰区间长度范围内。");
  }
  QSet<QString> curveNames, profileNames;
  for (int i = 0; i < d.curves.size(); ++i) {
    const auto &curve = d.curves[i];
    const auto path = indexed("curves", i);
    const auto name = curve.name.trimmed();
    require(!name.isEmpty() && !curveNames.contains(name), path + ".name",
            "曲线名称不能为空或重复。");
    curveNames.insert(name);
    // Reject stored integer aliases before selecting a model through its enum.
    using MethodValue = std::underlying_type<calibfit::FittingAlgo>::type;
    const bool methodRepresentable =
        curve.method >= std::numeric_limits<MethodValue>::min() &&
        curve.method <= std::numeric_limits<MethodValue>::max();
    const auto *model =
        methodRepresentable
            ? calibfit::model_for(calibfit::FittingAlgo(curve.method))
            : nullptr;
    require(model != nullptr, path + ".method", "定标方法无效。");
    require(curve.domain().valid(), path + ".lineMin",
            "线性范围必须有限且最小值不大于最大值。");
    wireFloat(curve.lineMin, path + ".lineMin");
    wireFloat(curve.lineMax, path + ".lineMax");
    if (exporting && curve.lineMin < curve.lineMax)
      require(static_cast<float>(curve.lineMin) <
                  static_cast<float>(curve.lineMax),
              path + ".lineMax", "线性范围转为协议float后必须保持递增。");
    if (curve.coefficients) {
      const bool validCoefficients = model && model->valid(*curve.coefficients);
      require(validCoefficients, path + ".coefficients", "拟合系数无效。");
      if (exporting && validCoefficients)
        require(monotoneOnDomain(curve), path + ".lineMin",
                "分段曲线在声明范围内必须连续且严格单调。");
    }
    require(curve.degree >= 2 && curve.degree <= 5, path + ".degree",
            "多项式次数必须为2至5。");
    for (int j = 0; j < curve.points.size(); ++j) {
      const auto p = path + "." + indexed("points", j);
      require(std::isfinite(curve.points[j].concentration),
              p + ".concentration", "浓度必须有限。");
      require(std::isfinite(curve.points[j].response), p + ".response",
              "响应必须有限。");
      wireFloat(curve.points[j].concentration, p + ".concentration");
      wireFloat(curve.points[j].response, p + ".response");
    }
    for (int j = 0; j < curve.breakpoints.size(); ++j)
      require(std::isfinite(curve.breakpoints[j]) &&
                  (j == 0 || curve.breakpoints[j] > curve.breakpoints[j - 1]),
              path + "." + indexed("breakpoints", j),
              "分段点必须有限且严格递增。");
    if (exporting) {
      require(curve.points.size() <= int(Limits::max_points), path + ".points",
              "校准点超出协议容量。");
      const auto maxSegments =
          (curve.method == qint64(calibfit::FittingAlgo::MultiLine) ||
           curve.method == qint64(calibfit::FittingAlgo::Poly))
              ? Limits::max_multiline_segments
              : Limits::max_spline_segments;
      require(curve.breakpoints.size() < int(maxSegments),
              path + ".breakpoints", "曲线分段数超出算法容量。");
    }
  }
  for (int i = 0; i < d.rangeProfiles.size(); ++i) {
    const auto &profile = d.rangeProfiles[i];
    const auto path = indexed("rangeProfiles", i);
    const auto name = profile.name.trimmed();
    require(!name.isEmpty() && !profileNames.contains(name), path + ".name",
            "范围配置名称不能为空或重复。");
    profileNames.insert(name);
    require(!profile.ranges.isEmpty() &&
                profile.ranges.size() <= int(Limits::max_ranges),
            path + ".ranges", "参考范围配置必须包含1至6个区间。");
    bool normal = false;
    for (int j = 0; j < profile.ranges.size(); ++j) {
      const auto &range = profile.ranges[j];
      const auto p = path + "." + indexed("ranges", j);
      require(std::isfinite(range.minValue) && std::isfinite(range.maxValue) &&
                  range.minValue < range.maxValue,
              p, "参考范围必须有限且最小值小于最大值。");
      wireFloat(range.minValue, p + ".minValue");
      wireFloat(range.maxValue, p + ".maxValue");
      if (exporting)
        require(static_cast<float>(range.minValue) <
                    static_cast<float>(range.maxValue),
                p, "参考范围转为协议float后必须保持递增。");
      text(range.label, Limits::max_range_label_bytes, p + ".label");
      normal |= range.isNormal;
      for (int k = 0; k < j; ++k) {
        const auto &previous = profile.ranges[k];
        require(!(range.minValue < previous.maxValue &&
                  previous.minValue < range.maxValue),
                p, "参考范围区间不能重叠。");
      }
    }
    require(normal, path + ".ranges", "参考范围配置必须至少包含一个正常区间。");
  }
  QSet<QString> cells;
  int configuredBindings = 0;
  for (int i = 0; i < d.bindings.size(); ++i) {
    const auto &binding = d.bindings[i];
    if (binding.empty())
      continue;
    ++configuredBindings;
    const auto path = indexed("bindings", i);
    require(binding.subItemId != 0 && subIds.contains(binding.subItemId),
            path + ".subItemId", "绑定项目不属于当前试剂。");
    require(binding.sampleTypeId != 0 &&
                sampleIds.contains(binding.sampleTypeId),
            path + ".sampleTypeId", "绑定样本不属于当前试剂。");
    if (binding.curveId)
      require(curveIds.contains(binding.curveId), path + ".curveId",
              "绑定曲线不属于当前试剂。");
    if (binding.rangeProfileId)
      require(rangeIds.contains(binding.rangeProfileId),
              path + ".rangeProfileId", "绑定范围配置不属于当前试剂。");
    const auto key = QString::number(binding.subItemId) + ":" +
                     QString::number(binding.sampleTypeId);
    require(!cells.contains(key), path, "检测项目和样本类型存在重复绑定。");
    cells.insert(key);
    if (exporting) {
      const auto *curve =
          binding.curveId ? findEntityById(d.curves, binding.curveId) : nullptr;
      require(curve && curve->coefficients.has_value(), path + ".curveId",
              "导出绑定必须配置有效拟合曲线。");
      require(binding.rangeProfileId != 0, path + ".rangeProfileId",
              "导出绑定必须配置参考范围。");
    }
  }
  if (exporting) {
    require(configuredBindings <= int(Limits::max_bindings), "bindings",
            "绑定超出协议容量。");
    for (const auto &sub : d.subItems)
      for (const auto &sample : d.sampleTypes) {
        const auto key =
            QString::number(sub.id) + ":" + QString::number(sample.id);
        require(cells.contains(key), "bindings",
                "导出需要完整的检测项目和样本类型矩阵。");
      }
  }
  for (int i = 0; i < d.measurements.size(); ++i) {
    const auto &measurement = d.measurements[i];
    const auto path = indexed("measurements", i);
    require(measurement.sampleTypeId != 0 &&
                sampleIds.contains(measurement.sampleTypeId),
            path + ".sampleTypeId", "测量样本不属于当前试剂。");
    require(measurement.solutionIndex >= 0, path + ".solutionIndex",
            "测量溶液序号不能为负数。");
    require(measurement.id < 0 || measurement.newPayload.isEmpty(),
            path + ".newPayload", "已有测量正文不可变更。");
  }
  return result;
}

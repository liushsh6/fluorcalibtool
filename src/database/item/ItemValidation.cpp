#include "ItemValidation.h"

#include <QCoreApplication>
#include <QSet>
#include <QStringList>
#include <algorithm>
#include <cmath>
#include <limits>
#include <type_traits>

#include "database/calibfit/core/ItemLimits.hpp"
#include "database/calibfit/iface/ModelFactory.hpp"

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
const calibfit::ICalibModel *curveModel(const FittingPo &curve) {
  using MethodValue = std::underlying_type<calibfit::FittingAlgo>::type;
  return curve.method >= std::numeric_limits<MethodValue>::min() &&
                 curve.method <= std::numeric_limits<MethodValue>::max()
             ? calibfit::model_for(calibfit::FittingAlgo(curve.method))
             : nullptr;
}

class Validator {
  Q_DECLARE_TR_FUNCTIONS(ItemValidation)
public:
  explicit Validator(bool checkProtocolLimits)
      : protocolLimits(checkProtocolLimits) {}
  ItemValidationResult result;

  void identities(const ItemPo &d) {
    QSet<EntityId> temporaryIds;
    const auto identity = [&](EntityId id, QSet<EntityId> &ids,
                              const QString &path) {
      require(id != 0, path, tr("实体身份不能为0。"));
      require(!ids.contains(id), path, tr("同类实体身份重复。"));
      ids.insert(id);
      if (id < 0) {
        require(!temporaryIds.contains(id), path,
                tr("临时实体身份必须在整个文档内唯一。"));
        temporaryIds.insert(id);
      }
    };
    QSet<EntityId> itemIds;
    identity(d.id, itemIds, "id");
    const auto rows = [&](const auto &entities, const char *field,
                          bool requireOrder = true) {
      QSet<EntityId> ids;
      EntityId previous = 0;
      bool fresh = false;
      for (int i = 0; i < entities.size(); ++i) {
        const auto id = entities[i].id;
        const auto path = indexed(field, i) + ".id";
        if (id < 0)
          fresh = true;
        else {
          if (requireOrder)
            require(!fresh && id > previous, path,
                    tr("已有实体必须按ID递增排列，并位于新实体之前。"));
          previous = id;
        }
        identity(id, ids, path);
      }
    };
    rows(d.subItems, "subItems");
    rows(d.sampleTypes, "sampleTypes", false);
    rows(d.curves, "curves");
    rows(d.rangeProfiles, "rangeProfiles");
    rows(d.measurements, "measurements");
  }

  void metadata(const ItemPo &d, bool required = false) {
    require(d.deviceType >= qint64(DeviceType::DT_Fluor) &&
                d.deviceType <= qint64(DeviceType::DT_Animal),
            "deviceType", tr("设备类型无效。"));
    require(d.expiration.isValid(), "expiration", tr("有效期无效。"));
    require(d.collectingPoints >= qint64(Limits::min_collecting_points) &&
                d.collectingPoints <= qint64(Limits::max_collecting_points),
            "collectingPoints", tr("采样点数必须为600至1000。"));
    text(d.name, Limits::max_name_chars, Limits::max_name_bytes, "name",
         tr("项目名称"));
    text(d.code, Limits::max_code_bytes, Limits::max_code_bytes, "code",
         tr("项目代号"));
    text(d.batchNumber, Limits::max_batch_number_bytes,
         Limits::max_batch_number_bytes, "batchNumber", tr("试剂批号"));
    if (required) {
      require(!d.name.trimmed().isEmpty(), "name", tr("项目名称不能为空。"));
      require(!d.code.trimmed().isEmpty(), "code", tr("项目代号不能为空。"));
      require(!d.batchNumber.trimmed().isEmpty(), "batchNumber",
              tr("试剂批号不能为空。"));
    }
  }

  void serialNumber(const ItemPo &d) {
    require(d.serialNumber >= 0 &&
                d.serialNumber <= std::numeric_limits<qint32>::max(),
            "serialNumber", tr("试剂序列必须为0至2147483647。"));
  }

  void project(const ItemPo &d) {
    require(d.peakAlgor >= 0 && d.peakAlgor < kPeakAlgorithmCount,
            "peakAlgor", tr("峰值算法无效。"));
    require(validPeak(d.topPeakType), "topPeakType", tr("冲顶判断峰无效。"));
    require(validPeak(d.bottomPeakType), "bottomPeakType",
            tr("加样判断峰无效。"));
    uint32(d.incubationTime, "incubationTime", tr("孵育时间"));
    uint32(d.topThreshold, "topThreshold", tr("冲顶阈值"));
    uint32(d.bottomThreshold, "bottomThreshold", tr("加样阈值"));
    if (protocolLimits) {
      require(!d.subItems.isEmpty(), "subItems", tr("至少需要一个检测项目。"));
      require(!d.sampleTypes.isEmpty(), "sampleTypes",
              tr("至少需要一种样本类型。"));
      count(d.subItems.size(), Limits::max_sub_items, "subItems",
            tr("检测项目超出%1个。"));
      count(d.sampleTypes.size(), Limits::max_sample_types, "sampleTypes",
            tr("样本类型超出%1种。"));
      count(d.peaks.size(), Limits::max_peaks, "peaks", tr("峰配置超出%1个。"));
    }
    for (int i = 0; i < d.subItems.size(); ++i) {
      const auto &sub = d.subItems[i];
      const auto path = indexed("subItems", i);
      if (protocolLimits)
        require(!sub.name.trimmed().isEmpty(), path + ".name",
                tr("检测项目名称不能为空。"));
      require(sub.decimal >= 0, path + ".decimal", tr("小数位数不能为负数。"));
      require(validPeak(sub.p1), path + ".p1", tr("P1峰映射无效。"));
      require(validPeak(sub.p2), path + ".p2", tr("P2峰映射无效。"));
      require(validPeak(sub.p3), path + ".p3", tr("P3峰映射无效。"));
      require(sub.formulaType >= qint64(FormulaType::P1OverP2) &&
                  sub.formulaType < qint64(FormulaType::Count),
              path + ".formulaType", tr("响应公式无效。"));
      text(sub.name, Limits::max_sub_item_name_chars,
           Limits::max_sub_item_name_bytes, path + ".name", tr("检测项目名称"));
      text(sub.unit, Limits::max_unit_chars, Limits::max_unit_bytes,
           path + ".unit", tr("单位"));
    }
    QSet<qint64> sampleKinds, peakKinds;
    for (int i = 0; i < d.sampleTypes.size(); ++i) {
      const auto kind = d.sampleTypes[i].sampleType;
      const auto path = indexed("sampleTypes", i) + ".sampleType";
      require(validSample(kind), path, tr("样本类型无效。"));
      require(!sampleKinds.contains(kind), path, tr("样本类型重复。"));
      sampleKinds.insert(kind);
    }
    for (int i = 0; i < d.peaks.size(); ++i) {
      const auto &peak = d.peaks[i];
      const auto path = indexed("peaks", i);
      require(validPeak(peak.peakType), path + ".peakType", tr("峰类型无效。"));
      require(!peakKinds.contains(peak.peakType), path + ".peakType",
              tr("峰值类型重复。"));
      peakKinds.insert(peak.peakType);
      require(peak.startPos >= 0, path + ".startPos", tr("峰起点不能为负数。"));
      require(peak.startPos < peak.endPos && peak.endPos <= d.collectingPoints,
              path + ".endPos", tr("峰区间必须递增且处于采样点范围内。"));
      require(peak.number > 0 &&
                  peak.number <= 255 && peak.number <= d.collectingPoints,
              path + ".number", tr("取值数量必须为1至255，且不能超过采样点数。"));
    }
  }

  void curves(const ItemPo &d) {
    count(d.curves.size(), Limits::max_fittings, "curves",
          tr("曲线超出%1条。"));
    QSet<QString> names;
    for (int i = 0; i < d.curves.size(); ++i) {
      const auto &curve = d.curves[i];
      const auto path = indexed("curves", i);
      const auto name = curve.name.trimmed();
      require(!name.isEmpty() && !names.contains(name), path + ".name",
              tr("曲线名称不能为空或重复。"));
      names.insert(name);
      const auto *model = curveModel(curve);
      require(model != nullptr, path + ".method", tr("定标方法无效。"));
      require(curve.domain().valid(), path + ".lineMin",
              tr("线性范围必须有限且最小值不大于最大值。"));
      wireFloat(curve.lineMin, path + ".lineMin", tr("线性范围下限"));
      wireFloat(curve.lineMax, path + ".lineMax", tr("线性范围上限"));
      if (protocolLimits && curve.lineMin < curve.lineMax)
        require(static_cast<float>(curve.lineMin) <
                    static_cast<float>(curve.lineMax),
                path + ".lineMax", tr("线性范围精度过小。"));
      if (curve.coefficients) {
        const bool valid = model && model->valid(*curve.coefficients);
        require(valid, path + ".coefficients", tr("拟合系数无效。"));
      }
      require(curve.degree >= 2 && curve.degree <= 5, path + ".degree",
              tr("多项式次数必须为2至5。"));
      for (int j = 0; j < curve.points.size(); ++j) {
        const auto p = path + "." + indexed("points", j);
        const auto &point = curve.points[j];
        const auto number = [&](const QVariant &value, const QString &field,
                                const QString &label) {
          if (value.isNull())
            return;
          bool ok = false;
          const double n = value.toDouble(&ok);
          require(ok && std::isfinite(n), p + field,
                  tr("%1必须为有限数值。").arg(label));
          wireFloat(n, p + field, label);
        };
        number(point.concentration, ".concentration", tr("浓度"));
        number(point.response, ".response", tr("反应度"));
      }
      for (int j = 0; j < curve.breakpoints.size(); ++j)
        require(std::isfinite(curve.breakpoints[j]) &&
                    (j == 0 || curve.breakpoints[j] > curve.breakpoints[j - 1]),
                path + "." + indexed("breakpoints", j),
                tr("分段点必须有限且严格递增。"));
      count(curve.points.size(), Limits::max_points, path + ".points",
            tr("校准点超出%1个。"));
      const auto maxSegments =
          curve.method == qint64(calibfit::FittingAlgo::MultiLine) ||
                  curve.method == qint64(calibfit::FittingAlgo::Poly)
              ? Limits::max_multiline_segments
              : Limits::max_spline_segments;
      count(curve.breakpoints.size(), maxSegments - 1, path + ".breakpoints",
            tr("曲线分段超出%1段。"));
    }
  }

  // Drafts may retain fitted curves whose declared range still needs repair.
  // Export additionally requires unique inversion on both PC and wire domains.
  void exportCurveDomains(const ItemPo &d) {
    for (int i = 0; i < d.curves.size(); ++i) {
      const auto &curve = d.curves[i];
      const bool bound = std::any_of(d.bindings.cbegin(), d.bindings.cend(),
          [&](const BindingPo &binding) { return binding.curveId == curve.id; });
      if (bound) {
        for (int j = 0; j < curve.points.size(); ++j) {
          const auto &point = curve.points[j];
          require(point.empty() || point.complete(),
                  indexed("curves", i) + "." + indexed("points", j),
                  tr("校准点未填写完整。"));
        }
      }
      const auto *model = curveModel(curve);
      if (!curve.coefficients || !model || !model->valid(*curve.coefficients))
        continue; // Missing or invalid fitted state is checked by curves/bindings.
      const calibfit::Domain transmitted(static_cast<float>(curve.lineMin),
                                         static_cast<float>(curve.lineMax));
      require(model->valid_on_domain(*curve.coefficients, curve.domain()) &&
                  model->valid_on_domain(*curve.coefficients, transmitted),
              indexed("curves", i) + ".lineMin",
              tr("拟合曲线在范围内不可唯一反算。"));
    }
  }

  void ranges(const ItemPo &d) {
    count(d.rangeProfiles.size(), Limits::max_range_profiles, "rangeProfiles",
          tr("参考范围配置超出%1个。"));
    QSet<QString> names;
    for (int i = 0; i < d.rangeProfiles.size(); ++i) {
      const auto &profile = d.rangeProfiles[i];
      const auto path = indexed("rangeProfiles", i);
      const auto name = profile.name.trimmed();
      require(!name.isEmpty() && !names.contains(name), path + ".name",
              tr("范围配置名称不能为空或重复。"));
      names.insert(name);
      require(!profile.ranges.isEmpty() &&
                  profile.ranges.size() <= int(Limits::max_ranges),
              path + ".ranges", tr("参考范围配置必须包含1至6个区间。"));
      bool normal = false;
      for (int j = 0; j < profile.ranges.size(); ++j) {
        const auto &range = profile.ranges[j];
        const auto p = path + "." + indexed("ranges", j);
        require(std::isfinite(range.minValue) &&
                    std::isfinite(range.maxValue) &&
                    range.minValue < range.maxValue,
                p, tr("参考范围必须有限且最小值小于最大值。"));
        wireFloat(range.minValue, p + ".minValue", tr("参考范围下限"));
        wireFloat(range.maxValue, p + ".maxValue", tr("参考范围上限"));
        if (protocolLimits)
          require(static_cast<float>(range.minValue) <
                      static_cast<float>(range.maxValue),
                  p, tr("参考范围精度过小。"));
        text(range.label, Limits::max_range_label_chars,
             Limits::max_range_label_bytes, p + ".label", tr("参考范围标签"));
        normal |= range.isNormal;
      }
      require(normal, path + ".ranges",
              tr("参考范围配置必须至少包含一个正常区间。"));
    }
  }

  void bindings(const ItemPo &d, bool complete = false) {
    QSet<QString> cells;
    int configured = 0;
    const auto key = [](EntityId sub, EntityId sample) {
      return QString::number(sub) + ":" + QString::number(sample);
    };
    for (int i = 0; i < d.bindings.size(); ++i) {
      const auto &binding = d.bindings[i];
      if (binding.empty())
        continue;
      ++configured;
      const auto path = indexed("bindings", i);
      require(std::isfinite(binding.calibrationFactor) &&
                  binding.calibrationFactor > 0.0,
              path + ".calibrationFactor", tr("校准系数必须为有限的正数。"));
      require(findEntityById(d.subItems, binding.subItemId),
              path + ".subItemId", tr("绑定项目不属于当前试剂。"));
      require(findEntityById(d.sampleTypes, binding.sampleTypeId),
              path + ".sampleTypeId", tr("绑定样本不属于当前试剂。"));
      const auto *curve = findEntityById(d.curves, binding.curveId);
      if (binding.curveId)
        require(curve, path + ".curveId", tr("绑定曲线不属于当前试剂。"));
      if (binding.rangeProfileId)
        require(findEntityById(d.rangeProfiles, binding.rangeProfileId),
                path + ".rangeProfileId", tr("绑定范围配置不属于当前试剂。"));
      const auto cell = key(binding.subItemId, binding.sampleTypeId);
      require(!cells.contains(cell), path,
              tr("检测项目和样本类型存在重复绑定。"));
      cells.insert(cell);
      if (complete) {
        require(curve && curve->coefficients.has_value(), path + ".curveId",
                tr("导出绑定必须配置有效拟合曲线。"));
        if (curve && curve->coefficients &&
            std::isfinite(binding.calibrationFactor) &&
            binding.calibrationFactor > 0.0) {
          const auto *model = curveModel(*curve);
          if (model && model->valid(*curve->coefficients)) {
            const calibfit::Domain transmitted(
                static_cast<float>(curve->lineMin),
                static_cast<float>(curve->lineMax));
            calibfit::Domain raw;
            require(model->inverse_domain(*curve->coefficients, curve->domain(),
                                          binding.calibrationFactor, raw) &&
                        model->inverse_domain(*curve->coefficients, transmitted,
                                              binding.calibrationFactor, raw),
                    path + ".calibrationFactor",
                    tr("拟合曲线在范围内不可唯一反算。"));
          }
        }
        require(binding.rangeProfileId != 0, path + ".rangeProfileId",
                tr("导出绑定必须配置参考范围。"));
      }
    }
    count(configured, Limits::max_bindings, "bindings", tr("绑定超出%1个。"));
    if (complete)
      for (const auto &sub : d.subItems)
        for (const auto &sample : d.sampleTypes)
          require(cells.contains(key(sub.id, sample.id)), "bindings",
                  tr("导出需要完整的检测项目和样本类型矩阵。"));
  }

  void measurements(const ItemPo &d) {
    for (int i = 0; i < d.measurements.size(); ++i) {
      const auto &record = d.measurements[i];
      const auto path = indexed("measurements", i);
      require(findEntityById(d.sampleTypes, record.sampleTypeId),
              path + ".sampleTypeId", tr("测量样本不属于当前试剂。"));
      require(record.solutionIndex >= 0 &&
                  record.solutionIndex < qint64(Limits::max_points),
              path + ".solutionIndex",
              tr("测量溶液序号必须为1至%1。").arg(qulonglong(Limits::max_points)));
      require(record.id < 0 || record.newPayload.isEmpty(),
              path + ".newPayload", tr("已有测量正文不可变更。"));
    }
  }

private:
  const bool protocolLimits;
  void require(bool condition, const QString &path, const QString &message) {
    if (!condition)
      result.errors.append({path, message});
  }
  void count(qsizetype actual, std::size_t maximum, const QString &path,
             const QString &message) {
    if (protocolLimits && actual > qsizetype(maximum))
      require(false, path, message.arg(actual - qsizetype(maximum)));
  }
  void text(const QString &value, std::size_t maxChars, std::size_t maxBytes,
            const QString &path, const QString &label) {
    if (!protocolLimits)
      return;
    const auto length = std::size_t(value.toUcs4().size());
    if (length > maxChars)
      require(
          false, path,
          tr("%1超出%2个字符。").arg(label).arg(qulonglong(length - maxChars)));
    else
      require(std::size_t(value.toUtf8().size()) <= maxBytes, path,
              tr("%1包含不支持的字符。").arg(label));
  }
  void wireFloat(double value, const QString &path, const QString &label) {
    if (protocolLimits)
      require(std::isfinite(value) &&
                  std::abs(value) <= std::numeric_limits<float>::max(),
              path, tr("%1超出数值范围。").arg(label));
  }
  void uint32(qint64 value, const QString &path, const QString &label) {
    require(value >= 0 && quint64(value) <= std::numeric_limits<quint32>::max(),
            path, tr("%1必须为0至4294967295。").arg(label));
  }
};
} // namespace

QString ItemValidationResult::message() const {
  QStringList lines;
  for (const auto &error : errors)
    lines.append(error.path + ": " + error.message);
  return lines.join(QLatin1Char('\n'));
}

QString ItemValidationResult::userMessage() const {
  return errors.isEmpty() ? QString() : errors.first().message;
}

ItemValidationResult validateItem(const ItemPo &document, ValidationMode mode) {
  Validator v(mode == ValidationMode::Export);
  v.identities(document);
  v.metadata(document);
  v.serialNumber(document);
  v.project(document);
  v.curves(document);
  if (mode == ValidationMode::Export)
    v.exportCurveDomains(document);
  v.ranges(document);
  v.bindings(document, mode == ValidationMode::Export);
  v.measurements(document);
  return v.result;
}

ItemValidationResult validateModuleInputs(const ItemPo &document,
                                          ValidationModule module) {
  Validator v(true);
  switch (module) {
  case ValidationModule::Project:
    v.metadata(document, true);
    v.serialNumber(document);
    v.project(document);
    break;
  case ValidationModule::Calibration:
    v.curves(document);
    v.ranges(document);
    v.bindings(document);
    break;
  case ValidationModule::Measurement:
    v.measurements(document);
    break;
  case ValidationModule::Card:
    v.serialNumber(document);
    break;
  }
  return v.result;
}

ItemValidationResult validateProjectMetadata(const ItemPo &document) {
  Validator v(true);
  v.metadata(document, true);
  return v.result;
}

ItemValidationResult validateCalibrationConfiguration(const ItemPo &document) {
  Validator v(true);
  v.ranges(document);
  v.bindings(document);
  return v.result;
}

#include "FitModelAdapter.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iomanip>
#include <limits>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>

#include "PbAdapters.hpp"

#include <google/protobuf/descriptor.h>
#include <google/protobuf/message.h>

namespace calibfit {

namespace {

using google::protobuf::Descriptor;
using google::protobuf::FieldDescriptor;
using google::protobuf::Message;
using google::protobuf::Reflection;

std::string html_escape(const std::string &src) {
  std::string out;
  out.reserve(src.size());
  for (char ch : src) {
    switch (ch) {
    case '&':
      out.append("&amp;");
      break;
    case '<':
      out.append("&lt;");
      break;
    case '>':
      out.append("&gt;");
      break;
    case '"':
      out.append("&quot;");
      break;
    case '\'':
      out.append("&#39;");
      break;
    default:
      out.push_back(ch);
      break;
    }
  }
  return out;
}

std::string format_double(double value) {
  if (!std::isfinite(value))
    return value != value ? "NaN" : (value > 0 ? "Inf" : "-Inf");
  std::ostringstream oss;
  oss << std::fixed << std::setprecision(6) << value;
  std::string s = oss.str();
  auto pos = s.find('.');
  if (pos != std::string::npos) {
    while (!s.empty() && s.back() == '0')
      s.pop_back();
    if (!s.empty() && s.back() == '.')
      s.pop_back();
  }
  return s.empty() ? "0" : s;
}

std::string format_bool(bool v) { return v ? "true" : "false"; }

std::string algorithm_display_name(calibfit::FittingAlgo algo) {
  switch (algo) {
  case calibfit::FittingAlgo::Linear:
    return u8"直线拟合";
  case calibfit::FittingAlgo::Log:
    return u8"对数拟合";
  case calibfit::FittingAlgo::Exp:
    return u8"指数拟合";
  case calibfit::FittingAlgo::Power:
    return u8"幂函数拟合";
  case calibfit::FittingAlgo::Hill:
    return u8"希尔曲线拟合";
  case calibfit::FittingAlgo::Logist3P:
    return u8"逻辑斯蒂3参数";
  case calibfit::FittingAlgo::Logist4P:
    return u8"逻辑斯蒂4参数";
  case calibfit::FittingAlgo::Logist5P:
    return u8"逻辑斯蒂5参数";
  case calibfit::FittingAlgo::Exp5P:
    return u8"指数5参数";
  case calibfit::FittingAlgo::MMF:
    return u8"四参数增长模型";
  case calibfit::FittingAlgo::Poly:
    return u8"多项式";
  case calibfit::FittingAlgo::MultiLine:
    return u8"分段线性";
  case calibfit::FittingAlgo::SplineCubic:
    return u8"三次样条";
  default:
    return u8"未知算法";
  }
}

std::string status_display_name(ModelHolder::Status st) {
  switch (st) {
  case ModelHolder::Status::Uninitialized:
    return u8"未初始化";
  case ModelHolder::Status::Initialized:
    return u8"已初始化";
  case ModelHolder::Status::Fitted:
    return u8"已拟合";
  case ModelHolder::Status::Error:
    return u8"错误";
  default:
    return u8"未知状态";
  }
}

std::unique_ptr<Message> create_params_message(calibfit::FittingAlgo algo) {
  switch (algo) {
  case calibfit::FittingAlgo::Linear:
    return std::make_unique<fluor::ParamsLinear>();
  case calibfit::FittingAlgo::Log:
    return std::make_unique<fluor::ParamsLog>();
  case calibfit::FittingAlgo::Exp:
    return std::make_unique<fluor::ParamsExp>();
  case calibfit::FittingAlgo::Power:
    return std::make_unique<fluor::ParamsPower>();
  case calibfit::FittingAlgo::Hill:
    return std::make_unique<fluor::ParamsHill>();
  case calibfit::FittingAlgo::Logist3P:
    return std::make_unique<fluor::ParamsLogist3P>();
  case calibfit::FittingAlgo::Logist4P:
    return std::make_unique<fluor::ParamsLogist4P>();
  case calibfit::FittingAlgo::Logist5P:
    return std::make_unique<fluor::ParamsLogist5P>();
  case calibfit::FittingAlgo::Exp5P:
    return std::make_unique<fluor::ParamsExp5P>();
  case calibfit::FittingAlgo::MMF:
    return std::make_unique<fluor::ParamsMMF>();
  case calibfit::FittingAlgo::Poly:
    return std::make_unique<fluor::ParamsPoly>();
  case calibfit::FittingAlgo::MultiLine:
    return std::make_unique<fluor::ParamsMultiLine>();
  case calibfit::FittingAlgo::SplineCubic:
    return std::make_unique<fluor::ParamsSplineCubic>();
  default:
    return nullptr;
  }
}

std::string scalar_to_string(const Message &message,
                             const FieldDescriptor *field,
                             const Reflection *refl, int index) {
  const bool isRepeated = field->is_repeated();
  switch (field->cpp_type()) {
  case FieldDescriptor::CPPTYPE_DOUBLE: {
    double v = isRepeated ? refl->GetRepeatedDouble(message, field, index)
                          : refl->GetDouble(message, field);
    return format_double(v);
  }
  case FieldDescriptor::CPPTYPE_FLOAT: {
    double v = isRepeated ? refl->GetRepeatedFloat(message, field, index)
                          : refl->GetFloat(message, field);
    return format_double(v);
  }
  case FieldDescriptor::CPPTYPE_INT32: {
    int32_t v = isRepeated ? refl->GetRepeatedInt32(message, field, index)
                           : refl->GetInt32(message, field);
    return std::to_string(v);
  }
  case FieldDescriptor::CPPTYPE_INT64: {
    int64_t v = isRepeated ? refl->GetRepeatedInt64(message, field, index)
                           : refl->GetInt64(message, field);
    return std::to_string(v);
  }
  case FieldDescriptor::CPPTYPE_UINT32: {
    uint32_t v = isRepeated ? refl->GetRepeatedUInt32(message, field, index)
                            : refl->GetUInt32(message, field);
    return std::to_string(v);
  }
  case FieldDescriptor::CPPTYPE_UINT64: {
    uint64_t v = isRepeated ? refl->GetRepeatedUInt64(message, field, index)
                            : refl->GetUInt64(message, field);
    return std::to_string(v);
  }
  case FieldDescriptor::CPPTYPE_BOOL: {
    bool v = isRepeated ? refl->GetRepeatedBool(message, field, index)
                        : refl->GetBool(message, field);
    return format_bool(v);
  }
  case FieldDescriptor::CPPTYPE_STRING: {
    std::string v = isRepeated ? refl->GetRepeatedString(message, field, index)
                               : refl->GetString(message, field);
    return v;
  }
  case FieldDescriptor::CPPTYPE_ENUM: {
    const auto *enumVal = isRepeated
                              ? refl->GetRepeatedEnum(message, field, index)
                              : refl->GetEnum(message, field);
    return enumVal ? enumVal->name() : std::string{};
  }
  case FieldDescriptor::CPPTYPE_MESSAGE: {
    return {};
  }
  }
  return {};
}

std::string repeated_scalar_to_string(const Message &message,
                                      const FieldDescriptor *field,
                                      const Reflection *refl) {
  const int count = refl->FieldSize(message, field);
  if (count == 0)
    return "[]";
  std::ostringstream oss;
  oss << "[";
  for (int i = 0; i < count; ++i) {
    if (i > 0)
      oss << ", ";
    oss << scalar_to_string(message, field, refl, i);
  }
  oss << "]";
  return oss.str();
}

std::string render_message_html(const Message &message, int depth = 0) {
  const Descriptor *descriptor = message.GetDescriptor();
  const Reflection *reflection = message.GetReflection();
  if (!descriptor || !reflection)
    return u8"<p>无法读取参数。</p>";

  constexpr const char *kTableStyle =
      "border-collapse:collapse;width:100%;font-size:12px;";
  constexpr const char *kThStyle =
      "background-color:#f5f5f5;padding:4px;text-align:left;border:1px "
      "solid #d0d0d0;";
  constexpr const char *kTdStyle =
      "padding:4px;border:1px solid #d0d0d0;vertical-align:top;";
  constexpr const char *kNestedWrapperStyle = "margin:4px 0 4px 0;";
  constexpr const char *kListStyle = "margin:4px 0 4px 16px;padding-left:16px;";

  std::ostringstream html;
  html << "<table style=\"" << kTableStyle << "\">";
  bool hasRows = false;

  const int fieldCount = descriptor->field_count();
  for (int i = 0; i < fieldCount; ++i) {
    const FieldDescriptor *field = descriptor->field(i);
    if (!field)
      continue;

    if (field->is_repeated()) {
      const int size = reflection->FieldSize(message, field);
      if (size == 0)
        continue;
      hasRows = true;
      html << "<tr><th style=\"" << kThStyle << "\">"
           << html_escape(field->name()) << "</th><td style=\"" << kTdStyle
           << "\">";
      if (field->cpp_type() == FieldDescriptor::CPPTYPE_MESSAGE) {
        html << "<ol style=\"" << kListStyle << "\">";
        for (int idx = 0; idx < size; ++idx) {
          const Message &child =
              reflection->GetRepeatedMessage(message, field, idx);
          html << "<li><div style=\"" << kNestedWrapperStyle << "\">"
               << render_message_html(child, depth + 1) << "</div></li>";
        }
        html << "</ol>";
      } else {
        html << html_escape(
            repeated_scalar_to_string(message, field, reflection));
      }
      html << "</td></tr>";
      continue;
    }

    if (field->cpp_type() == FieldDescriptor::CPPTYPE_MESSAGE) {
      if (!reflection->HasField(message, field))
        continue;
      hasRows = true;
      const Message &child = reflection->GetMessage(message, field);
      html << "<tr><th style=\"" << kThStyle << "\">"
           << html_escape(field->name()) << "</th><td style=\"" << kTdStyle
           << "\"><div style=\"" << kNestedWrapperStyle << "\">"
           << render_message_html(child, depth + 1) << "</div></td></tr>";
      continue;
    }

    hasRows = true;
    std::string value =
        scalar_to_string(message, field, reflection, /*index=*/-1);
    html << "<tr><th style=\"" << kThStyle << "\">"
         << html_escape(field->name()) << "</th><td style=\"" << kTdStyle
         << "\">" << html_escape(value) << "</td></tr>";
  }

  html << "</table>";
  if (!hasRows)
    return u8"<p>无可显示的参数。</p>";
  return html.str();
}

} // namespace

FitModel::FitModel(calibfit::FittingAlgo algo) : m_algo(algo) {
  m_holder.set_algo_type(algo);
}

bool FitModel::fit(const std::vector<double> &x, const std::vector<double> &y) {
  m_lastError.clear();
  if (x.size() != y.size()) {
    m_lastError = u8"输入的 X/Y 数据数量不一致";
    return false;
  }

  const size_t count = x.size();
  const size_t minPts = minPoints();
  const size_t maxPts = maxPoints();
  if (count < minPts) {
    std::ostringstream oss;
    oss << u8"当前样本点数量为 " << count << u8"，至少需要 "
        << minPts << u8" 个";
    m_lastError = oss.str();
    return false;
  }
  if (count > maxPts) {
    std::ostringstream oss;
    oss << u8"当前样本点数量为 " << count << u8"，最多支持 "
        << maxPts << u8" 个";
    m_lastError = oss.str();
    return false;
  }

  if (!m_holder.fit(x.data(), y.data(), count)) {
    m_lastError = u8"拟合失败，数据可能不满足该模型的要求";
    return false;
  }
  return true;
}

double FitModel::predict(double x) const { return m_holder.forward(x); }

double FitModel::inverse(double y) const { return m_holder.inverse(y); }

size_t FitModel::minPoints() const { return m_holder.min_points(); }

size_t FitModel::maxPoints() const { return m_holder.max_points(); }

void FitModel::setSearchRange(double lo, double hi) {
  if (lo >= hi) {
    throw std::invalid_argument("low >= high in setSearchRange");
  }
  m_holder.set_domain(lo, hi);
}

bool FitModel::serialize(ProtoBuffer &out) const {
  size_t outLen = m_holder.serialize(out.data.data(), out.data.size());
  if (outLen == 0)
    return false;
  out.size = outLen;
  return true;
}

bool FitModel::deserialise(const ProtoBuffer &in) {
  return m_holder.deserialize(in.data.data(), in.size);
}

bool FitModel::calculateDeviationR(const std::vector<double> &x,
                                   const std::vector<double> &y,
                                   double &outR) const {
  const std::size_t count = std::min(x.size(), y.size());
  if (count < 2)
    return false;

  struct Sample {
    double observed;
    double predicted;
  };

  std::vector<Sample> samples;
  samples.reserve(count);

  double sumY = 0.0;
  for (std::size_t i = 0; i < count; ++i) {
    const double xi = x[i];
    const double yi = y[i];
    if (!std::isfinite(xi) || !std::isfinite(yi))
      continue;
    const double yHat = predict(xi);
    if (!std::isfinite(yHat))
      continue;
    samples.push_back(Sample{yi, yHat});
    sumY += yi;
  }

  if (samples.size() < 2)
    return false;

  const double meanY = sumY / static_cast<double>(samples.size());
  double sse = 0.0;
  double sst = 0.0;

  for (const auto &sample : samples) {
    const double resid = sample.observed - sample.predicted;
    sse += resid * resid;

    const double dy = sample.observed - meanY;
    sst += dy * dy;
  }

  if (sst <= 0.0 || !std::isfinite(sse) || !std::isfinite(sst))
    return false;

  double r2 = 1.0 - (sse / sst);
  if (!std::isfinite(r2))
    return false;

  if (r2 < 0.0)
    r2 = 0.0;
  if (r2 > 1.0)
    r2 = 1.0;

  outR = std::sqrt(r2);
  return std::isfinite(outR);
}

std::string FitModel::toString() const {
  // 1) 生成并反序列化参数 message
  auto paramsMessage = create_params_message(m_algo);
  ProtoBuffer buffer;
  const size_t written =
      m_holder.serialize(buffer.data.data(), buffer.data.size());
  buffer.size = written;

  auto fallback_text = [&]() -> std::string {
    char fb[1024];
    size_t len = m_holder.to_string(fb, sizeof(fb));
    return len ? std::string(fb, len) : "Error: Unable to format model";
  };

  if (!paramsMessage && written == 0) {
    return fallback_text();
  }
  if (paramsMessage && buffer.size > 0) {
    if (!paramsMessage->ParseFromArray(buffer.data.data(),
                                       static_cast<int>(buffer.size))) {
      return fallback_text();
    }
  } else if (!paramsMessage) {
    return fallback_text();
  }

  // 2) 取 domain
  double domainLow = std::numeric_limits<double>::quiet_NaN();
  double domainHigh = std::numeric_limits<double>::quiet_NaN();
  m_holder.get_domain(domainLow, domainHigh);
  const bool hasDomain = std::isfinite(domainLow) &&
                         std::isfinite(domainHigh) && domainLow < domainHigh;

  // 3) 英文算法名（不改外部接口，局部映射）
  auto english_algo_name = [&](calibfit::FittingAlgo algo) -> const char * {
    using A = calibfit::FittingAlgo;
    switch (algo) {
    case A::Linear:
      return "Linear";
    case A::Log:
      return "Logarithmic";
    case A::Exp:
      return "Exponential";
    case A::Power:
      return "Power";
    case A::Hill:
      return "Hill";
    case A::Logist3P:
      return "Logistic-3P";
    case A::Logist4P:
      return "Logistic-4P";
    case A::Logist5P:
      return "Logistic-5P";
    case A::Exp5P:
      return "Exp-5P";
    case A::MMF:
      return "MMF";
    case A::Poly:
      return "Polynomial";
    case A::MultiLine:
      return "Multi-Line";
    case A::SplineCubic:
      return "Spline-Cubic";
    default:
      return "Unknown";
    }
  };

  // 4) 反射句柄
  const google::protobuf::Descriptor *descriptor =
      paramsMessage->GetDescriptor();
  const google::protobuf::Reflection *reflection =
      paramsMessage->GetReflection();

  // 5) 小工具
  auto ends_with = [](const std::string &s, const std::string &suf) {
    return s.size() >= suf.size() &&
           s.compare(s.size() - suf.size(), suf.size(), suf) == 0;
  };
  const std::string fullName =
      descriptor ? descriptor->full_name() : std::string();

  auto get_repeated_message_field = [&](const google::protobuf::Message &msg)
      -> const google::protobuf::FieldDescriptor * {
    const auto *d = msg.GetDescriptor();
    for (int i = 0; i < d->field_count(); ++i) {
      const auto *f = d->field(i);
      if (f && f->is_repeated() &&
          f->cpp_type() == google::protobuf::FieldDescriptor::CPPTYPE_MESSAGE)
        return f;
    }
    return nullptr;
  };

  auto get_double_by_names = [&](const google::protobuf::Message &m,
                                 std::initializer_list<const char *> names,
                                 bool *ok = nullptr) -> double {
    if (ok)
      *ok = false;
    const auto *d = m.GetDescriptor();
    const auto *r = m.GetReflection();
    for (auto *n : names) {
      if (const auto *f = d->FindFieldByName(n)) {
        switch (f->cpp_type()) {
        case google::protobuf::FieldDescriptor::CPPTYPE_DOUBLE:
          if (ok)
            *ok = true;
          return r->GetDouble(m, f);
        case google::protobuf::FieldDescriptor::CPPTYPE_FLOAT:
          if (ok)
            *ok = true;
          return static_cast<double>(r->GetFloat(m, f));
        case google::protobuf::FieldDescriptor::CPPTYPE_INT32:
          if (ok)
            *ok = true;
          return static_cast<double>(r->GetInt32(m, f));
        case google::protobuf::FieldDescriptor::CPPTYPE_INT64:
          if (ok)
            *ok = true;
          return static_cast<double>(r->GetInt64(m, f));
        case google::protobuf::FieldDescriptor::CPPTYPE_UINT32:
          if (ok)
            *ok = true;
          return static_cast<double>(r->GetUInt32(m, f));
        case google::protobuf::FieldDescriptor::CPPTYPE_UINT64:
          if (ok)
            *ok = true;
          return static_cast<double>(r->GetUInt64(m, f));
        default:
          break;
        }
      }
    }
    return std::numeric_limits<double>::quiet_NaN();
  };

  auto get_repeated_double = [&](const google::protobuf::Message &m,
                                 const char *fieldName,
                                 std::vector<double> *out) -> bool {
    const auto *d = m.GetDescriptor();
    const auto *r = m.GetReflection();
    if (const auto *f = d->FindFieldByName(fieldName)) {
      if (f->is_repeated()) {
        const int n = r->FieldSize(m, f);
        out->reserve(n);
        for (int i = 0; i < n; ++i) {
          double v = std::numeric_limits<double>::quiet_NaN();
          switch (f->cpp_type()) {
          case google::protobuf::FieldDescriptor::CPPTYPE_DOUBLE:
            v = r->GetRepeatedDouble(m, f, i);
            break;
          case google::protobuf::FieldDescriptor::CPPTYPE_FLOAT:
            v = static_cast<double>(r->GetRepeatedFloat(m, f, i));
            break;
          case google::protobuf::FieldDescriptor::CPPTYPE_INT32:
            v = static_cast<double>(r->GetRepeatedInt32(m, f, i));
            break;
          case google::protobuf::FieldDescriptor::CPPTYPE_INT64:
            v = static_cast<double>(r->GetRepeatedInt64(m, f, i));
            break;
          case google::protobuf::FieldDescriptor::CPPTYPE_UINT32:
            v = static_cast<double>(r->GetRepeatedUInt32(m, f, i));
            break;
          case google::protobuf::FieldDescriptor::CPPTYPE_UINT64:
            v = static_cast<double>(r->GetRepeatedUInt64(m, f, i));
            break;
          default:
            break;
          }
          out->push_back(v);
        }
        return true;
      }
    }
    return false;
  };

  // 6) 拼装极简 HTML（16px，不加粗）
  std::ostringstream html;
  html <<
      R"(<div style="
  font: 16px/1.45 Segoe UI, -apple-system, Arial, sans-serif;
  color:#111;
  background:#fff;
  border:1px solid #e5e7eb;
  border-radius:10px;
  padding:10px 14px;
  box-sizing:border-box;
  white-space:nowrap;
">)";

  // 第一行：Algorithm [low,high]（英文、不加粗）
  html << "<div style='margin-bottom:6px;'>" << english_algo_name(m_algo) << " "
       << (hasDomain ? ("[" + format_double(domainLow) + ", " +
                        format_double(domainHigh) + "]")
                     : "[Not set]")
       << "</div>\n";

  // ========== Poly：degree + a0..aN ==========
  if (ends_with(fullName, "ParamsPoly")) {
    std::vector<double> coeffs;
    bool have = get_repeated_double(*paramsMessage, "coeffs", &coeffs) ||
                get_repeated_double(*paramsMessage, "a", &coeffs);

    if (!have) {
      // 尝试收集 a0,a1,... 字段
      std::vector<std::pair<int, double>> items;
      for (int i = 0; i < descriptor->field_count(); ++i) {
        const auto *f = descriptor->field(i);
        if (!f || f->is_repeated() ||
            f->cpp_type() == google::protobuf::FieldDescriptor::CPPTYPE_MESSAGE)
          continue;
        const std::string nm = f->name();
        if (nm.size() > 1 && nm[0] == 'a') {
          try {
            int idx = std::stoi(nm.substr(1));
            double v = get_double_by_names(*paramsMessage, {nm.c_str()});
            items.emplace_back(idx, v);
          } catch (...) {
          }
        }
      }
      std::sort(items.begin(), items.end());
      coeffs.reserve(items.size());
      for (auto &p : items)
        coeffs.push_back(p.second);
      have = !items.empty();
    }

    html << "<div>degree=" << static_cast<int>(coeffs.size()) << "</div>\n";
    for (size_t i = 0; i < coeffs.size(); ++i) {
      html << "<div>a" << i << "=" << html_escape(format_double(coeffs[i]))
           << "</div>\n";
    }
  }
  // ========== MultiLine / SplineCubic：segments + segi[l,r]:a=,b= ==========
  else if (ends_with(fullName, "ParamsMultiLine") ||
           ends_with(fullName, "ParamsSplineCubic")) {

    const auto *segField = get_repeated_message_field(*paramsMessage);
    const int segN =
        segField ? reflection->FieldSize(*paramsMessage, segField) : 0;
    html << "<div>segments=" << segN << "</div>\n";

    struct SegView {
      bool okL = false, okR = false, okDX = false, okA = false, okB = false;
      double L = std::numeric_limits<double>::quiet_NaN();
      double R = std::numeric_limits<double>::quiet_NaN();
      double DX = std::numeric_limits<double>::quiet_NaN();
      double A = std::numeric_limits<double>::quiet_NaN();
      double B = std::numeric_limits<double>::quiet_NaN();
    };
    std::vector<SegView> segs(segN);

    // 先读每段的字段
    for (int i = 0; i < segN; ++i) {
      const auto &seg =
          reflection->GetRepeatedMessage(*paramsMessage, segField, i);

      // 更宽松的名字集合（左/右/长度）
      segs[i].L = get_double_by_names(seg,
                                      {"x1", "xl", "x_low", "x_begin", "left",
                                       "x0", "x", "knot", "t", "xi", "left_x",
                                       "lo", "begin", "min", "l"},
                                      &segs[i].okL);
      segs[i].R =
          get_double_by_names(seg,
                              {"x2", "xr", "x_high", "x_end", "right", "x1",
                               "right_x", "hi", "end", "max", "r"},
                              &segs[i].okR);
      segs[i].DX = get_double_by_names(
          seg, {"dx", "width", "len", "length", "delta", "span"},
          &segs[i].okDX);

      // 线性形式参数（兼容 slope/intercept 命名）
      segs[i].A = get_double_by_names(seg, {"a", "k", "slope"}, &segs[i].okA);
      segs[i].B =
          get_double_by_names(seg, {"b", "bias", "intercept"}, &segs[i].okB);

      // 如果没有 R 但有 DX，可用 R = L + DX 推出
      if (!segs[i].okR && segs[i].okL && segs[i].okDX) {
        segs[i].R = segs[i].L + segs[i].DX;
        segs[i].okR = std::isfinite(segs[i].R);
      }
    }

    // 用下一段的 L 补当前段的 R（样条常见结构）
    for (int i = 0; i < segN - 1; ++i) {
      if (!segs[i].okR && segs[i + 1].okL) {
        segs[i].R = segs[i + 1].L;
        segs[i].okR = true;
      }
    }
    // 最后一段：仍缺 R 时用 domainHigh
    if (segN > 0 && !segs.back().okR && hasDomain) {
      segs.back().R = domainHigh;
      segs.back().okR = std::isfinite(segs.back().R);
    }

    // 输出
    for (int i = 0; i < segN; ++i) {
      const std::string sL = segs[i].okL ? format_double(segs[i].L) : "?";
      const std::string sR = segs[i].okR ? format_double(segs[i].R) : "?";
      const std::string sA = segs[i].okA ? format_double(segs[i].A) : "?";
      const std::string sB = segs[i].okB ? format_double(segs[i].B) : "?";
      html << "<div>seg" << i << "[" << sL << "," << sR
           << "]:a=" << html_escape(sA) << ",b=" << html_escape(sB)
           << "</div>\n";
    }
  }
  // ========== 其它：按字段顺序 name=value ==========
  else {
    for (int i = 0; i < descriptor->field_count(); ++i) {
      const auto *f = descriptor->field(i);
      if (!f || f->is_repeated())
        continue;

      std::string val;
      switch (f->cpp_type()) {
      case google::protobuf::FieldDescriptor::CPPTYPE_DOUBLE:
        val = format_double(reflection->GetDouble(*paramsMessage, f));
        break;
      case google::protobuf::FieldDescriptor::CPPTYPE_FLOAT:
        val = format_double(
            static_cast<double>(reflection->GetFloat(*paramsMessage, f)));
        break;
      case google::protobuf::FieldDescriptor::CPPTYPE_INT32:
        val = std::to_string(reflection->GetInt32(*paramsMessage, f));
        break;
      case google::protobuf::FieldDescriptor::CPPTYPE_INT64:
        val = std::to_string(
            static_cast<long long>(reflection->GetInt64(*paramsMessage, f)));
        break;
      case google::protobuf::FieldDescriptor::CPPTYPE_UINT32:
        val = std::to_string(reflection->GetUInt32(*paramsMessage, f));
        break;
      case google::protobuf::FieldDescriptor::CPPTYPE_UINT64:
        val = std::to_string(static_cast<unsigned long long>(
            reflection->GetUInt64(*paramsMessage, f)));
        break;
      case google::protobuf::FieldDescriptor::CPPTYPE_BOOL:
        val = reflection->GetBool(*paramsMessage, f) ? "true" : "false";
        break;
      case google::protobuf::FieldDescriptor::CPPTYPE_STRING:
        val = html_escape(reflection->GetString(*paramsMessage, f));
        break;
      case google::protobuf::FieldDescriptor::CPPTYPE_ENUM: {
        const auto *ev = f->enum_type()->FindValueByNumber(
            reflection->GetEnumValue(*paramsMessage, f));
        val = ev ? ev->name() : std::string();
        break;
      }
      default:
        continue;
      }
      html << "<div>" << f->name() << "=" << html_escape(val) << "</div>\n";
    }
  }

  html << "</div>";
  return html.str();
}

std::shared_ptr<FitModel> create(calibfit::FittingAlgo algo) {
  return std::make_shared<FitModel>(algo);
}

} // namespace calibfit

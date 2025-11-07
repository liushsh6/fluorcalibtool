#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "FittingEnumDef.hpp"
#include "ICalibModel.hpp"
#include "ModelFactory.hpp"
#include "fitting.pb.h"

#if !defined(PB_PROTO_HEADER_VERSION)
// ---------------- PC（protobuf, 允许堆内存） ----------------
#include <google/protobuf/descriptor.h>
#include <google/protobuf/message.h>
#include <google/protobuf/reflection.h>

namespace calibfit {

class PcModelAdapter {
public:
  using ProtoFitting = fluor::Fitting;

  PcModelAdapter() = default;

  // NOTE: 先默认构造，再用 ICalibModel::deserialize(bytes) 注入参数
  bool create(FittingAlgo algo, std::vector<uint8_t> calibPara) {
    m_algo = algo;
    m_model.reset();
    if (!ModelFactory::create_unique(m_model, algo))
      return false;
    if (calibPara.empty())
      return true;
    return m_model->deserialize(calibPara.data(), calibPara.size());
  }

  // 从 Proto 读取：通过 reflection 取 oneof(params) 里实际消息 → 序列化成字节 →
  // model->deserialize(bytes)
  bool createFromProto(const ProtoFitting &pf) {
    m_algo = static_cast<FittingAlgo>(pf.method());
    m_model.reset();
    if (!ModelFactory::create_unique(m_model, m_algo))
      return false;

    // 反射定位 oneof "params" 的当前字段
    const auto *desc = pf.GetDescriptor();
    const auto *refl = pf.GetReflection();
    const auto *one = desc->FindOneofByName("params");
    if (!one)
      return false;
    const auto *fld = refl->GetOneofFieldDescriptor(pf, one);
    if (!fld)
      return false;
    if (fld->cpp_type() != google::protobuf::FieldDescriptor::CPPTYPE_MESSAGE)
      return false;

    const google::protobuf::Message &msg = refl->GetMessage(pf, fld);
    const int need = static_cast<int>(msg.ByteSizeLong());
    if (need <= 0)
      return false;

    std::vector<uint8_t> blob(need);
    if (!msg.SerializeToArray(blob.data(), need))
      return false;
    if (!m_model->deserialize(blob.data(), blob.size()))
      return false;
    setDomain(pf.linemin(), pf.linemax());
    return true;
  }

  // 写回 Proto：model->serialize(bytes) → 解析到对应 oneof 字段（按 algo
  // 选择字段名）
  bool toProto(ProtoFitting &pf) const {
    if (!m_model)
      return false;

    // 1) 拿“参数字节”
    std::vector<uint8_t> blob;
    if (!serialize(blob))
      return false;

    // 2) 选字段名（仅一次性小表，不是“模型注册”）
    const char *field = field_name_for_algo(m_algo);
    if (!field)
      return false;

    // 3) 反射：找到 oneof(params) 下名为 field 的子消息，ParseFromArray
    const auto *desc = pf.GetDescriptor();
    const auto *refl = pf.GetReflection();
    const auto *one = desc->FindOneofByName("params");
    if (!one)
      return false;

    const auto *fld = desc->FindFieldByName(field);
    if (!fld || fld->containing_oneof() != one)
      return false;
    if (fld->cpp_type() != google::protobuf::FieldDescriptor::CPPTYPE_MESSAGE)
      return false;

    pf.Clear(); // 清空旧 oneof
    pf.set_method(static_cast<int>(m_algo));
    pf.set_linemin(static_cast<float>(m_dom_lo));
    pf.set_linemax(static_cast<float>(m_dom_hi));
    google::protobuf::Message *sub = refl->MutableMessage(&pf, fld);
    return sub->ParseFromArray(blob.data(), static_cast<int>(blob.size()));
  }

  bool fit(FittingAlgo algo, const std::vector<double> &x,
           const std::vector<double> &y) {
    if (x.size() != y.size() || x.empty())
      return false;
    if (!m_model || m_algo != algo) {
      m_model.reset();
      if (!ModelFactory::create_unique(m_model, algo))
        return false;
      m_algo = algo;
    }
    m_x = x;
    m_y = y;
    return m_model->fit(x.data(), y.data(), x.size());
  }

  bool serialize(std::vector<uint8_t> &outBytes) const {
    if (!m_model)
      return false;
    outBytes.assign(Limits::max_proto_bytes, 0u);
    size_t written = 0;
    if (!m_model->serialize(outBytes.data(), outBytes.size(), &written))
      return false;
    outBytes.resize(written);
    return true;
  }

  // NOTE: 这是“修改状态”的操作，必须是非 const
  bool deserialize(const std::vector<uint8_t> &inBytes) {
    if (!m_model)
      return false;
    return m_model->deserialize(inBytes.data(), inBytes.size());
  }

  void setDomain(double x_min, double x_max) {
    if (m_model)
      m_model->set_linear_domain(x_min, x_max);
    m_dom_lo = x_min;
    m_dom_hi = x_max;
  }
  void getDomain(double &x_min, double &x_max) const {
    x_min = m_dom_lo;
    x_max = m_dom_hi;
  }

  double forward(double x) const {
    return m_model ? m_model->forward(x) : std::nan("");
  }
  double inverse(double y) const {
    return m_model ? m_model->inverse(y) : std::nan("");
  }

  void setPoint(const std::vector<double> &x, const std::vector<double> &y) {
    m_x = x;
    m_y = y;
  }

  double calculate_deviation_r() const {
    if (!m_model || m_x.size() != m_y.size() || m_x.size() < 2)
      return std::nan("");
    double R = std::nan("");

    if (!m_model->calculateDeviationR(m_x.data(), m_y.data(), m_x.size(), R))
      return std::nan("");
    return R;
  }

  std::string toString() const {
    if (!m_model)
      return {};
    std::string s;
    s.resize(1024);
    if (!m_model->to_chars(s.data(), s.size())) {
      std::vector<char> buf(4096, '\0');
      if (!m_model->to_chars(buf.data(), buf.size()))
        return {};
      return std::string(buf.data());
    }
    s.resize(std::strlen(s.c_str()));
    return s;
  }

private:
  // 仅负责映射“算法 → oneof 字段名”，不是“模型注册”（不涉及类型/构造）
  static const char *field_name_for_algo(FittingAlgo a) {
    switch (a) {
    case FittingAlgo::Linear:
      return "linear";
    case FittingAlgo::Log:
      return "log";
    case FittingAlgo::Exp:
      return "exp";
    case FittingAlgo::Power:
      return "power";
    case FittingAlgo::Hill:
      return "hill";
    case FittingAlgo::Logist3P:
      return "logist3p";
    case FittingAlgo::Logist4P:
      return "logist4p";
    case FittingAlgo::Logist5P:
      return "logist5p";
    case FittingAlgo::Exp5P:
      return "exp5p";
    case FittingAlgo::MMF:
      return "mmf";
    case FittingAlgo::Poly:
      return "poly";
    case FittingAlgo::MultiLine:
      return "multiline";
    case FittingAlgo::SplineCubic:
      return "spline";
    default:
      return nullptr;
    }
  }

private:
  FittingAlgo m_algo = FittingAlgo::Linear;
  std::unique_ptr<ICalibModel> m_model;
  std::vector<double> m_x, m_y;
  double m_dom_lo = 0.0, m_dom_hi = 0.0;
};

} // namespace calibfit

#else
// ---------------- MCU（nanopb, 零堆内存） ----------------
extern "C" {
#include "pb.h"
#include "pb_decode.h"
#include "pb_encode.h"
}

namespace calibfit {

class McuModelAdapter {
public:
  using ProtoFitting = fluor_Fitting;

  McuModelAdapter() : m_model(nullptr) {}

  // 先默认构造，再用 ICalibModel::deserialize 注入字节
  bool create(FittingAlgo algo, const uint8_t *bytes, std::size_t n) {
    m_algo = algo;
    m_model = nullptr;
    if (!ModelFactory::create_inplace(m_storage, m_model, algo))
      return false;
    if (bytes && n)
      return m_model->deserialize(bytes, n);
    return true;
  }

  // 从 nanopb Fitting(oneof) 读取：把 union 的具体 ParamsXxx pb_encode
  // 成“参数字节” → model->deserialize
  bool createFromProto(const ProtoFitting &pf) {
    m_algo = static_cast<FittingAlgo>(pf.method);
    m_model = nullptr;
    if (!ModelFactory::create_inplace(m_storage, m_model, m_algo))
      return false;

    uint8_t buf[Limits::max_proto_bytes]{};
    pb_ostream_t os = pb_ostream_from_buffer(buf, sizeof(buf));

    const pb_field_t *fields = nullptr;
    const void *src = nullptr;
    switch (pf.which_params) {
    case fluor_Fitting_linear_tag:
      fields = fluor_ParamsLinear_fields;
      src = &pf.params.linear;
      break;
    case fluor_Fitting_log_tag:
      fields = fluor_ParamsLog_fields;
      src = &pf.params.log;
      break;
    case fluor_Fitting_exp_tag:
      fields = fluor_ParamsExp_fields;
      src = &pf.params.exp;
      break;
    case fluor_Fitting_power_tag:
      fields = fluor_ParamsPower_fields;
      src = &pf.params.power;
      break;
    case fluor_Fitting_hill_tag:
      fields = fluor_ParamsHill_fields;
      src = &pf.params.hill;
      break;
    case fluor_Fitting_logist3p_tag:
      fields = fluor_ParamsLogist3P_fields;
      src = &pf.params.logist3p;
      break;
    case fluor_Fitting_logist4p_tag:
      fields = fluor_ParamsLogist4P_fields;
      src = &pf.params.logist4p;
      break;
    case fluor_Fitting_logist5p_tag:
      fields = fluor_ParamsLogist5P_fields;
      src = &pf.params.logist5p;
      break;
    case fluor_Fitting_exp5p_tag:
      fields = fluor_ParamsExp5P_fields;
      src = &pf.params.exp5p;
      break;
    case fluor_Fitting_mmf_tag:
      fields = fluor_ParamsMMF_fields;
      src = &pf.params.mmf;
      break;
    case fluor_Fitting_poly_tag:
      fields = fluor_ParamsPoly_fields;
      src = &pf.params.poly;
      break;
    case fluor_Fitting_multiline_tag:
      fields = fluor_ParamsMultiLine_fields;
      src = &pf.params.multiline;
      break;
    case fluor_Fitting_spline_tag:
      fields = fluor_ParamsSplineCubic_fields;
      src = &pf.params.spline;
      break;
    default:
      return false;
    }
    if (!pb_encode(&os, fields, src))
      return false;
    if (!m_model->deserialize(buf, os.bytes_written))
      return false;
    setDomain(pf.linemin, pf.linemax);
    return true;
  }

  // 写回 nanopb Fitting：model->serialize(bytes) → pb_decode 到对应 ParamsXxx →
  // 填 which_params
  bool toProto(ProtoFitting &pf) const {
    if (!m_model)
      return false;

    uint8_t buf[Limits::max_proto_bytes]{};
    size_t written = 0;
    if (!m_model->serialize(buf, sizeof(buf), &written))
      return false;

    std::memset(&pf, 0, sizeof(pf));
    pf.method = static_cast<int32_t>(m_algo);
    pf.linemin = static_cast<float>(m_dom_lo);
    pf.linemax = static_cast<float>(m_dom_hi);

    pb_istream_t is = pb_istream_from_buffer(buf, written);
    const pb_field_t *fields = nullptr;
    void *dst = nullptr;

    switch (m_algo) {
    case FittingAlgo::Linear:
      fields = fluor_ParamsLinear_fields;
      dst = &pf.params.linear;
      pf.which_params = fluor_Fitting_linear_tag;
      break;
    case FittingAlgo::Log:
      fields = fluor_ParamsLog_fields;
      dst = &pf.params.log;
      pf.which_params = fluor_Fitting_log_tag;
      break;
    case FittingAlgo::Exp:
      fields = fluor_ParamsExp_fields;
      dst = &pf.params.exp;
      pf.which_params = fluor_Fitting_exp_tag;
      break;
    case FittingAlgo::Power:
      fields = fluor_ParamsPower_fields;
      dst = &pf.params.power;
      pf.which_params = fluor_Fitting_power_tag;
      break;
    case FittingAlgo::Hill:
      fields = fluor_ParamsHill_fields;
      dst = &pf.params.hill;
      pf.which_params = fluor_Fitting_hill_tag;
      break;
    case FittingAlgo::Logist3P:
      fields = fluor_ParamsLogist3P_fields;
      dst = &pf.params.logist3p;
      pf.which_params = fluor_Fitting_logist3p_tag;
      break;
    case FittingAlgo::Logist4P:
      fields = fluor_ParamsLogist4P_fields;
      dst = &pf.params.logist4p;
      pf.which_params = fluor_Fitting_logist4p_tag;
      break;
    case FittingAlgo::Logist5P:
      fields = fluor_ParamsLogist5P_fields;
      dst = &pf.params.logist5p;
      pf.which_params = fluor_Fitting_logist5p_tag;
      break;
    case FittingAlgo::Exp5P:
      fields = fluor_ParamsExp5P_fields;
      dst = &pf.params.exp5p;
      pf.which_params = fluor_Fitting_exp5p_tag;
      break;
    case FittingAlgo::MMF:
      fields = fluor_ParamsMMF_fields;
      dst = &pf.params.mmf;
      pf.which_params = fluor_Fitting_mmf_tag;
      break;
    case FittingAlgo::Poly:
      fields = fluor_ParamsPoly_fields;
      dst = &pf.params.poly;
      pf.which_params = fluor_Fitting_poly_tag;
      break;
    case FittingAlgo::MultiLine:
      fields = fluor_ParamsMultiLine_fields;
      dst = &pf.params.multiline;
      pf.which_params = fluor_Fitting_multiline_tag;
      break;
    case FittingAlgo::SplineCubic:
      fields = fluor_ParamsSplineCubic_fields;
      dst = &pf.params.spline;
      pf.which_params = fluor_Fitting_spline_tag;
      break;
    default:
      return false;
    }
    return pb_decode(&is, fields, dst);
  }

  // 拟合时不复制数据：x/y 为 double 数组的字节视图
  bool fit(FittingAlgo algo, const uint8_t *x, const uint8_t *y,
           std::size_t n) {
    if (!x || !y || n == 0)
      return false;
    if (!m_model || m_algo != algo) {
      m_model = nullptr;
      if (!ModelFactory::create_inplace(m_storage, m_model, algo))
        return false;
      m_algo = algo;
    }
    const double *xd = reinterpret_cast<const double *>(x);
    const double *yd = reinterpret_cast<const double *>(y);
    m_x = xd;
    m_y = yd;
    m_n = n; // 视图，不拷贝
    return m_model->fit(xd, yd, n);
  }

  bool serialize(uint8_t *bytes, std::size_t n) const {
    if (!m_model || !bytes || n == 0)
      return false;
    size_t written = 0;
    return m_model->serialize(bytes, n, &written);
  }

  bool deserialize(const uint8_t *bytes, std::size_t n) {
    if (!m_model)
      return false;
    return m_model->deserialize(bytes, n);
  }

  void setDomain(double x_min, double x_max) {
    if (m_model)
      m_model->set_linear_domain(x_min, x_max);
    m_dom_lo = x_min;
    m_dom_hi = x_max;
  }
  void getDomain(double &x_min, double &x_max) const {
    x_min = m_dom_lo;
    x_max = m_dom_hi;
  }

  double forward(double x) const {
    return m_model ? m_model->forward(x) : std::nan("");
  }
  double inverse(double y) const {
    return m_model ? m_model->inverse(y) : std::nan("");
  }

  void setPoint(const uint8_t *x, const uint8_t *y, std::size_t n) {
    m_x = reinterpret_cast<const double *>(x);
    m_y = reinterpret_cast<const double *>(y);
    m_n = n;
  }

  double calculate_deviation_r() const {
    if (!m_model || !m_x || !m_y || m_n < 2)
      return std::nan("");
    double R = std::nan("");
    if (!m_model->calculateDeviationR(m_x, m_y, m_n, R))
      return std::nan("");
    return R;
  }

private:
  FittingAlgo m_algo = FittingAlgo::Linear;
  typename ModelFactory::Storage m_storage{};
  ICalibModel *m_model = nullptr;

  const double *m_x = nullptr;
  const double *m_y = nullptr;
  std::size_t m_n = 0;

  double m_dom_lo = 0.0, m_dom_hi = 0.0;
};

} // namespace calibfit
#endif

#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <limits>
#include <string>
#include <vector>

#include "../core/Domain.hpp"
#include "../core/Validation.hpp"
#include "../iface/FittingEnumDef.hpp"
#include "../iface/ICalibModel.hpp"
#include "../iface/ModelFactory.hpp"
#include "FitResultCodec.hpp"
#include "fitting.pb.h"

#ifdef GetMessage
#undef GetMessage
#endif

namespace calibfit {

// ------------------------------------------------------------
// 共用基类：不关心“如何创建模型”和“Proto 桥接”，只做：
// - 维护 algo / 域
// - 提供 forward/inverse
// - 统一 toString()
// - 统一 calculate_deviation_r()（通过派生类提供的 points 视图）
// - 持有非拥有型 ICalibModel*（由派生类管理其生命周期）
// ------------------------------------------------------------
class ModelAdapterBase {
public:
  ModelAdapterBase() = default;
  virtual ~ModelAdapterBase() = default;

  FittingAlgo algo() const { return m_algo; }

  // 线性工作域
  void setDomain(double x_min, double x_max) {
    // The domain is persisted as protobuf float; reject invalid or
    // unrepresentable doubles before touching an accepted calibration.
    if (!valid_wire_domain(x_min, x_max)) return;
    if (m_model)
      m_model->set_linear_domain(x_min, x_max);
    m_dom_lo = x_min;
    m_dom_hi = x_max;
    m_domain_explicit = true;
  }
  void getDomain(double &x_min, double &x_max) const {
    x_min = m_dom_lo;
    x_max = m_dom_hi;
  }

  // 计算/评估
  double forward(double x) const {
    return m_model ? m_model->forward(x) : std::nan("");
  }
  double inverse(double y) const {
    return m_model ? m_model->inverse(y) : std::nan("");
  }

  // 统一计算 R（派生类只需实现 points_view 提供 x/y/n 三元组）
  double calculate_deviation_r() const {
    if (!m_model)
      return std::nan("");
    const double *x = nullptr, *y = nullptr;
    std::size_t n = 0;
    if (!points_view(x, y, n) || !x || !y || n < 2)
      return std::nan("");
    double R = std::nan("");
    if (!m_model->calculateDeviationR(x, y, n, R))
      return std::nan("");
    return R;
  }

  // 可视文本
  std::string toString() const {
    if (!m_model)
      return {};
#if !defined(PB_PROTO_HEADER_VERSION)
    // PC：先尝试小缓冲，再扩大
    std::string s;
    s.resize(1024);
    char *buf = &s[0];
    if (!m_model->to_chars(buf, s.size())) {
      std::vector<char> buf(4096, '\0');
      if (!m_model->to_chars(buf.data(), buf.size()))
        return {};
      return std::string(buf.data());
    }
    s.resize(std::strlen(s.c_str()));
    return s;
#else
    // MCU：为了零堆内存，禁用文本导出（返回空）。
    return std::string();
#endif
  }

protected:
  static bool valid_wire_domain(double low, double high) {
    return core::Domain{low,high}.representable_as_float();
  }

  // 由派生类调用：设置当前模型指针和算法类型
  void set_model(ICalibModel *p, FittingAlgo a) {
    m_model = p;
    m_algo = a;
    if (m_model)
      m_model->set_linear_domain(m_dom_lo, m_dom_hi);
  }

  // 由派生类实现：提供 (x,y,n) 视图（不拷贝）
  virtual bool points_view(const double *&x, const double *&y,
                           std::size_t &n) const = 0;

protected:
  FittingAlgo m_algo = FittingAlgo::Linear;
  ICalibModel *m_model = nullptr; // 非拥有型
  double m_dom_lo = 0.0, m_dom_hi = 0.0;
  // False until the client explicitly sets a UI/measurement domain.
  // Otherwise each successful fit derives the current range from samples.
  bool m_domain_explicit = false;
};

} // namespace calibfit

#if !defined(PB_PROTO_HEADER_VERSION)
// ---------------- PC（protobuf, 允许堆内存） ----------------
#include <google/protobuf/descriptor.h>
#include <google/protobuf/message.h>
#include <google/protobuf/reflection.h>

namespace calibfit {

class PcModelAdapter : public ModelAdapterBase {
public:
  using ProtoFitting = fluor::Fitting;

  PcModelAdapter() = default;

  // NOTE: 先默认构造，再用 ICalibModel::deserialize(bytes) 注入参数
  bool create(FittingAlgo algo, std::vector<uint8_t> calibPara) {
    std::unique_ptr<ICalibModel> candidate;
    if (!ModelFactory::create_unique(candidate, algo)) return false;
    if (!calibPara.empty() &&
        !candidate->deserialize(calibPara.data(), calibPara.size())) return false;
    m_model_ptr = std::move(candidate);
    set_model(m_model_ptr.get(), algo);
    // Coefficient-only loads contain no associated calibration samples.
    m_x.clear();
    m_y.clear();
    return true;
  }

  // 从 Proto 读取：通过 reflection 取 oneof(params) 里实际消息 → 序列化成字节 →
  // model->deserialize(bytes)
  bool createFromProto(const ProtoFitting &pf) {
    core::FitResult verified;
    if (!codec::decode_fit_result(pf,verified)) return false;
    const FittingAlgo algo=static_cast<FittingAlgo>(pf.method());
    const char* expected=field_name_for_algo(algo);
    if (!expected || !std::isfinite(pf.linemin()) ||
        !std::isfinite(pf.linemax()) || pf.linemin()>pf.linemax()) return false;

    const auto* desc=pf.GetDescriptor();
    const auto* refl=pf.GetReflection();
    const auto* one=desc->FindOneofByName("params");
    if (!one) return false;
    const auto* fld=refl->GetOneofFieldDescriptor(pf,one);
    if (!fld || fld->name()!=expected ||
        fld->cpp_type()!=google::protobuf::FieldDescriptor::CPPTYPE_MESSAGE)
      return false;
    const auto& submsg=refl->GetMessage(pf,fld);
    const std::string blob=submsg.SerializeAsString();
    if (blob.empty() && submsg.ByteSizeLong()>0) return false;

    std::unique_ptr<ICalibModel> candidate;
    if (!ModelFactory::create_unique(candidate,algo) ||
        !candidate->deserialize(reinterpret_cast<const uint8_t*>(blob.data()),
                                blob.size())) return false;

    m_model_ptr=std::move(candidate);
    set_model(m_model_ptr.get(),algo);
    setDomain(pf.linemin(),pf.linemax());
    m_x.clear();
    m_y.clear();
    return true;
  }

  // 写回 Proto：model->serialize(bytes) → 解析到对应 oneof 字段（按 algo
  // 选择字段名）
  bool toProto(ProtoFitting &pf) const {
    if (!m_model)
      return false;

    // 1) 参数字节
    std::vector<uint8_t> blob;
    if (!serialize(blob))
      return false;

    // 2) 字段名（仅一次性小表，不是“模型注册”）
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
    if (!fld || fld->containing_oneof() != one ||
        fld->cpp_type() != google::protobuf::FieldDescriptor::CPPTYPE_MESSAGE)
      return false;

    pf.Clear();
    pf.set_method(static_cast<int32_t>(m_algo));
    pf.set_linemin(static_cast<float>(m_dom_lo));
    pf.set_linemax(static_cast<float>(m_dom_hi));

    google::protobuf::Message *sub = refl->MutableMessage(&pf, fld);
    if (!sub)
      return false;
    return sub->ParseFromArray(blob.data(), static_cast<int>(blob.size()));
  }

  // Read-only immutable numeric snapshot, independent of generated messages.
  // For hot-path evaluation callers should cache this value once.
  bool result(core::FitResult& output) const {
    ProtoFitting wire;
    return toProto(wire) && codec::decode_fit_result(wire,output);
  }

  // 拟合：拷贝点到内部缓存，避免外部生命周期问题
  // Fit transactionally: neither parameters nor the old usable model change
  // on a failure, even if a model fails after writing some segment results.
  bool fit(FittingAlgo algo, const std::vector<double> &x,
           const std::vector<double> &y,
           const std::vector<double> &breakpoints = {},
           unsigned polynomialDegree = 2) {
    if (x.size()!=y.size() || x.empty()) return false;
    const auto bounds=std::minmax_element(x.begin(),x.end());
    const double low=m_domain_explicit ? m_dom_lo : *bounds.first;
    const double high=m_domain_explicit ? m_dom_hi : *bounds.second;
    if (!valid_wire_domain(low,high)) return false;
    std::unique_ptr<ICalibModel> candidate;
    if (!ModelFactory::create_unique(candidate,algo)) return false;
    candidate->set_linear_domain(low,high);
    if (!candidate->configure_polynomial_degree(polynomialDegree) ||
        !candidate->configure_breakpoints(breakpoints.data(),breakpoints.size()) ||
        !candidate->fit(x.data(),y.data(),x.size())) return false;
    // A model may calculate its own working domain during estimation.
    // The explicit domain, or the current data span, is authoritative.
    candidate->set_linear_domain(low,high);
    m_model_ptr=std::move(candidate);
    m_dom_lo=low; m_dom_hi=high;
    set_model(m_model_ptr.get(),algo);
    m_x=x; m_y=y;
    return true;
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

  bool deserialize(const std::vector<uint8_t> &inBytes) {
    if (!m_model || !m_model->deserialize(inBytes.data(), inBytes.size()))
      return false;
    // A successful coefficient update invalidates the previous
    // sample-dependent deviation R, not the new fitted coefficients.
    m_x.clear();
    m_y.clear();
    return true;
  }

  // Invalid UI sample views must not overwrite the accepted set,
  // which also drives the displayed deviation-R value.
  void setPoint(const std::vector<double> &x, const std::vector<double> &y) {
    // Check both vector lengths before reading any sample. A mismatched
    // y vector can be shorter than x and must never be accessed using x.size().
    if (x.size()!=y.size() ||
        !core::valid_samples(x.data(),y.data(),x.size(),
                             2,Limits::max_points))
      return;
    m_x = x;
    m_y = y;
  }

  // 兼容旧接口命名
  using ModelAdapterBase::calculate_deviation_r;
  using ModelAdapterBase::forward;
  using ModelAdapterBase::getDomain;
  using ModelAdapterBase::inverse;
  using ModelAdapterBase::setDomain;
  using ModelAdapterBase::toString;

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

  bool points_view(const double *&x, const double *&y,
                   std::size_t &n) const override {
    if (m_x.size() != m_y.size() || m_x.empty())
      return false;
    x = m_x.data();
    y = m_y.data();
    n = m_x.size();
    return true;
  }

private:
  std::unique_ptr<ICalibModel> m_model_ptr;
  std::vector<double> m_x, m_y;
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

class McuModelAdapter : public ModelAdapterBase {
public:
  using ProtoFitting = fluor_Fitting;

  McuModelAdapter() = default;
  ~McuModelAdapter() override { clear_model(); }
  McuModelAdapter(const McuModelAdapter &) = delete;
  McuModelAdapter &operator=(const McuModelAdapter &) = delete;
  McuModelAdapter(McuModelAdapter &&) = delete;
  McuModelAdapter &operator=(McuModelAdapter &&) = delete;

  // 先默认构造，再用 ICalibModel::deserialize 注入字节
  bool create(FittingAlgo algo, const uint8_t *bytes, std::size_t n) {
    if (n > Limits::max_proto_bytes || (n && !bytes)) return false;
    const int algorithmId=static_cast<int>(algo);
    if (algorithmId<=0 || algorithmId>kAlgoMax) return false;

    // Use the same bounded single-slot transaction as a full protobuf
    // load. An invalid raw parameter message must not erase the most
    // recently accepted calibration.
    const bool hadCalibration=m_model && m_model->ready();
    std::array<uint8_t, Limits::max_proto_bytes> previousBytes{};
    size_t previousLength=0;
    const FittingAlgo previousAlgo=m_algo;
    const double previousLow=m_dom_lo, previousHigh=m_dom_hi;
    const bool previousExplicit=m_domain_explicit;
    const double *previousX=m_x, *previousY=m_y;
    const size_t previousN=m_n;
    if (hadCalibration &&
        (!m_model->serialize(previousBytes.data(),previousBytes.size(),
                              &previousLength) || previousLength==0))
      return false;

    clear_model();
    if (!ModelFactory::create_inplace(m_storage,m_model_raw,algo,bytes,n)) {
      if (hadCalibration && ModelFactory::create_inplace(
              m_storage,m_model_raw,previousAlgo,
              previousBytes.data(),previousLength)) {
        m_dom_lo=previousLow;
        m_dom_hi=previousHigh;
        m_domain_explicit=previousExplicit;
        set_model(m_model_raw,previousAlgo);
        m_x=previousX;
        m_y=previousY;
        m_n=previousN;
      }
      return false;
    }
    set_model(m_model_raw,algo);
    return true;
  }

  // 从 nanopb Fitting 读取：取 which_params 对应的 ParamsXxx → 序列化成字节 →
  // model->deserialize(bytes)
  bool createFromProto(const ProtoFitting &pf) {
    // Validate the inbound message before touching a usable calibration.
    // The single MCU slot is replaced only after the payload can be encoded.
    core::FitResult verified;
    if (!codec::decode_fit_result(pf,verified)) return false;
    const FittingAlgo algo = static_cast<FittingAlgo>(pf.method);
    if (!std::isfinite(pf.lineMin) || !std::isfinite(pf.lineMax) ||
        pf.lineMin > pf.lineMax) return false;
    uint8_t buf[Limits::max_proto_bytes]{};
    pb_ostream_t os = pb_ostream_from_buffer(buf, sizeof(buf));

    const pb_msgdesc_t *fields = nullptr;
    const void *src = nullptr;

    switch (algo) {
    case FittingAlgo::Linear:
      fields = fluor_ParamsLinear_fields;
      if (pf.which_params != fluor_Fitting_linear_tag) {
        return false;
      }
      src = &pf.params.linear;
      break;
    case FittingAlgo::Log:
      fields = fluor_ParamsLog_fields;
      if (pf.which_params != fluor_Fitting_log_tag) {
        return false;
      }
      src = &pf.params.log;
      break;
    case FittingAlgo::Exp:
      fields = fluor_ParamsExp_fields;
      if (pf.which_params != fluor_Fitting_exp_tag) {
        return false;
      }
      src = &pf.params.exp;
      break;
    case FittingAlgo::Power:
      fields = fluor_ParamsPower_fields;
      if (pf.which_params != fluor_Fitting_power_tag) {
        return false;
      }
      src = &pf.params.power;
      break;
    case FittingAlgo::Hill:
      fields = fluor_ParamsHill_fields;
      if (pf.which_params != fluor_Fitting_hill_tag) {
        return false;
      }
      src = &pf.params.hill;
      break;
    case FittingAlgo::Logist3P:
      fields = fluor_ParamsLogist3P_fields;
      if (pf.which_params != fluor_Fitting_logist3p_tag) {
        return false;
      }
      src = &pf.params.logist3p;
      break;
    case FittingAlgo::Logist4P:
      fields = fluor_ParamsLogist4P_fields;
      if (pf.which_params != fluor_Fitting_logist4p_tag) {
        return false;
      }
      src = &pf.params.logist4p;
      break;
    case FittingAlgo::Logist5P:
      fields = fluor_ParamsLogist5P_fields;
      if (pf.which_params != fluor_Fitting_logist5p_tag) {
        return false;
      }
      src = &pf.params.logist5p;
      break;
    case FittingAlgo::Exp5P:
      fields = fluor_ParamsExp5P_fields;
      if (pf.which_params != fluor_Fitting_exp5p_tag) {
        return false;
      }
      src = &pf.params.exp5p;
      break;
    case FittingAlgo::MMF:
      fields = fluor_ParamsMMF_fields;
      if (pf.which_params != fluor_Fitting_mmf_tag) {
        return false;
      }
      src = &pf.params.mmf;
      break;
    case FittingAlgo::Poly:
      fields = fluor_ParamsPoly_fields;
      if (pf.which_params != fluor_Fitting_poly_tag) {
        return false;
      }
      src = &pf.params.poly;
      break;
    case FittingAlgo::MultiLine:
      fields = fluor_ParamsMultiLine_fields;
      if (pf.which_params != fluor_Fitting_multiline_tag) {
        return false;
      }
      src = &pf.params.multiline;
      break;
    case FittingAlgo::SplineCubic:
      fields = fluor_ParamsSplineCubic_fields;
      if (pf.which_params != fluor_Fitting_spline_tag) {
        return false;
      }
      src = &pf.params.spline;
      break;
    default:
      return false;
    }

    if (!pb_encode(&os, fields, src) || os.bytes_written == 0)
      return false;

    // Only one model fits in m_storage. Snapshot the last usable model
    // into a bounded stack buffer before replacing it. Never lose an
    // accepted calibration merely because a new wire payload fails.
    const bool hadCalibration = m_model && m_model->ready();
    std::array<uint8_t, Limits::max_proto_bytes> previousBytes{};
    size_t previousLength = 0;
    const FittingAlgo previousAlgo = m_algo;
    const double previousLow = m_dom_lo, previousHigh = m_dom_hi;
    const bool previousExplicit = m_domain_explicit;
    const double *previousX = m_x, *previousY = m_y;
    const size_t previousN = m_n;
    if (hadCalibration &&
        (!m_model->serialize(previousBytes.data(),previousBytes.size(),
                              &previousLength) || previousLength == 0))
      return false;

    clear_model();
    if (!ModelFactory::create_inplace(
            m_storage,m_model_raw,algo,buf,os.bytes_written)) {
      // A failed in-place construction leaves the slot empty. Rebuild the
      // old model and restore its domain and non-owning sample view.
      if (hadCalibration && ModelFactory::create_inplace(
              m_storage,m_model_raw,previousAlgo,
              previousBytes.data(),previousLength)) {
        m_dom_lo=previousLow;
        m_dom_hi=previousHigh;
        m_domain_explicit=previousExplicit;
        set_model(m_model_raw,previousAlgo);
        m_x=previousX;
        m_y=previousY;
        m_n=previousN;
      }
      return false;
    }
    set_model(m_model_raw,algo);
    setDomain(pf.lineMin,pf.lineMax);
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
    pf.lineMin = static_cast<float>(m_dom_lo);
    pf.lineMax = static_cast<float>(m_dom_hi);

    pb_istream_t is = pb_istream_from_buffer(buf, written);
    const pb_msgdesc_t *fields = nullptr;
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

  bool result(core::FitResult& output) const {
    ProtoFitting wire{};
    return toProto(wire) && codec::decode_fit_result(wire,output);
  }

  // 拟合时不复制数据：x/y 为 double 数组的字节视图
  bool fit(FittingAlgo algo, const uint8_t *x, const uint8_t *y,
           std::size_t n) {
    if (!x || !y || n == 0 || n > Limits::max_points ||
        reinterpret_cast<std::uintptr_t>(x) % alignof(double) != 0 ||
        reinterpret_cast<std::uintptr_t>(y) % alignof(double) != 0)
      return false;
    // Reject bad requests before touching the existing single-slot
    // calibration, including attempts to change algorithm.
    const int algorithmId = static_cast<int>(algo);
    if (algorithmId <= 0 || algorithmId > kAlgoMax) return false;
    const double *xd = reinterpret_cast<const double *>(x);
    const double *yd = reinterpret_cast<const double *>(y);
    if (!core::valid_samples(xd, yd, n, 2, Limits::max_points))
      return false;

    // Match PC fitting: absent an explicit domain, use the current
    // calibrator span. The default [0,0] is not a usable working range.
    const auto bounds = std::minmax_element(xd, xd + n);
    const double low = m_domain_explicit ? m_dom_lo : *bounds.first;
    const double high = m_domain_explicit ? m_dom_hi : *bounds.second;
    if (!valid_wire_domain(low,high)) return false;

    const bool replacingModel = !m_model || m_algo != algo;
    const double priorLow = m_model ? m_model->domain_low() : 0.0;
    const double priorHigh = m_model ? m_model->domain_high() : 0.0;

    // We have one polymorphic model storage slot, so a different algorithm
    // cannot be constructed beside the old one. Snapshot only the accepted
    // coefficients in the existing bounded wire format before replacement.
    // This is a stack buffer, never heap allocation or a second model slot.
    const bool restoreNeeded = replacingModel && m_model && m_model->ready();
    std::array<uint8_t, Limits::max_proto_bytes> priorBytes{};
    size_t priorBytesLength = 0;
    const FittingAlgo priorAlgo = m_algo;
    const double *priorX = m_x, *priorY = m_y;
    const size_t priorCount = m_n;
    if (restoreNeeded &&
        (!m_model->serialize(priorBytes.data(),priorBytes.size(),
                             &priorBytesLength) || !priorBytesLength))
      return false; // Never destroy a usable model we cannot snapshot.

    const auto restorePrevious = [&]() {
      if (!restoreNeeded) return;
      if (!ModelFactory::create_inplace(
              m_storage,m_model_raw,priorAlgo,
              priorBytes.data(),priorBytesLength)) return;
      set_model(m_model_raw,priorAlgo);
      m_model->set_linear_domain(priorLow,priorHigh);
      m_x=priorX; m_y=priorY; m_n=priorCount;
    };

    if (replacingModel) {
      clear_model();
      if (!ModelFactory::create_inplace(m_storage, m_model_raw, algo)) {
        restorePrevious();
        return false;
      }
      set_model(m_model_raw, algo);
    }
    // Some nonlinear models evaluate their forward curve during fitting,
    // so set the working domain before invoking the solver.
    m_model->set_linear_domain(low, high);
    if (!m_model->fit(xd, yd, n)) {
      // A same-algorithm fit rolls back its coefficients in ModelCRTP.
      // On a failed replacement, destroy the candidate and reconstruct
      // the previous model from its bounded calibration snapshot.
      if (replacingModel) {
        clear_model();
        restorePrevious();
      } else {
        m_model->set_linear_domain(priorLow, priorHigh);
      }
      return false;
    }
    m_model->set_linear_domain(low, high);
    m_dom_lo = low;
    m_dom_hi = high;
    m_x=xd;
    m_y=yd;
    m_n=n; // non-owning view, caller must keep samples alive
    return true;
  }

  bool serialize(uint8_t *bytes, std::size_t n) const {
    if (!m_model || !bytes || n == 0)
      return false;
    size_t written = 0;
    return m_model->serialize(bytes, n, &written);
  }

  bool deserialize(const uint8_t *bytes, std::size_t n) {
    if (!m_model || !m_model->deserialize(bytes, n))
      return false;
    // A coefficient-only update has no associated calibration samples.
    // Preserve the previous sample view on failure, discard it on success.
    m_x=nullptr;
    m_y=nullptr;
    m_n=0;
    return true;
  }

  // Non-owning view: the caller must keep at least n doubles in each
  // aligned buffer alive while this adapter uses the sample set.
  // Reject malformed views without overwriting the previous accepted set.
  void setPoint(const uint8_t *x, const uint8_t *y, std::size_t n) {
    if (!x || !y || n < 2 || n > Limits::max_points ||
        reinterpret_cast<std::uintptr_t>(x) % alignof(double) != 0 ||
        reinterpret_cast<std::uintptr_t>(y) % alignof(double) != 0)
      return;
    m_x = reinterpret_cast<const double *>(x);
    m_y = reinterpret_cast<const double *>(y);
    m_n = n;
  }

  // 兼容旧接口命名
  using ModelAdapterBase::calculate_deviation_r;
  using ModelAdapterBase::forward;
  using ModelAdapterBase::getDomain;
  using ModelAdapterBase::inverse;
  using ModelAdapterBase::setDomain;
  using ModelAdapterBase::toString;

private:
  bool points_view(const double *&x, const double *&y,
                   std::size_t &n) const override {
    if (!m_x || !m_y || m_n < 2 || m_n > Limits::max_points)
      return false;
    x = m_x;
    y = m_y;
    n = m_n;
    return true;
  }

private:
  void clear_model() {
    ModelFactory::destroy_inplace(m_model_raw);
    set_model(nullptr,m_algo);
    m_x=nullptr;
    m_y=nullptr;
    m_n=0;
  }

  Storage m_storage{};
  ICalibModel *m_model_raw = nullptr; // 与 base 的 m_model 同步
  const double *m_x = nullptr;
  const double *m_y = nullptr;
  std::size_t m_n = 0;
};

} // namespace calibfit
#endif

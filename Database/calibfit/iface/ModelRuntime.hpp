#pragma once

#include "ICalibModel.hpp"
#include "ModelFactory.hpp"

#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#if defined(PB_PROTO_HEADER_VERSION)
#error "ModelRuntime.hpp currently supports the protobuf (PC) build only."
#endif

namespace calibfit {

struct ProtoBuffer {
  std::array<uint8_t, calibfit::Limits::max_proto_bytes> data{};
  std::size_t size = 0;
  void clear() { size = 0; }
};

using ModelUniquePtr = std::unique_ptr<ICalibModel>;
using ModelSharedPtr = std::shared_ptr<ICalibModel>;

inline bool create_model(FittingAlgo algo, ModelUniquePtr &out) {
  return ModelFactory::create_unique(out, algo);
}

inline bool create_model(FittingAlgo algo, const uint8_t *bytes, std::size_t n,
                         ModelUniquePtr &out) {
  return ModelFactory::create_unique(out, algo, bytes, n);
}

inline ModelSharedPtr make_shared(ModelUniquePtr &&u) {
  if (!u)
    return {};
  return ModelSharedPtr(u.release());
}

inline ModelSharedPtr create_model_shared(FittingAlgo algo) {
  ModelUniquePtr tmp;
  if (!create_model(algo, tmp))
    return {};
  return make_shared(std::move(tmp));
}

inline ModelSharedPtr create_model_shared(FittingAlgo algo, const uint8_t *buf,
                                          std::size_t len) {
  ModelUniquePtr tmp;
  if (!create_model(algo, buf, len, tmp))
    return {};
  return make_shared(std::move(tmp));
}

inline bool serialize_model(const ICalibModel &model, ProtoBuffer &out) {
  out.clear();
  size_t written = 0;
  if (!model.serialize(out.data.data(), out.data.size(), &written))
    return false;
  out.size = written;
  return true;
}

inline bool deserialize_model(ICalibModel &model, const ProtoBuffer &in) {
  if (!in.size)
    return false;
  return model.deserialize(in.data.data(), in.size);
}

inline std::string format_model(const ICalibModel &model,
                                std::size_t reserve = 1024) {
  std::string s;
  s.resize(reserve);
  if (!model.to_chars(s.data(), s.size())) {
    // fallback to dynamic buffer
    std::vector<char> buf(reserve * 2, '\0');
    if (!model.to_chars(buf.data(), buf.size()))
      return {};
    return std::string(buf.data());
  }
  s.resize(std::strlen(s.c_str()));
  return s;
}

inline bool fit_model(ICalibModel &model, const std::vector<double> &x,
                      const std::vector<double> &y, std::string *error = nullptr) {
  if (error)
    error->clear();
  if (x.size() != y.size()) {
    if (error)
      *error = "输入的 X/Y 数据数量不一致";
    return false;
  }
  const size_t count = x.size();
  const size_t minPts = model.min_points();
  const size_t maxPts = model.max_points();
  if (count < minPts) {
    if (error) {
      char buf[128];
      std::snprintf(buf, sizeof(buf), "当前样本点数量为 %zu，至少需要 %zu 个",
                    count, minPts);
      *error = buf;
    }
    return false;
  }
  if (count > maxPts) {
    if (error) {
      char buf[128];
      std::snprintf(buf, sizeof(buf), "当前样本点数量为 %zu，最多支持 %zu 个",
                    count, maxPts);
      *error = buf;
    }
    return false;
  }
  if (!model.fit(x.data(), y.data(), count)) {
    if (error)
      *error = "拟合失败，数据可能不满足该模型的要求";
    return false;
  }
  return true;
}

inline double forward(const ICalibModel &model, double x) {
  return model.forward(x);
}

inline double inverse(const ICalibModel &model, double y) {
  return model.inverse(y);
}

inline void set_domain(ICalibModel &model, double lo, double hi) {
  model.set_linear_domain(lo, hi);
}

inline bool calculate_deviation_r(const ICalibModel &model,
                                  const std::vector<double> &x,
                                  const std::vector<double> &y,
                                  double &outR) {
  return model.calculateDeviationR(x, y, outR);
}

} // namespace calibfit

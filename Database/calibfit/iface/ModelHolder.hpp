// models/ ==== ModelHolder.hpp ====
#pragma once
#include "FittingEnumDef.hpp"
#include "ICalibModel.hpp"
#include <cstddef>
#include <cstdint>
#include <cstring> // for strnlen
#include <limits>
#include <new>
#include <type_traits>

// 你的模型头
#include "../models/5.HillModel.hpp"
#include "../models/1.LinearModel.hpp"
#include "../models/10.MMFModel.hpp"
#include "../models/11.PolyModel.hpp"
#include "../models/12.MultiLineModel.hpp"
#include "../models/13.SplineCubicModel.hpp"
#include "../models/2.LogModel.hpp"
#include "../models/3.ExpModel.hpp"
#include "../models/4.PowerModel.hpp"
#include "../models/6.Logist3PModel.hpp"
#include "../models/7.Logist4PModel.hpp"
#include "../models/8.Logist5PModel.hpp"
#include "../models/9.Exp5PModel.hpp"

namespace calibfit {

// 一处列出“枚举 ↔ 类型”
#define MODEL_LIST(X)                                                          \
  X(calibfit::FittingAlgo::Linear, LinearModel)                                \
  X(calibfit::FittingAlgo::Log, LogModel)                                      \
  X(calibfit::FittingAlgo::Exp, ExpModel)                                      \
  X(calibfit::FittingAlgo::Power, PowerModel)                                  \
  X(calibfit::FittingAlgo::Hill, HillModel)                                    \
  X(calibfit::FittingAlgo::Logist3P, Logist3PModel)                            \
  X(calibfit::FittingAlgo::Logist4P, Logist4PModel)                            \
  X(calibfit::FittingAlgo::Logist5P, Logist5PModel)                            \
  X(calibfit::FittingAlgo::Exp5P, Exp5PModel)                                  \
  X(calibfit::FittingAlgo::MMF, MMFModel)                                      \
  X(calibfit::FittingAlgo::Poly, PolyModel)                                    \
  X(calibfit::FittingAlgo::MultiLine, MultiLineModel)                          \
  X(calibfit::FittingAlgo::SplineCubic, SplineCubicModel)

// ==== 计算最大 size/align（无 void 参与，支持空参包）====

// 手工列出“类型集合”（仅类型，无枚举）
#define MODEL_TYPES                                                            \
  LinearModel, LogModel, ExpModel, PowerModel, HillModel, Logist3PModel,       \
      Logist4PModel, Logist5PModel, Exp5PModel, MMFModel, PolyModel,           \
      MultiLineModel, SplineCubicModel

template <typename... Ts> struct MaxSizeOf;
template <> struct MaxSizeOf<> {
  static constexpr size_t value = 0;
};
template <typename T, typename... Rest> struct MaxSizeOf<T, Rest...> {
  static constexpr size_t tail = MaxSizeOf<Rest...>::value;
  static constexpr size_t value = (sizeof(T) > tail ? sizeof(T) : tail);
};

template <typename... Ts> struct MaxAlignOf;
template <> struct MaxAlignOf<> {
  static constexpr size_t value = 1;
};
template <typename T, typename... Rest> struct MaxAlignOf<T, Rest...> {
  static constexpr size_t tail = MaxAlignOf<Rest...>::value;
  static constexpr size_t value = (alignof(T) > tail ? alignof(T) : tail);
};

static constexpr size_t kStorageSize = MaxSizeOf<MODEL_TYPES>::value;
static constexpr size_t kStorageAlign = MaxAlignOf<MODEL_TYPES>::value;
// 如需限制 MCU 上限，可启用：
// static_assert(kStorageSize <= 512, "Model too large for MCU");

// 析构函数指针原型
using DtorFn = void (*)(void *);

// 每种算法的“放置构造 + 析构”条目（无虚表、无 new）
struct Entry {
  calibfit::FittingAlgo algo;
  void (*ctor)(void *); // placement new 的构造器
  DtorFn dtor;          // 正确析构具体类型
};

// 为每个模型生成构造/析构包装
template <typename T> static void placement_ctor(void *p) {
  ::new (p) T();
}

template <typename T> static void placement_dtor(void *p) {
  reinterpret_cast<T *>(p)->~T();
}

// 静态注册表（只在此处维护，新增算法加一行即可）
static constexpr Entry kTable[] = {
#define MAKE_ENTRY(a, T) {a, &placement_ctor<T>, &placement_dtor<T>},
    MODEL_LIST(MAKE_ENTRY)
#undef MAKE_ENTRY
};

class ModelHolder {
public:
  using AlgoType = calibfit::FittingAlgo;
  enum class Status : uint8_t {
    Uninitialized = 0,
    Initialized = 1,
    Fitted = 2,
    Error = 3
  };

  ModelHolder()
      : iface_(nullptr), dtor_(nullptr), algo_(AlgoType::Linear),
        status_(Status::Uninitialized) {
    init_(algo_);
  }
  ~ModelHolder() { destroy_(); }

  ModelHolder(const ModelHolder &) = delete;
  ModelHolder &operator=(const ModelHolder &) = delete;
  ModelHolder(ModelHolder &&) = delete;
  ModelHolder &operator=(ModelHolder &&) = delete;

  bool set_algo_type(AlgoType a) {
    if (a == algo_)
      return true;
    destroy_();
    return init_(a);
  }

  AlgoType algo() const { return algo_; }
  Status status() const { return status_; }

  // —— 下面所有方法只通过 iface_（一个 get_model_interface 就够了）——

  bool fit(const double *x, const double *y, size_t n) {
    if (!iface_ || !x || !y || n == 0) {
      status_ = Status::Error;
      return false;
    }
    bool ok = iface_->fit(x, y, n);
    status_ = ok ? Status::Fitted : Status::Error;
    return ok;
  }

  double forward(double x) const {
    if (!iface_ || status_ == Status::Uninitialized || status_ == Status::Error)
      return std::numeric_limits<double>::quiet_NaN();
    return iface_->forward(x);
  }

  double inverse(double y) const {
    if (!iface_ || status_ == Status::Uninitialized || status_ == Status::Error)
      return std::numeric_limits<double>::quiet_NaN();
    return iface_->inverse(y);
  }

  size_t serialize(uint8_t *buf, size_t cap) const {
    if (!iface_ || !buf || cap == 0)
      return 0;
    size_t written = 0;
    return iface_->serialize(buf, cap, &written) ? written : 0;
  }

  bool deserialize(const uint8_t *buf, size_t sz) {
    if (!iface_ || !buf || sz == 0)
      return false;
    bool ok = iface_->deserialize(buf, sz);
    status_ = ok ? Status::Initialized : Status::Error;
    return ok;
  }

  size_t to_string(char *out, size_t cap) const {
    if (!iface_ || !out || cap == 0)
      return 0;
    return iface_->to_chars(out, cap) ? strnlen(out, cap) : 0;
  }

  // 线性范围（域）
  void set_domain(double lo, double hi) {
    if (iface_)
      iface_->set_linear_domain(lo, hi);
  }
  void get_domain(double &lo, double &hi) const {
    if (!iface_) {
      lo = hi = 0;
      return;
    }
    lo = iface_->domain_low();
    hi = iface_->domain_high();
  }

  size_t min_points() const { return iface_ ? iface_->min_points() : 0; }
  calibfit::FittingAlgo algo_from_model() const {
    return iface_ ? iface_->algo() : algo_;
  }
  size_t max_points() const {
    return iface_ ? iface_->max_points() : Limits::max_points;
  }

  // 公开的统一“模型接口指针”获取
  ICalibModel *get_model_interface() { return iface_; }
  const ICalibModel *get_model_interface() const { return iface_; }

  void reset() {
    destroy_();
    init_(algo_);
  }

private:
  // 查找表项
  static const Entry *find_entry_(AlgoType a) {
    for (const auto &e : kTable)
      if (e.algo == a)
        return &e;
    return nullptr;
  }

  bool init_(AlgoType a) {
    const Entry *ent = find_entry_(a);
    if (!ent) {
      status_ = Status::Error;
      iface_ = nullptr;
      dtor_ = nullptr;
      return false;
    }
    ent->ctor(&storage_); // placement new 具体模型
    iface_ = reinterpret_cast<ICalibModel *>(&storage_); // 统一接口指针
    dtor_ = ent->dtor;
    algo_ = a;
    status_ = Status::Initialized;
    return true;
  }

  void destroy_() {
    if (status_ == Status::Uninitialized)
      return;
    if (dtor_)
      dtor_(&storage_); // 正确析构具体类型
    iface_ = nullptr;
    dtor_ = nullptr;
    status_ = Status::Uninitialized;
  }

private:
  using Storage =
      typename std::aligned_storage<kStorageSize, kStorageAlign>::type;
  Storage storage_;    // 单块内存（零动态内存）
  ICalibModel *iface_; // 统一接口指针
  DtorFn dtor_;        // 析构函数指针
  AlgoType algo_;
  Status status_;
};

} // namespace calibfit

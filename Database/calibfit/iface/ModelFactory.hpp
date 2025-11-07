#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>
#if !defined(PB_PROTO_HEADER_VERSION) // PC (protobuf)
#include <memory>
#endif

#include "../models/1.LinearModel.hpp"
#include "../models/10.MMFModel.hpp"
#include "../models/11.PolyModel.hpp"
#include "../models/12.MultiLineModel.hpp"
#include "../models/13.SplineCubicModel.hpp"
#include "../models/2.LogModel.hpp"
#include "../models/3.ExpModel.hpp"
#include "../models/4.PowerModel.hpp"
#include "../models/5.HillModel.hpp"
#include "../models/6.Logist3PModel.hpp"
#include "../models/7.Logist4PModel.hpp"
#include "../models/8.Logist5PModel.hpp"
#include "../models/9.Exp5PModel.hpp"
#include "FittingEnumDef.hpp"
#include "ICalibModel.hpp"
#include "PbAdapters.hpp"
#include "fitting.pb.h" // fluor::Fitting (PC) or fluor_Fitting (MCU)

namespace calibfit {

// ---------- ByteSpan（POD，无 STL 依赖） ----------
struct ByteSpan {
  const uint8_t *data = nullptr;
  std::size_t size = 0;
};

// ---------- 适配器调用垫片（不改旧代码时可用宏映射） ----------
#ifndef CALIBFIT_ADAPTER_PARSE
#define CALIBFIT_ADAPTER_PARSE(Adapter, DATA, N, OUTPB)                        \
  Adapter::parse((OUTPB), (DATA), (N))
#endif

// ---------- 注册表：Algo → (Model, Adapter) ----------
#ifndef CALIBFIT_MODEL_TABLE
#define CALIBFIT_MODEL_TABLE(X)                                                \
  X(Linear, LinearModel, LinearAdapter)                                        \
  X(Log, LogModel, LogAdapter)                                                 \
  X(Exp, ExpModel, ExpAdapter)                                                 \
  X(Power, PowerModel, PowerAdapter)                                           \
  X(Hill, HillModel, HillAdapter)                                              \
  X(Logist3P, Logist3PModel, Logist3PAdapter)                                  \
  X(Logist4P, Logist4PModel, Logist4PAdapter)                                  \
  X(Logist5P, Logist5PModel, Logist5PAdapter)                                  \
  X(Exp5P, Exp5PModel, Exp5PAdapter)                                           \
  X(MMF, MMFModel, MMFAdapter)                                                 \
  X(Poly, PolyModel, PolyAdapter)                                              \
  X(MultiLine, MultiLineModel, MultiLineAdapter)                               \
  X(SplineCubic, SplineCubicModel, SplineAdapter)
#endif

#define CALIBFIT_DECLARE_ONE(Tag, ModelT, AdapterT)                            \
  using Model_##Tag = ModelT;                                                  \
  using Adapter_##Tag = AdapterT;
CALIBFIT_MODEL_TABLE(CALIBFIT_DECLARE_ONE)
#undef CALIBFIT_DECLARE_ONE

// 保证模型类型完整
#define CALIBFIT_REQUIRE_COMPLETE(Tag, ModelT, AdapterT)                       \
  static_assert(                                                               \
      sizeof(Model_##Tag) > 0,                                                 \
      "Model type must be complete before including ModelFactory.hpp");
CALIBFIT_MODEL_TABLE(CALIBFIT_REQUIRE_COMPLETE)
#undef CALIBFIT_REQUIRE_COMPLETE

// ---------- MCU: 静态存储（取所有模型 sizeof 的最大值） ----------
namespace detail {
constexpr std::size_t max_size_calc() {
  std::size_t m = 0;
#define CALIBFIT_CHECK_MAX(Tag, ModelT, AdapterT)                              \
  m = m < sizeof(Model_##Tag) ? sizeof(Model_##Tag) : m;
  CALIBFIT_MODEL_TABLE(CALIBFIT_CHECK_MAX)
#undef CALIBFIT_CHECK_MAX
  return m;
}
using Storage = typename std::aligned_storage<max_size_calc(),
                                              alignof(std::max_align_t)>::type;

} // namespace detail

// 对外暴露：MCU 静态存储类型
using Storage = detail::Storage;

// ---------- 构造/析构跳表 ----------
using CtorFn = bool (*)(void *mem, ICalibModel *&out, ByteSpan bytes);
using DefaultCtorFn = bool (*)(void *mem, ICalibModel *&out);
namespace detail {

template <typename ModelT, typename AdapterT>
static bool construct_inplace(void *mem, ICalibModel *&out, ByteSpan in) {
  auto *m = new (mem) ModelT();
  if (in.data && in.size) {
    if (!m->deserialize(in.data, in.size)) {
      m->~ModelT();
      return false;
    }
  }
  out = static_cast<ICalibModel *>(m);
  return true;
}

template <typename ModelT>
static bool construct_default_inplace(void *mem, ICalibModel *&out) {
  auto *m = new (mem) ModelT();
  out = static_cast<ICalibModel *>(m);
  return true;
}

// 类型擦除析构（placement new 必须调用派生析构）
using DtorFn = void (*)(ICalibModel *);

template <typename M> static void destroy_model(ICalibModel *p) {
  static_cast<M *>(p)->~M();
}

} // namespace detail

constexpr int kAlgoMax = static_cast<int>(FittingAlgo::SplineCubic);

static constexpr CtorFn kCtors[kAlgoMax + 1] = {
    /* [0] */ nullptr
#define CALIBFIT_EMIT_CTOR(Tag, ModelT, AdapterT)                              \
  , &detail::construct_inplace<Model_##Tag, Adapter_##Tag>
    CALIBFIT_MODEL_TABLE(CALIBFIT_EMIT_CTOR)
#undef CALIBFIT_EMIT_CTOR
};

static constexpr DefaultCtorFn kDefaultCtors[kAlgoMax + 1] = {
    /* [0] */ nullptr
#define CALIBFIT_EMIT_DEFAULT_CTOR(Tag, ModelT, AdapterT)                      \
  , &detail::construct_default_inplace<Model_##Tag>
    CALIBFIT_MODEL_TABLE(CALIBFIT_EMIT_DEFAULT_CTOR)
#undef CALIBFIT_EMIT_DEFAULT_CTOR
};

static constexpr detail::DtorFn kDtors[kAlgoMax + 1] = {
    /* [0] */ nullptr
#define CALIBFIT_EMIT_DTOR(Tag, ModelT, AdapterT)                              \
  , &detail::destroy_model<Model_##Tag>
    CALIBFIT_MODEL_TABLE(CALIBFIT_EMIT_DTOR)
#undef CALIBFIT_EMIT_DTOR
};

// ---------- PC 专用：返回 unique_ptr<ICalibModel>（允许堆） ----------
#if !defined(PB_PROTO_HEADER_VERSION)
namespace detail {
template <typename ModelT, typename AdapterT>
static bool construct_heap(std::unique_ptr<ICalibModel> &out, ByteSpan in) {
  auto m = std::make_unique<ModelT>();
  if (in.data && in.size) {
    if (!m->deserialize(in.data, in.size))
      return false;
  }
  out = std::move(m);
  return true;
}

template <typename ModelT>
static bool construct_default_heap(std::unique_ptr<ICalibModel> &out) {
  auto m = std::make_unique<ModelT>();
  out = std::move(m);
  return true;
}
} // namespace detail

using HeapCtorFn = bool (*)(std::unique_ptr<ICalibModel> &, ByteSpan);
using HeapDefaultCtorFn = bool (*)(std::unique_ptr<ICalibModel> &);

static constexpr HeapCtorFn kHeapCtors[kAlgoMax + 1] = {
    /* [0] */ nullptr
#define CALIBFIT_EMIT_HEAP_CTOR(Tag, ModelT, AdapterT)                         \
  , &detail::construct_heap<Model_##Tag, Adapter_##Tag>
    CALIBFIT_MODEL_TABLE(CALIBFIT_EMIT_HEAP_CTOR)
#undef CALIBFIT_EMIT_HEAP_CTOR
};

static constexpr HeapDefaultCtorFn kHeapDefaultCtors[kAlgoMax + 1] = {
    /* [0] */ nullptr
#define CALIBFIT_EMIT_HEAP_DEFAULT(Tag, ModelT, AdapterT)                      \
  , &detail::construct_default_heap<Model_##Tag>
    CALIBFIT_MODEL_TABLE(CALIBFIT_EMIT_HEAP_DEFAULT)
#undef CALIBFIT_EMIT_HEAP_DEFAULT
};
#endif

// ---------- Public API ----------
struct ModelFactory {
  // MCU：默认构造（无参数注入）
  static bool create_inplace(Storage &where, ICalibModel *&out,
                             FittingAlgo algo) {
    out = nullptr;
    const int idx = static_cast<int>(algo);
    if (idx <= 0 || idx > kAlgoMax)
      return false;
    auto fn = kDefaultCtors[idx];
    if (!fn)
      return false;
    return fn(&where, out);
  }

  // MCU：在 caller 提供的 Storage 内构造（零堆内存）
  static bool create_inplace(Storage &where, ICalibModel *&out,
                             FittingAlgo algo, const uint8_t *bytes,
                             std::size_t n) {
    out = nullptr;
    const int idx = static_cast<int>(algo);
    if (idx <= 0 || idx > kAlgoMax)
      return false;
    auto fn = kCtors[idx];
    if (!fn)
      return false;
    return fn(&where, out, ByteSpan{bytes, n});
  }

  template <typename ByteContainer>
  static bool create_inplace(Storage &where, ICalibModel *&out,
                             FittingAlgo algo, const ByteContainer &blob) {
    const uint8_t *p =
        blob.size() ? reinterpret_cast<const uint8_t *>(&blob[0]) : nullptr;
    return create_inplace(where, out, algo, p, blob.size());
  }

  // MCU：正确销毁（通过虚函数 algo() 选择派生析构）
  static void destroy_inplace(ICalibModel *&p) {
    if (!p)
      return;
    const int idx = static_cast<int>(p->algo());
    if (idx > 0 && idx <= kAlgoMax) {
      auto d = kDtors[idx];
      if (d)
        d(p);
    }
    p = nullptr;
  }

#if !defined(PB_PROTO_HEADER_VERSION)
  // PC：堆上创建，返回 unique_ptr（虚析构保证正确释放）
  static bool create_unique(std::unique_ptr<ICalibModel> &out,
                            FittingAlgo algo) {
    out.reset();
    const int idx = static_cast<int>(algo);
    if (idx <= 0 || idx > kAlgoMax)
      return false;
    auto fn = kHeapDefaultCtors[idx];
    if (!fn)
      return false;
    return fn(out);
  }

  static bool create_unique(std::unique_ptr<ICalibModel> &out, FittingAlgo algo,
                            const uint8_t *bytes, std::size_t n) {
    out.reset();
    const int idx = static_cast<int>(algo);
    if (idx <= 0 || idx > kAlgoMax)
      return false;
    auto fn = kHeapCtors[idx];
    if (!fn)
      return false;
    return fn(out, ByteSpan{bytes, n});
  }

  template <typename ByteContainer>
  static bool create_unique(std::unique_ptr<ICalibModel> &out, FittingAlgo algo,
                            const ByteContainer &blob) {
    const uint8_t *p =
        blob.size() ? reinterpret_cast<const uint8_t *>(&blob[0]) : nullptr;
    return create_unique(out, algo, p, blob.size());
  }
#endif
};

} // namespace calibfit

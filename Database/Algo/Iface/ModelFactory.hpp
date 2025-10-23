#pragma once

#include <type_traits>
#include <new>
#include <utility>

#include "CalibIface.hpp"

#include "../1.LinearModel.hpp"
#include "../10.MMFModel.hpp"
#include "../11.PolyModel.hpp"
#include "../12.MultiLineModel.hpp"
#include "../13.SplineCubicModel.hpp"
#include "../2.LogModel.hpp"
#include "../3.ExpModel.hpp"
#include "../4.PowerModel.hpp"
#include "../5.Hill.hpp"
#include "../6.Logist3PModel.hpp"
#include "../7.Logist4PModel.hpp"
#include "../8.Logist5PModel.hpp"
#include "../9.Exp5PModel.hpp"

namespace fitting {

class ModelHolder {
public:
  enum class Tag {
    Linear,
    Log,
    Exp,
    Power,
    Hill,
    Logist3P,
    Logist4P,
    Logist5P,
    Exp5P,
    MMF,
    Poly,
    MultiLine,
    SplineCubic
  };

private:
  template <typename... Ts> struct MaxSize;
  template <typename T, typename... Ts> struct MaxSize<T, Ts...> {
    static constexpr std::size_t value =
        sizeof(T) > MaxSize<Ts...>::value ? sizeof(T) : MaxSize<Ts...>::value;
  };
  template <typename T> struct MaxSize<T> {
    static constexpr std::size_t value = sizeof(T);
  };

  template <typename... Ts> struct MaxAlign;
  template <typename T, typename... Ts> struct MaxAlign<T, Ts...> {
    static constexpr std::size_t value =
        alignof(T) > MaxAlign<Ts...>::value ? alignof(T)
                                            : MaxAlign<Ts...>::value;
  };
  template <typename T> struct MaxAlign<T> {
    static constexpr std::size_t value = alignof(T);
  };

  static constexpr std::size_t StorageSize =
      MaxSize<LinearModel, LogModel, ExpModel, PowerModel, HillModel,
              Logist3PModel, Logist4PModel, Logist5PModel, Exp5PModel,
              MMFModel, PolyModel, MultiLineModel, SplineCubicModel>::value;
  static constexpr std::size_t StorageAlign =
      MaxAlign<LinearModel, LogModel, ExpModel, PowerModel, HillModel,
               Logist3PModel, Logist4PModel, Logist5PModel, Exp5PModel,
               MMFModel, PolyModel, MultiLineModel, SplineCubicModel>::value;

  using Storage =
      typename std::aligned_storage<StorageSize, StorageAlign>::type;

public:
  ModelHolder() { construct<LinearModel>(Tag::Linear); }

  ~ModelHolder() { destroy(); }

  ModelHolder(const ModelHolder &other) { copy_from(other); }

  ModelHolder &operator=(const ModelHolder &other) {
    if (this != &other) {
      destroy();
      copy_from(other);
    }
    return *this;
  }

  ModelHolder(ModelHolder &&other) noexcept { move_from(std::move(other)); }

  ModelHolder &operator=(ModelHolder &&other) noexcept {
    if (this != &other) {
      destroy();
      move_from(std::move(other));
    }
    return *this;
  }

  template <typename T, typename... Args> void emplace(Tag tag, Args &&...args) {
    destroy();
    new (&storage_) T(std::forward<Args>(args)...);
    tag_ = tag;
  }

  Tag tag() const { return tag_; }

  template <typename Fn> decltype(auto) visit(Fn &&fn) {
    switch (tag_) {
    case Tag::Linear:
      return fn(*ptr<LinearModel>());
    case Tag::Log:
      return fn(*ptr<LogModel>());
    case Tag::Exp:
      return fn(*ptr<ExpModel>());
    case Tag::Power:
      return fn(*ptr<PowerModel>());
    case Tag::Hill:
      return fn(*ptr<HillModel>());
    case Tag::Logist3P:
      return fn(*ptr<Logist3PModel>());
    case Tag::Logist4P:
      return fn(*ptr<Logist4PModel>());
    case Tag::Logist5P:
      return fn(*ptr<Logist5PModel>());
    case Tag::Exp5P:
      return fn(*ptr<Exp5PModel>());
    case Tag::MMF:
      return fn(*ptr<MMFModel>());
    case Tag::Poly:
      return fn(*ptr<PolyModel>());
    case Tag::MultiLine:
      return fn(*ptr<MultiLineModel>());
    case Tag::SplineCubic:
      return fn(*ptr<SplineCubicModel>());
    }
    return fn(*ptr<LinearModel>());
  }

  template <typename Fn> decltype(auto) visit(Fn &&fn) const {
    return const_cast<ModelHolder *>(this)->visit(std::forward<Fn>(fn));
  }

private:
  template <typename T> T *ptr() {
    return reinterpret_cast<T *>(&storage_);
  }
  template <typename T> const T *ptr() const {
    return reinterpret_cast<const T *>(&storage_);
  }

  template <typename T> void construct(Tag tag) {
    new (&storage_) T();
    tag_ = tag;
  }

  void copy_from(const ModelHolder &other) {
    switch (other.tag_) {
    case Tag::Linear:
      construct<LinearModel>(Tag::Linear);
      *ptr<LinearModel>() = *other.ptr<LinearModel>();
      break;
    case Tag::Log:
      construct<LogModel>(Tag::Log);
      *ptr<LogModel>() = *other.ptr<LogModel>();
      break;
    case Tag::Exp:
      construct<ExpModel>(Tag::Exp);
      *ptr<ExpModel>() = *other.ptr<ExpModel>();
      break;
    case Tag::Power:
      construct<PowerModel>(Tag::Power);
      *ptr<PowerModel>() = *other.ptr<PowerModel>();
      break;
    case Tag::Hill:
      construct<HillModel>(Tag::Hill);
      *ptr<HillModel>() = *other.ptr<HillModel>();
      break;
    case Tag::Logist3P:
      construct<Logist3PModel>(Tag::Logist3P);
      *ptr<Logist3PModel>() = *other.ptr<Logist3PModel>();
      break;
    case Tag::Logist4P:
      construct<Logist4PModel>(Tag::Logist4P);
      *ptr<Logist4PModel>() = *other.ptr<Logist4PModel>();
      break;
    case Tag::Logist5P:
      construct<Logist5PModel>(Tag::Logist5P);
      *ptr<Logist5PModel>() = *other.ptr<Logist5PModel>();
      break;
    case Tag::Exp5P:
      construct<Exp5PModel>(Tag::Exp5P);
      *ptr<Exp5PModel>() = *other.ptr<Exp5PModel>();
      break;
    case Tag::MMF:
      construct<MMFModel>(Tag::MMF);
      *ptr<MMFModel>() = *other.ptr<MMFModel>();
      break;
    case Tag::Poly:
      construct<PolyModel>(Tag::Poly);
      *ptr<PolyModel>() = *other.ptr<PolyModel>();
      break;
    case Tag::MultiLine:
      construct<MultiLineModel>(Tag::MultiLine);
      *ptr<MultiLineModel>() = *other.ptr<MultiLineModel>();
      break;
    case Tag::SplineCubic:
      construct<SplineCubicModel>(Tag::SplineCubic);
      *ptr<SplineCubicModel>() = *other.ptr<SplineCubicModel>();
      break;
    }
  }

  void move_from(ModelHolder &&other) {
    switch (other.tag_) {
    case Tag::Linear:
      construct<LinearModel>(Tag::Linear);
      *ptr<LinearModel>() = std::move(*other.ptr<LinearModel>());
      break;
    case Tag::Log:
      construct<LogModel>(Tag::Log);
      *ptr<LogModel>() = std::move(*other.ptr<LogModel>());
      break;
    case Tag::Exp:
      construct<ExpModel>(Tag::Exp);
      *ptr<ExpModel>() = std::move(*other.ptr<ExpModel>());
      break;
    case Tag::Power:
      construct<PowerModel>(Tag::Power);
      *ptr<PowerModel>() = std::move(*other.ptr<PowerModel>());
      break;
    case Tag::Hill:
      construct<HillModel>(Tag::Hill);
      *ptr<HillModel>() = std::move(*other.ptr<HillModel>());
      break;
    case Tag::Logist3P:
      construct<Logist3PModel>(Tag::Logist3P);
      *ptr<Logist3PModel>() = std::move(*other.ptr<Logist3PModel>());
      break;
    case Tag::Logist4P:
      construct<Logist4PModel>(Tag::Logist4P);
      *ptr<Logist4PModel>() = std::move(*other.ptr<Logist4PModel>());
      break;
    case Tag::Logist5P:
      construct<Logist5PModel>(Tag::Logist5P);
      *ptr<Logist5PModel>() = std::move(*other.ptr<Logist5PModel>());
      break;
    case Tag::Exp5P:
      construct<Exp5PModel>(Tag::Exp5P);
      *ptr<Exp5PModel>() = std::move(*other.ptr<Exp5PModel>());
      break;
    case Tag::MMF:
      construct<MMFModel>(Tag::MMF);
      *ptr<MMFModel>() = std::move(*other.ptr<MMFModel>());
      break;
    case Tag::Poly:
      construct<PolyModel>(Tag::Poly);
      *ptr<PolyModel>() = std::move(*other.ptr<PolyModel>());
      break;
    case Tag::MultiLine:
      construct<MultiLineModel>(Tag::MultiLine);
      *ptr<MultiLineModel>() = std::move(*other.ptr<MultiLineModel>());
      break;
    case Tag::SplineCubic:
      construct<SplineCubicModel>(Tag::SplineCubic);
      *ptr<SplineCubicModel>() =
          std::move(*other.ptr<SplineCubicModel>());
      break;
    }
    other.destroy();
    other.construct<LinearModel>(Tag::Linear);
  }

  void destroy() {
    switch (tag_) {
    case Tag::Linear:
      ptr<LinearModel>()->~LinearModel();
      break;
    case Tag::Log:
      ptr<LogModel>()->~LogModel();
      break;
    case Tag::Exp:
      ptr<ExpModel>()->~ExpModel();
      break;
    case Tag::Power:
      ptr<PowerModel>()->~PowerModel();
      break;
    case Tag::Hill:
      ptr<HillModel>()->~HillModel();
      break;
    case Tag::Logist3P:
      ptr<Logist3PModel>()->~Logist3PModel();
      break;
    case Tag::Logist4P:
      ptr<Logist4PModel>()->~Logist4PModel();
      break;
    case Tag::Logist5P:
      ptr<Logist5PModel>()->~Logist5PModel();
      break;
    case Tag::Exp5P:
      ptr<Exp5PModel>()->~Exp5PModel();
      break;
    case Tag::MMF:
      ptr<MMFModel>()->~MMFModel();
      break;
    case Tag::Poly:
      ptr<PolyModel>()->~PolyModel();
      break;
    case Tag::MultiLine:
      ptr<MultiLineModel>()->~MultiLineModel();
      break;
    case Tag::SplineCubic:
      ptr<SplineCubicModel>()->~SplineCubicModel();
      break;
    }
  }

private:
  Tag tag_ = Tag::Linear;
  Storage storage_;
};

ModelHolder create_model(calib::FiitingAlgo algo, int polyDegree = 3);

template <typename Fn>
decltype(auto) visit_model(ModelHolder &model, Fn &&fn) {
  return model.visit(std::forward<Fn>(fn));
}

template <typename Fn>
decltype(auto) visit_model(const ModelHolder &model, Fn &&fn) {
  return model.visit(std::forward<Fn>(fn));
}

} // namespace fitting

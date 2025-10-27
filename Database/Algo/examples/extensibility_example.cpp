// ==== 扩展性示例 ====
#include "ModelHolder.hpp"
#include <iostream>
#include <vector>

namespace fitting {

// 示例：如何添加新的算法类型
// 1. 定义新的算法枚举（如果需要）
// 2. 创建新的模型类，继承自ICalibModel
// 3. 在ModelHolder中添加支持

// 示例：自定义算法
class CustomModel : public ICalibModel {
public:
  CustomModel() : a_(1.0), b_(0.0) {}

  calib::FiitingAlgo algo() const override {
    return calib::FiitingAlgo::Linear; // 使用现有枚举
  }

  bool fit(const double *x, const double *y, size_t n) override {
    if (n < 2)
      return false;

    // 简单的线性拟合
    double sum_x = 0, sum_y = 0, sum_xy = 0, sum_x2 = 0;
    for (size_t i = 0; i < n; ++i) {
      sum_x += x[i];
      sum_y += y[i];
      sum_xy += x[i] * y[i];
      sum_x2 += x[i] * x[i];
    }

    double n_d = static_cast<double>(n);
    double denom = n_d * sum_x2 - sum_x * sum_x;
    if (std::abs(denom) < 1e-10)
      return false;

    a_ = (n_d * sum_xy - sum_x * sum_y) / denom;
    b_ = (sum_y - a_ * sum_x) / n_d;

    return true;
  }

  double forward(double x) const override { return a_ * x + b_; }

  double inverse(double y) const override {
    if (std::abs(a_) < 1e-10)
      return std::numeric_limits<double>::quiet_NaN();
    return (y - b_) / a_;
  }

  bool serialize(uint8_t *buf, size_t cap, size_t *out_len) const override {
    if (cap < sizeof(double) * 2)
      return false;

    memcpy(buf, &a_, sizeof(double));
    memcpy(buf + sizeof(double), &b_, sizeof(double));
    *out_len = sizeof(double) * 2;
    return true;
  }

  bool deserialize(const uint8_t *buf, size_t len) override {
    if (len < sizeof(double) * 2)
      return false;

    memcpy(&a_, buf, sizeof(double));
    memcpy(&b_, buf + sizeof(double), sizeof(double));
    return true;
  }

  bool to_chars(char *out, size_t cap) const override {
    return snprintf(out, cap, "Custom: y = %.3f*x + %.3f", a_, b_) > 0;
  }

private:
  double a_, b_;
};

// 扩展的ModelHolder - 支持自定义算法
class ExtensibleModelHolder : public ModelHolder {
public:
  // 添加自定义算法支持
  bool set_custom_algorithm() {
    destroy_model();
    algo_type_ = calib::FiitingAlgo::Linear; // 复用现有枚举
    new (&storage_) CustomModel();
    status_ = Status::Initialized;
    return true;
  }

  // 获取自定义模型接口
  CustomModel *get_custom_model() {
    if (status_ == Status::Uninitialized)
      return nullptr;
    return reinterpret_cast<CustomModel *>(&storage_);
  }
};

} // namespace fitting

// 使用示例
void extensibility_example() {
  std::cout << "=== 扩展性示例 ===" << std::endl;

  // 1. 使用标准ModelHolder
  fitting::ModelHolder standard_model;
  standard_model.set_algo_type(calib::FiitingAlgo::Linear);

  double x[] = {1.0, 2.0, 3.0, 4.0};
  double y[] = {2.0, 4.0, 6.0, 8.0};

  if (standard_model.fit(x, y, 4)) {
    std::cout << "标准模型拟合成功" << std::endl;
    std::cout << "预测 f(5.0) = " << standard_model.forward(5.0) << std::endl;
  }

  // 2. 使用扩展的ModelHolder
  fitting::ExtensibleModelHolder custom_model;
  custom_model.set_custom_algorithm();

  if (custom_model.fit(x, y, 4)) {
    std::cout << "自定义模型拟合成功" << std::endl;
    std::cout << "预测 f(5.0) = " << custom_model.forward(5.0) << std::endl;

    // 获取自定义模型接口
    auto *custom = custom_model.get_custom_model();
    if (custom) {
      char buffer[128];
      if (custom->to_chars(buffer, sizeof(buffer))) {
        std::cout << "自定义模型信息: " << buffer << std::endl;
      }
    }
  }

  // 3. 展示接口统一性
  std::cout << "\n=== 接口统一性测试 ===" << std::endl;

  // 两个不同的模型，但使用相同的接口
  fitting::ICalibModel *models[] = {standard_model.get_model_interface(),
                                    custom_model.get_model_interface()};

  for (int i = 0; i < 2; ++i) {
    if (models[i]) {
      std::cout << "模型 " << i + 1
                << " 算法类型: " << static_cast<int>(models[i]->algo())
                << std::endl;
      std::cout << "模型 " << i + 1 << " 最小点数: " << models[i]->min_points()
                << std::endl;
      std::cout << "模型 " << i + 1
                << " 预测 f(3.0) = " << models[i]->forward(3.0) << std::endl;
    }
  }
}

int main() {
  extensibility_example();
  return 0;
}

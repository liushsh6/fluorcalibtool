// ==== ModelHolder优化示例 ====
#include "Iface/ModelHolder.hpp"
#include <cmath>
#include <iostream>
#include <memory>
#include <vector>

void basic_usage_example() {
  std::cout << "=== ModelHolder 基础使用示例 ===" << std::endl;

  // 创建模型
  fitting::ModelHolder model;
  std::cout << "初始状态: " << static_cast<int>(model.get_status())
            << std::endl;

  // 设置算法类型
  model.set_algo_type(calib::FiitingAlgo::Linear);
  std::cout << "算法类型: " << static_cast<int>(model.get_algo_type())
            << std::endl;
  std::cout << "状态: " << static_cast<int>(model.get_status()) << std::endl;

  // 准备数据
  double x[] = {1.0, 2.0, 3.0, 4.0, 5.0};
  double y[] = {2.0, 4.0, 6.0, 8.0, 10.0};

  // 拟合
  bool success = model.fit(x, y, 5);
  std::cout << "拟合结果: " << (success ? "成功" : "失败") << std::endl;
  std::cout << "拟合后状态: " << static_cast<int>(model.get_status())
            << std::endl;

  // 预测
  double test_x = 6.0;
  double prediction = model.forward(test_x);
  std::cout << "预测 f(" << test_x << ") = " << prediction << std::endl;

  // 反算
  double test_y = 12.0;
  double inverse_result = model.inverse(test_y);
  std::cout << "反算 f^(-1)(" << test_y << ") = " << inverse_result
            << std::endl;

  // 获取最小点数
  std::cout << "最小点数要求: " << model.get_min_points() << std::endl;
}

void serialization_example() {
  std::cout << "\n=== 序列化示例 ===" << std::endl;

  fitting::ModelHolder model;
  model.set_algo_type(calib::FiitingAlgo::Linear);

  // 拟合数据
  double x[] = {1.0, 2.0, 3.0};
  double y[] = {2.0, 4.0, 6.0};
  model.fit(x, y, 3);

  // 序列化
  uint8_t buffer[256];
  size_t written = model.serialize(buffer, sizeof(buffer));
  std::cout << "序列化写入: " << written << " 字节" << std::endl;

  // 反序列化到新模型
  fitting::ModelHolder restored_model;
  bool success = restored_model.deserialize(buffer, written);
  std::cout << "反序列化: " << (success ? "成功" : "失败") << std::endl;

  if (success) {
    // 验证恢复的模型
    double original_pred = model.forward(4.0);
    double restored_pred = restored_model.forward(4.0);
    std::cout << "原始预测: " << original_pred << std::endl;
    std::cout << "恢复预测: " << restored_pred << std::endl;
    std::cout << "预测一致: "
              << (std::abs(original_pred - restored_pred) < 1e-10 ? "是" : "否")
              << std::endl;
  }
}

void string_output_example() {
  std::cout << "\n=== 字符串输出示例 ===" << std::endl;

  fitting::ModelHolder model;
  model.set_algo_type(calib::FiitingAlgo::Linear);

  // 拟合数据
  double x[] = {1.0, 2.0, 3.0};
  double y[] = {2.0, 4.0, 6.0};
  model.fit(x, y, 3);

  // 获取字符串表示
  char buffer[128];
  size_t len = model.to_string(buffer, sizeof(buffer));
  if (len > 0) {
    std::cout << "模型信息: " << buffer << std::endl;
  }
}

void domain_management_example() {
  std::cout << "\n=== 域管理示例 ===" << std::endl;

  fitting::ModelHolder model;
  model.set_algo_type(calib::FiitingAlgo::Linear);

  // 设置域范围
  model.set_domain(0.0, 10.0);
  std::cout << "设置域范围: [0.0, 10.0]" << std::endl;

  // 获取域范围
  double low, high;
  model.get_domain(low, high);
  std::cout << "当前域范围: [" << low << ", " << high << "]" << std::endl;
}

void algorithm_switching_example() {
  std::cout << "\n=== 算法切换示例 ===" << std::endl;

  fitting::ModelHolder model;
  double x[] = {1.0, 2.0, 3.0, 4.0, 5.0};
  double y[] = {1.0, 4.0, 9.0, 16.0, 25.0}; // 二次函数

  // 测试不同算法
  std::vector<calib::FiitingAlgo> algorithms = {
      calib::FiitingAlgo::Linear, calib::FiitingAlgo::Poly,
      calib::FiitingAlgo::SplineCubic};

  for (auto algo : algorithms) {
    model.set_algo_type(algo);
    bool success = model.fit(x, y, 5);

    std::cout << "算法 " << static_cast<int>(algo) << ": "
              << (success ? "成功" : "失败");

    if (success) {
      double pred = model.forward(6.0);
      std::cout << ", 预测 f(6.0) = " << pred;
    }
    std::cout << std::endl;
  }
}

void interface_uniformity_example() {
  std::cout << "\n=== 接口统一性示例 ===" << std::endl;

  // 创建多个不同算法的模型 - 使用指针避免移动问题
  std::vector<std::unique_ptr<fitting::ModelHolder>> models;
  std::vector<calib::FiitingAlgo> algorithms = {calib::FiitingAlgo::Linear,
                                                calib::FiitingAlgo::Log,
                                                calib::FiitingAlgo::Exp};

  for (auto algo : algorithms) {
    auto model = std::make_unique<fitting::ModelHolder>();
    model->set_algo_type(algo);
    models.push_back(std::move(model));
  }

  // 使用统一的ICalibModel接口
  double x[] = {1.0, 2.0, 3.0};
  double y[] = {2.0, 4.0, 6.0};

  for (size_t i = 0; i < models.size(); ++i) {
    auto &model = models[i];
    fitting::ICalibModel *interface = model->get_model_interface();

    if (interface) {
      std::cout << "模型 " << i + 1
                << " 算法: " << static_cast<int>(interface->algo())
                << std::endl;

      bool success = interface->fit(x, y, 3);
      if (success) {
        double pred = interface->forward(4.0);
        std::cout << "模型 " << i + 1 << " 预测: " << pred << std::endl;
      }
    }
  }
}

void memory_usage_example() {
  std::cout << "\n=== 内存使用示例 ===" << std::endl;

  std::cout << "ModelHolder存储大小: " << fitting::ModelHolder::StorageSize
            << " 字节" << std::endl;
  std::cout << "ModelHolder对齐: " << fitting::ModelHolder::StorageAlign
            << " 字节" << std::endl;

  // 创建多个模型实例，展示内存使用 - 使用指针避免移动问题
  const int num_models = 5;
  std::vector<std::unique_ptr<fitting::ModelHolder>> models;

  for (int i = 0; i < num_models; ++i) {
    models.push_back(std::make_unique<fitting::ModelHolder>());
  }

  std::cout << "创建 " << num_models << " 个模型实例" << std::endl;
  std::cout << "总内存使用: " << num_models * fitting::ModelHolder::StorageSize
            << " 字节" << std::endl;

  // 设置不同算法
  std::vector<calib::FiitingAlgo> algorithms = {
      calib::FiitingAlgo::Linear, calib::FiitingAlgo::Log,
      calib::FiitingAlgo::Exp, calib::FiitingAlgo::Power,
      calib::FiitingAlgo::Hill};

  for (size_t i = 0; i < models.size() && i < algorithms.size(); ++i) {
    models[i]->set_algo_type(algorithms[i]);
    std::cout << "模型 " << i + 1
              << " 设置为算法: " << static_cast<int>(algorithms[i])
              << std::endl;
  }
}

void error_handling_example() {
  std::cout << "\n=== 错误处理示例 ===" << std::endl;

  fitting::ModelHolder model;
  model.set_algo_type(calib::FiitingAlgo::Linear);

  // 测试无效数据
  bool success = model.fit(nullptr, nullptr, 0);
  std::cout << "空数据拟合: " << (success ? "成功" : "失败") << std::endl;
  std::cout << "状态: " << static_cast<int>(model.get_status()) << std::endl;

  // 测试未拟合模型的预测
  double pred = model.forward(1.0);
  std::cout << "未拟合预测: "
            << (std::isnan(pred) ? "NaN" : std::to_string(pred)) << std::endl;

  // 测试无效缓冲区
  uint8_t buffer[10]; // 小缓冲区
  size_t written = model.serialize(buffer, sizeof(buffer));
  std::cout << "小缓冲区序列化: " << written << " 字节" << std::endl;
}

int main() {
  std::cout << "ModelHolder 优化版本示例" << std::endl;
  std::cout << "特点: 基于ICalibModel接口，支持可扩展性，单片机友好"
            << std::endl
            << std::endl;

  basic_usage_example();
  serialization_example();
  string_output_example();
  domain_management_example();
  algorithm_switching_example();
  interface_uniformity_example();
  memory_usage_example();
  error_handling_example();

  std::cout << "\n=== 示例结束 ===" << std::endl;
  return 0;
}

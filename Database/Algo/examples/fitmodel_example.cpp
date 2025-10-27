// ==== FitModel例程 - Qt环境 ====
// 这个例程展示了如何在Qt应用中使用FitModel
// 特点：使用STL容器、智能指针、异常处理

#include "Iface/FitModel.hpp"
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>

// Qt环境模拟
void qt_application_example() {
  std::cout << "=== Qt环境 FitModel 使用示例 ===" << std::endl;

  using namespace calib;

  // 创建模型（使用智能指针管理）
  auto model = create(FiitingAlgo::Linear);
  std::cout << "创建线性模型" << std::endl;

  // 准备数据（Qt通常使用STL容器）
  std::vector<double> x = {1.0, 2.0, 3.0, 4.0, 5.0};
  std::vector<double> y = {2.0, 4.0, 6.0, 8.0, 10.0};

  std::cout << "数据点: ";
  for (size_t i = 0; i < x.size(); ++i) {
    std::cout << "(" << x[i] << "," << y[i] << ") ";
  }
  std::cout << std::endl;

  // 拟合
  bool success = model->fit(x, y);
  if (!success) {
    std::cerr << "拟合失败！" << std::endl;
    return;
  }
  std::cout << "拟合成功！" << std::endl;

  // 检查状态
  if (model->isFitted()) {
    std::cout << "模型已拟合" << std::endl;
  }

  // 正算测试
  double test_x = 6.0;
  double result = model->predict(test_x);
  std::cout << "正算 f(" << test_x << ") = " << result << std::endl;

  // 反算测试
  double test_y = 12.0;
  double inverse_result = model->inverse(test_y);
  std::cout << "反算 f^(-1)(" << test_y << ") = " << inverse_result
            << std::endl;

  // 序列化
  std::vector<uint8_t> buffer(256);
  size_t written;
  if (model->serialize(buffer.data(), buffer.size(), &written)) {
    std::cout << "序列化成功，写入 " << written << " 字节" << std::endl;

    // 模拟保存到文件
    std::cout << "模拟保存到文件..." << std::endl;

    // 模拟从文件读取并反序列化
    auto restored_model = create(FiitingAlgo::Linear);
    if (restored_model->deserialize(buffer.data(), written)) {
      std::cout << "从文件恢复成功" << std::endl;

      // 验证恢复的模型
      double restored_result = restored_model->predict(test_x);
      std::cout << "恢复模型正算 f(" << test_x << ") = " << restored_result
                << std::endl;
    } else {
      std::cout << "从文件恢复失败" << std::endl;
    }
  } else {
    std::cout << "序列化失败" << std::endl;
  }

  // 字符串表示
  std::string str = model->toString();
  std::cout << "模型信息: " << str << std::endl;

  // 设置搜索范围（带异常处理）
  try {
    model->setSearchRange(0.0, 10.0);
    std::cout << "设置搜索范围: [0.0, 10.0]" << std::endl;
  } catch (const std::invalid_argument &e) {
    std::cerr << "设置范围失败: " << e.what() << std::endl;
  }

  // 获取搜索范围
  double low, high;
  model->getSearchRange(low, high);
  std::cout << "当前搜索范围: [" << low << ", " << high << "]" << std::endl;

  // 测试不同算法类型
  std::cout << "\n=== 测试不同算法类型 ===" << std::endl;

  // 切换到样条算法
  model->setAlgorithm(FiitingAlgo::SplineCubic);
  std::cout << "切换到样条算法" << std::endl;

  // 重新拟合
  success = model->fit(x, y);
  if (success) {
    std::cout << "样条拟合成功" << std::endl;
    double spline_result = model->predict(test_x);
    std::cout << "样条正算 f(" << test_x << ") = " << spline_result
              << std::endl;
  } else {
    std::cout << "样条拟合失败" << std::endl;
  }

  // 重置模型
  model->reset();
  std::cout << "模型已重置" << std::endl;
}

// 多模型管理示例
void multi_model_example() {
  std::cout << "\n=== 多模型管理示例 ===" << std::endl;

  using namespace calib;

  // 创建多个不同类型的模型
  std::vector<FitModelPtr> models;
  models.push_back(create(FiitingAlgo::Linear));
  models.push_back(create(FiitingAlgo::Log));
  models.push_back(create(FiitingAlgo::Exp));
  models.push_back(create(FiitingAlgo::SplineCubic));

  // 准备测试数据
  std::vector<double> x = {1.0, 2.0, 3.0, 4.0, 5.0};
  std::vector<double> y = {2.0, 4.0, 6.0, 8.0, 10.0};

  std::cout << "测试 " << models.size() << " 个不同算法模型:" << std::endl;

  for (size_t i = 0; i < models.size(); ++i) {
    auto &model = models[i];

    // 拟合
    bool success = model->fit(x, y);
    if (success) {
      // 预测
      double prediction = model->predict(6.0);
      std::cout << "模型 " << i + 1 << " (" << static_cast<int>(model->algo())
                << "): 预测 f(6.0) = " << prediction << std::endl;
    } else {
      std::cout << "模型 " << i + 1 << " 拟合失败" << std::endl;
    }
  }
}

// 错误处理示例
void error_handling_example() {
  std::cout << "\n=== 错误处理示例 ===" << std::endl;

  using namespace calib;

  auto model = create(FiitingAlgo::Linear);

  // 测试无效数据
  std::vector<double> empty_x, empty_y;
  bool success = model->fit(empty_x, empty_y);
  std::cout << "空数据拟合结果: " << (success ? "成功" : "失败") << std::endl;

  // 测试大小不匹配的数据
  std::vector<double> x = {1.0, 2.0, 3.0};
  std::vector<double> y = {1.0, 2.0}; // 大小不匹配
  success = model->fit(x, y);
  std::cout << "大小不匹配数据拟合结果: " << (success ? "成功" : "失败")
            << std::endl;

  // 测试无效搜索范围
  try {
    model->setSearchRange(10.0, 5.0); // low > high
    std::cout << "无效范围设置: 成功" << std::endl;
  } catch (const std::invalid_argument &e) {
    std::cout << "无效范围设置: 失败 - " << e.what() << std::endl;
  }

  // 测试未拟合模型的预测
  model->reset();
  double result = model->predict(1.0);
  if (std::isnan(result)) {
    std::cout << "未拟合模型预测: NaN (正确)" << std::endl;
  } else {
    std::cout << "未拟合模型预测: " << result << " (异常)" << std::endl;
  }
}

// 性能测试示例
void performance_example() {
  std::cout << "\n=== 性能测试示例 ===" << std::endl;

  using namespace calib;

  // 创建大量数据
  std::vector<double> x, y;
  for (int i = 0; i < 1000; ++i) {
    x.push_back(i * 0.1);
    y.push_back(i * 0.1 * 2.0 + 1.0); // 线性关系
  }

  std::cout << "数据点数量: " << x.size() << std::endl;

  // 测试不同算法的性能
  std::vector<FiitingAlgo> algorithms = {
      FiitingAlgo::Linear, FiitingAlgo::SplineCubic, FiitingAlgo::Poly};

  for (auto algo : algorithms) {
    auto model = create(algo);

    // 拟合
    bool success = model->fit(x, y);
    if (success) {
      // 批量预测
      std::vector<double> predictions;
      for (int i = 0; i < 100; ++i) {
        predictions.push_back(model->predict(i * 0.1));
      }
      std::cout << "算法 " << static_cast<int>(algo) << " 拟合成功，批量预测 "
                << predictions.size() << " 个点" << std::endl;
    } else {
      std::cout << "算法 " << static_cast<int>(algo) << " 拟合失败"
                << std::endl;
    }
  }
}

// Qt集成示例
void qt_integration_example() {
  std::cout << "\n=== Qt集成示例 ===" << std::endl;

  using namespace calib;

  // 模拟Qt信号槽机制
  auto model = create(FiitingAlgo::Linear);

  // 模拟数据更新信号
  std::vector<double> new_x = {1.0, 2.0, 3.0, 4.0, 5.0};
  std::vector<double> new_y = {1.1, 2.2, 3.3, 4.4, 5.5};

  std::cout << "模拟Qt信号: 数据更新" << std::endl;

  // 模拟槽函数处理
  bool success = model->fit(new_x, new_y);
  if (success) {
    std::cout << "槽函数: 模型更新成功" << std::endl;

    // 模拟预测请求
    double prediction = model->predict(6.0);
    std::cout << "槽函数: 预测结果 f(6.0) = " << prediction << std::endl;

    // 模拟状态更新
    std::string status = model->toString();
    std::cout << "槽函数: 状态更新 - " << status << std::endl;
  } else {
    std::cout << "槽函数: 模型更新失败" << std::endl;
  }
}

int main() {
  std::cout << "FitModel Qt环境例程" << std::endl;
  std::cout << "特点: STL容器、智能指针、异常处理" << std::endl << std::endl;

  qt_application_example();
  multi_model_example();
  error_handling_example();
  performance_example();
  qt_integration_example();

  std::cout << "\n=== 例程结束 ===" << std::endl;
  return 0;
}

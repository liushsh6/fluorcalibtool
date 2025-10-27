// ==== 使用示例 ====
// 这个文件展示了如何使用新的分层设计

#include "Iface/FitModel.hpp"
#include "Iface/ModelHolder.hpp"
#include <iostream>
#include <vector>

// 单片机使用示例 - 只使用ModelHolder
void microcontroller_example() {
  // 单片机环境：不依赖Qt、STL容器、动态内存
  fitting::ModelHolder model;

  // 设置算法类型
  model.set_algo_type(fitting::ModelHolder::AlgoType::Linear);

  // 准备数据（单片机通常使用固定数组）
  const double x[] = {1.0, 2.0, 3.0, 4.0, 5.0};
  const double y[] = {2.0, 4.0, 6.0, 8.0, 10.0};
  const size_t n = 5;

  // 拟合
  bool success = model.fit(x, y, n);
  if (!success) {
    // 处理错误
    return;
  }

  // 正算
  double result = model.forward(6.0);

  // 反算
  double inverse_result = model.inverse(12.0);

  // 序列化（单片机通常需要保存到EEPROM）
  uint8_t buffer[256];
  size_t written = model.serialize(buffer, sizeof(buffer));

  // 字符串表示（单片机可能需要通过串口输出）
  char str_buffer[128];
  size_t str_len = model.to_string(str_buffer, sizeof(str_buffer));

  // 设置域范围
  model.set_domain(0.0, 10.0);

  // 获取域范围
  double low, high;
  model.get_domain(low, high);
}

// Qt应用使用示例 - 使用FitModel
void qt_application_example() {
  // Qt环境：使用STL容器、智能指针、异常处理
  using namespace calib;

  // 创建模型
  auto model = create(FiitingAlgo::Linear);

  // 准备数据（Qt通常使用STL容器）
  std::vector<double> x = {1.0, 2.0, 3.0, 4.0, 5.0};
  std::vector<double> y = {2.0, 4.0, 6.0, 8.0, 10.0};

  // 拟合
  bool success = model->fit(x, y);
  if (!success) {
    std::cerr << "拟合失败" << std::endl;
    return;
  }

  // 正算
  double result = model->predict(6.0);
  std::cout << "预测结果: " << result << std::endl;

  // 反算
  double inverse_result = model->inverse(12.0);
  std::cout << "反算结果: " << inverse_result << std::endl;

  // 序列化
  uint8_t buffer[256];
  size_t written;
  if (model->serialize(buffer, sizeof(buffer), &written)) {
    std::cout << "序列化成功，写入 " << written << " 字节" << std::endl;
  }

  // 字符串表示
  std::string str = model->toString();
  std::cout << "模型信息: " << str << std::endl;

  // 设置搜索范围
  try {
    model->setSearchRange(0.0, 10.0);
  } catch (const std::invalid_argument &e) {
    std::cerr << "设置范围失败: " << e.what() << std::endl;
  }

  // 获取搜索范围
  double low, high;
  model->getSearchRange(low, high);
  std::cout << "搜索范围: [" << low << ", " << high << "]" << std::endl;

  // 状态查询
  if (model->isFitted()) {
    std::cout << "模型已拟合" << std::endl;
  }

  // 切换算法
  model->setAlgorithm(FiitingAlgo::SplineCubic);
  model->fit(x, y);
}

// 混合使用示例 - 在Qt应用中使用底层ModelHolder
void hybrid_example() {
  // 在Qt应用中使用底层ModelHolder（比如需要更精细的控制）
  fitting::ModelHolder low_level_model;
  low_level_model.set_algo_type(fitting::ModelHolder::AlgoType::SplineCubic);

  // 使用原始指针数据（比如从硬件传感器读取）
  const double *sensor_x = nullptr; // 假设从传感器获取
  const double *sensor_y = nullptr; // 假设从传感器获取
  size_t sensor_count = 0;          // 假设从传感器获取

  // 拟合
  bool success = low_level_model.fit(sensor_x, sensor_y, sensor_count);

  // 然后可以转换为Qt友好的格式
  auto qt_model = calib::create(calib::FiitingAlgo::SplineCubic);

  // 序列化底层模型
  uint8_t buffer[256];
  size_t written = low_level_model.serialize(buffer, sizeof(buffer));

  // 反序列化到Qt模型
  qt_model->deserialize(buffer, written);

  // 现在可以使用Qt友好的接口
  std::vector<double> qt_x = {1.0, 2.0, 3.0};
  std::vector<double> qt_y = {1.0, 4.0, 9.0};
  qt_model->fit(qt_x, qt_y);

  std::cout << "Qt模型预测: " << qt_model->predict(4.0) << std::endl;
}

int main() {
  std::cout << "=== 单片机使用示例 ===" << std::endl;
  microcontroller_example();

  std::cout << "\n=== Qt应用使用示例 ===" << std::endl;
  qt_application_example();

  std::cout << "\n=== 混合使用示例 ===" << std::endl;
  hybrid_example();

  return 0;
}

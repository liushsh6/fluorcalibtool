// ==== ModelHolder例程 - 单片机环境 ====
// 这个例程展示了如何在单片机环境中使用ModelHolder
// 特点：无Qt依赖、无STL容器、无动态内存分配

#include "Iface/ModelHolder.hpp"
#include <cstdio>
#include <cstring>

// 单片机环境模拟
void microcontroller_example() {
  printf("=== 单片机环境 ModelHolder 使用示例 ===\n");

  // 创建模型实例（栈上分配，无动态内存）
  fitting::ModelHolder model;

  // 设置算法类型
  model.set_algo_type(calib::FiitingAlgo::Linear);
  printf("设置算法类型: Linear\n");

  // 准备数据（单片机通常使用固定数组）
  const double x[] = {1.0, 2.0, 3.0, 4.0, 5.0};
  const double y[] = {2.0, 4.0, 6.0, 8.0, 10.0};
  const size_t n = 5;

  printf("数据点: ");
  for (size_t i = 0; i < n; ++i) {
    printf("(%.1f,%.1f) ", x[i], y[i]);
  }
  printf("\n");

  // 拟合
  bool success = model.fit(x, y, n);
  if (!success) {
    printf("拟合失败！\n");
    return;
  }
  printf("拟合成功！\n");

  // 检查状态
  auto status = model.get_status();
  printf("模型状态: %d\n", static_cast<int>(status));

  // 正算测试
  double test_x = 6.0;
  double result = model.forward(test_x);
  printf("正算 f(%.1f) = %.6f\n", test_x, result);

  // 反算测试
  double test_y = 12.0;
  double inverse_result = model.inverse(test_y);
  printf("反算 f^(-1)(%.1f) = %.6f\n", test_y, inverse_result);

  // 序列化（单片机通常需要保存到EEPROM）
  uint8_t buffer[256];
  size_t written = model.serialize(buffer, sizeof(buffer));
  if (written > 0) {
    printf("序列化成功，写入 %zu 字节\n", written);

    // 模拟保存到EEPROM
    printf("模拟保存到EEPROM...\n");

    // 模拟从EEPROM读取并反序列化
    fitting::ModelHolder restored_model;
    bool deserialize_success = restored_model.deserialize(buffer, written);
    if (deserialize_success) {
      printf("从EEPROM恢复成功\n");

      // 验证恢复的模型
      double restored_result = restored_model.forward(test_x);
      printf("恢复模型正算 f(%.1f) = %.6f\n", test_x, restored_result);
    } else {
      printf("从EEPROM恢复失败\n");
    }
  } else {
    printf("序列化失败\n");
  }

  // 字符串表示（单片机可能需要通过串口输出）
  char str_buffer[128];
  size_t str_len = model.to_string(str_buffer, sizeof(str_buffer));
  if (str_len > 0) {
    printf("模型信息: %.*s\n", (int)str_len, str_buffer);
  }

  // 设置域范围
  model.set_domain(0.0, 10.0);
  printf("设置域范围: [0.0, 10.0]\n");

  // 获取域范围
  double low, high;
  model.get_domain(low, high);
  printf("当前域范围: [%.1f, %.1f]\n", low, high);

  // 测试不同算法类型
  printf("\n=== 测试不同算法类型 ===\n");

  // 切换到样条算法
  model.set_algo_type(calib::FiitingAlgo::SplineCubic);
  printf("切换到样条算法\n");

  // 重新拟合
  success = model.fit(x, y, n);
  if (success) {
    printf("样条拟合成功\n");
    double spline_result = model.forward(test_x);
    printf("样条正算 f(%.1f) = %.6f\n", test_x, spline_result);
  } else {
    printf("样条拟合失败\n");
  }

  // 重置模型
  model.reset();
  printf("模型已重置\n");
}

// 传感器数据模拟示例
void sensor_data_example() {
  printf("\n=== 传感器数据模拟示例 ===\n");

  fitting::ModelHolder sensor_model;
  sensor_model.set_algo_type(calib::FiitingAlgo::Hill);

  // 模拟传感器数据（希尔曲线）
  const double sensor_x[] = {0.1, 0.5, 1.0, 2.0, 5.0, 10.0};
  const double sensor_y[] = {0.2, 0.8, 1.5, 2.8, 4.2, 4.8};
  const size_t sensor_n = 6;

  printf("传感器数据拟合...\n");
  bool success = sensor_model.fit(sensor_x, sensor_y, sensor_n);

  if (success) {
    printf("传感器模型拟合成功\n");

    // 预测新的传感器值
    double new_x = 3.0;
    double predicted_y = sensor_model.forward(new_x);
    printf("预测传感器值 f(%.1f) = %.6f\n", new_x, predicted_y);

    // 反算传感器输入
    double target_y = 3.0;
    double required_x = sensor_model.inverse(target_y);
    printf("达到目标值 %.1f 需要输入 %.6f\n", target_y, required_x);
  } else {
    printf("传感器模型拟合失败\n");
  }
}

// 内存使用分析
void memory_analysis() {
  printf("\n=== 内存使用分析 ===\n");
  printf("ModelHolder 大小: %zu 字节\n", sizeof(fitting::ModelHolder));
  printf("存储空间大小: %zu 字节\n", fitting::ModelHolder::StorageSize);
  printf("存储对齐: %zu 字节\n", fitting::ModelHolder::StorageAlign);

  // 验证无动态内存分配
  fitting::ModelHolder models[5]; // 栈上分配多个实例
  printf("创建了 5 个ModelHolder实例（栈上分配）\n");

  for (int i = 0; i < 5; ++i) {
    models[i].set_algo_type(static_cast<calib::FiitingAlgo>(i % 13 + 1));
    printf("模型 %d: 算法类型 %d\n", i,
           static_cast<int>(models[i].get_algo_type()));
  }
}

int main() {
  printf("ModelHolder 单片机环境例程\n");
  printf("特点: 无Qt依赖、无STL容器、无动态内存\n\n");

  microcontroller_example();
  sensor_data_example();
  memory_analysis();

  printf("\n=== 例程结束 ===\n");
  return 0;
}

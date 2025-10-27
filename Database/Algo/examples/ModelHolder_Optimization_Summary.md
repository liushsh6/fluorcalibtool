# ModelHolder 优化版本说明

## 概述

优化后的 `ModelHolder` 基于统一的 `ICalibModel` 接口设计，提供了更好的可扩展性和单片机友好的特性。

## 主要特点

### 1. 基于ICalibModel接口
- **统一接口**: 所有算法都继承自 `ICalibModel`，提供一致的API
- **多态支持**: 通过虚函数表实现运行时多态
- **接口扩展**: 可以轻松添加新的算法类型

### 2. 单片机友好设计
- **固定内存**: 使用 `std::aligned_storage` 固定512字节存储
- **无动态分配**: 禁用拷贝/移动构造函数，避免动态内存
- **栈分配**: 所有内存都在栈上分配，适合资源受限环境

### 3. 可扩展性支持
- **算法注册**: 提供 `ModelFactory` 支持动态注册新算法
- **接口统一**: 通过 `get_model_interface()` 获取统一的 `ICalibModel*` 指针
- **类型安全**: 编译时类型检查，运行时类型验证

## 核心接口

### 基础操作
```cpp
// 设置算法类型
bool set_algo_type(calib::FiitingAlgo type);

// 拟合数据
bool fit(const double* x, const double* y, size_t n);

// 正算和反算
double forward(double x) const;
double inverse(double y) const;
```

### 序列化支持
```cpp
// 序列化到缓冲区
size_t serialize(uint8_t* buffer, size_t capacity) const;

// 从缓冲区反序列化
bool deserialize(const uint8_t* buffer, size_t size);
```

### 扩展性接口
```cpp
// 获取模型接口指针
ICalibModel* get_model_interface();

// 获取最小点数要求
size_t get_min_points() const;

// 获取算法类型
calib::FiitingAlgo get_algo_from_model() const;
```

## 内存使用

- **存储大小**: 512字节固定大小
- **对齐要求**: 8字节对齐
- **总内存**: 每个实例约520字节（包含控制信息）

## 支持的算法类型

- Linear (线性)
- Log (对数)
- Exp (指数)
- Power (幂函数)
- Hill (Hill函数)
- Logist3P/4P/5P (Logistic函数)
- Exp5P (5参数指数)
- MMF (MMF函数)
- Poly (多项式)
- MultiLine (分段线性)
- SplineCubic (三次样条)

## 使用示例

### 基础使用
```cpp
fitting::ModelHolder model;
model.set_algo_type(calib::FiitingAlgo::Linear);

double x[] = {1.0, 2.0, 3.0};
double y[] = {2.0, 4.0, 6.0};

if (model.fit(x, y, 3)) {
    double pred = model.forward(4.0);
    std::cout << "预测: " << pred << std::endl;
}
```

### 接口统一性
```cpp
// 多个不同算法的模型，使用统一接口
std::vector<std::unique_ptr<fitting::ModelHolder>> models;
models.push_back(std::make_unique<fitting::ModelHolder>());
models[0]->set_algo_type(calib::FiitingAlgo::Linear);

// 通过ICalibModel接口操作
fitting::ICalibModel* interface = models[0]->get_model_interface();
interface->fit(x, y, 3);
double result = interface->forward(5.0);
```

### 序列化
```cpp
// 序列化
uint8_t buffer[256];
size_t written = model.serialize(buffer, sizeof(buffer));

// 反序列化
fitting::ModelHolder restored_model;
restored_model.deserialize(buffer, written);
```

## 扩展新算法

### 1. 创建新模型类
```cpp
class CustomModel : public ICalibModel {
public:
    calib::FiitingAlgo algo() const override { return calib::FiitingAlgo::Linear; }
    bool fit(const double* x, const double* y, size_t n) override { /* 实现 */ }
    double forward(double x) const override { /* 实现 */ }
    double inverse(double y) const override { /* 实现 */ }
    bool serialize(uint8_t* buf, size_t cap, size_t* out_len) const override { /* 实现 */ }
    bool deserialize(const uint8_t* buf, size_t len) override { /* 实现 */ }
    bool to_chars(char* out, size_t cap) const override { /* 实现 */ }
};
```

### 2. 在ModelHolder中添加支持
```cpp
// 在initialize_model()中添加case
case calib::FiitingAlgo::Custom:
    new (&storage_) CustomModel();
    break;

// 在destroy_model()中添加case
case calib::FiitingAlgo::Custom:
    reinterpret_cast<CustomModel*>(&storage_)->~CustomModel();
    break;
```

## 优势

1. **统一性**: 所有算法使用相同的接口
2. **可扩展性**: 易于添加新算法类型
3. **单片机友好**: 固定内存，无动态分配
4. **类型安全**: 编译时和运行时类型检查
5. **性能**: 虚函数调用开销小，适合实时系统
6. **内存效率**: 固定大小，可预测内存使用

## 注意事项

1. **禁用移动**: ModelHolder禁用了拷贝和移动，使用指针容器
2. **固定大小**: 存储大小固定，需要确保所有算法都能放入
3. **对齐要求**: 需要确保存储对齐满足所有算法要求
4. **虚函数开销**: 虽然小，但在极高性能要求场景需要考虑

## 总结

优化后的ModelHolder提供了：
- 基于ICalibModel的统一接口
- 单片机友好的固定内存设计
- 良好的可扩展性支持
- 类型安全和性能保证

这个设计既满足了单片机环境的约束，又保持了良好的可扩展性，是一个平衡的设计方案。

# ModelHolder 和 FitModel 使用指南

## 概述

本项目提供了两个层次的拟合模型接口：

1. **ModelHolder** - 底层接口，适合单片机环境
2. **FitModel** - 上层接口，适合Qt应用环境

## 架构特点

### ModelHolder（单片机友好）
- ✅ **无Qt依赖** - 纯C++14标准库
- ✅ **无STL容器** - 使用原始指针和固定数组
- ✅ **无动态内存** - 固定512字节存储空间
- ✅ **禁用拷贝/移动** - 避免不必要的开销
- ✅ **直接switch-case** - 无虚函数开销

### FitModel（Qt友好）
- ✅ **基于ModelHolder** - 底层使用ModelHolder
- ✅ **STL容器支持** - vector、string等
- ✅ **智能指针管理** - shared_ptr自动内存管理
- ✅ **异常处理** - 完整的错误处理机制
- ✅ **Qt集成** - 适合Qt应用使用

## 编译环境检测

ModelHolder包含Qt环境检测宏：

```cpp
#ifdef QT_VERSION
#define MODELHOLDER_QT_ENVIRONMENT 1
#else
#define MODELHOLDER_QT_ENVIRONMENT 0
#endif
```

## 使用示例

### 1. ModelHolder例程（单片机环境）

**文件**: `examples/modelholder_example.cpp`

**特点**:
- 无Qt依赖
- 使用固定数组
- 栈上分配
- 适合嵌入式环境

**编译**:
```bash
g++ -std=c++14 -I. -I./Database/Algo -I./Database/Algo/Iface -I./Database/Algo/Alg \
    Database/Algo/examples/modelholder_example.cpp -o modelholder_example
```

**运行**:
```bash
./modelholder_example
```

### 2. FitModel例程（Qt环境）

**文件**: `examples/fitmodel_example.cpp`

**特点**:
- STL容器支持
- 智能指针管理
- 异常处理
- 适合Qt应用

**编译**:
```bash
g++ -std=c++14 -I. -I./Database/Algo -I./Database/Algo/Iface -I./Database/Algo/Alg \
    Database/Algo/examples/fitmodel_example.cpp -o fitmodel_example
```

**运行**:
```bash
./fitmodel_example
```

## 支持的算法类型

所有算法类型都使用统一的`calib::FiitingAlgo`枚举：

```cpp
enum class FiitingAlgo : int {
  Linear = 1,      // 线性拟合
  Log = 2,         // 对数拟合
  Exp = 3,         // 指数拟合
  Power = 4,       // 幂函数拟合
  Hill = 5,        // 希尔曲线
  Logist3P = 6,    // 3参数逻辑斯蒂
  Logist4P = 7,    // 4参数逻辑斯蒂
  Logist5P = 8,    // 5参数逻辑斯蒂
  Exp5P = 9,       // 5参数指数
  MMF = 10,        // 四参数增长模型
  Poly = 11,       // 多项式拟合
  MultiLine = 12,  // 分段线性
  SplineCubic = 13 // 三次样条
};
```

## 内存使用

### ModelHolder内存布局
- **总大小**: 512字节
- **对齐**: 8字节
- **分配**: 栈上分配，无动态内存
- **多实例**: 支持栈上创建多个实例

### FitModel内存布局
- **底层**: 使用ModelHolder（512字节）
- **上层**: 智能指针开销（通常8-16字节）
- **总开销**: 约520-530字节

## 性能特点

### ModelHolder性能
- **无虚函数开销** - 直接switch-case调用
- **无动态分配** - 固定内存布局
- **无拷贝开销** - 禁用拷贝构造
- **适合实时系统** - 可预测的执行时间

### FitModel性能
- **智能指针开销** - 引用计数管理
- **STL容器开销** - vector等容器管理
- **异常处理开销** - try-catch机制
- **适合应用开发** - 易用性优先

## 序列化兼容性

两个层次完全兼容：

```cpp
// ModelHolder序列化
uint8_t buffer[256];
size_t written = model.serialize(buffer, sizeof(buffer));

// FitModel反序列化
auto qt_model = calib::create(calib::FiitingAlgo::Linear);
qt_model->deserialize(buffer, written);
```

## 错误处理

### ModelHolder错误处理
- **返回值检查** - 所有方法返回bool或状态码
- **无异常** - 适合无异常环境
- **状态查询** - 通过get_status()查询状态

### FitModel错误处理
- **异常机制** - 使用std::exception
- **智能指针** - 自动内存管理
- **状态查询** - 通过isFitted()等方法

## 最佳实践

### 单片机环境
1. 使用ModelHolder
2. 栈上分配实例
3. 检查返回值
4. 避免动态内存

### Qt应用环境
1. 使用FitModel
2. 智能指针管理
3. 异常处理
4. STL容器操作

## 扩展性

### 添加新算法
1. 在`FittingEnumDef.hpp`中添加枚举值
2. 创建对应的模型类
3. 在ModelHolder中添加switch-case分支
4. FitModel自动支持新算法

### 自定义存储大小
修改ModelHolder中的StorageSize常量：
```cpp
static constexpr size_t StorageSize = 1024; // 增加到1KB
```

## 注意事项

1. **C++14要求** - 需要支持C++14标准
2. **内存对齐** - 确保8字节对齐
3. **异常安全** - FitModel使用异常，ModelHolder不使用
4. **线程安全** - 两个层次都不是线程安全的
5. **拷贝限制** - ModelHolder禁用拷贝，FitModel使用智能指针
